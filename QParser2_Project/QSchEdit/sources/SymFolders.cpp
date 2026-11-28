#include "SymFolders.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>

#include <algorithm>

#include <ItemCmp.h>
#include <ItemDesc.h>
#include <ItemTreeIO.h>
#include <QSpicePrefs.h>
#include <SchRecordRules.h>
#include <SchStringDecode.h>

#include "SchClpbrd.h"

namespace SymFolders {
namespace {

QList<Folder> installedFolders;
QList<Folder> userFolders;

// How deep a folder is read. Far beyond any real library (EPC goes three
// levels), and a stop for a folder link that loops back on itself.
constexpr int kMaxDepth = 12;

// The «symbol» in a parsed .qsym: the root itself, or its first child
// of that type, whichever the parser produced.
NodePtr symbolIn(const ItemTree &tree) {
  const NodePtr root = tree.root();
  if (root == nullptr) return nullptr;

  if (root->getEnumID() == QPI::SYM) return root;

  return root->findFirstOf(QPI::SYM);
}

QString descriptionOf(const NodePtr &symNode) {
  const NodePtr descNode = symNode->findFirstOf(QPI::DESC);
  if (descNode == nullptr) return QString();

  const ItemDescPtr desc = std::static_pointer_cast<ItemDesc>(descNode->item());
  if (desc == nullptr) return QString();

  return sch::core::decodeQSpiceString(desc->text.getValue()).trimmed();
}

// Sorting by NAME as a person reads it, so "Gate10" follows "Gate9"
// rather than "Gate1".
bool naturalLess(const QString &a, const QString &b) {
  static QCollator collator = []() {
    QCollator c;
    c.setNumericMode(true);
    c.setCaseSensitivity(Qt::CaseInsensitive);
    return c;
  }();

  return collator.compare(a, b) < 0;
}

// Reads one .qsym and wraps its symbol in a component ready to place.
//
// Shared by every folder layout, so a Qorvo symbol and a Behavioral one
// are built the same way and behave the same downstream.
//
// Returns false, with the reason appended to `problems`, for a file
// that cannot be used.
bool readSymbolFile(const QString &path, Entry &out, QStringList &problems) {
  QString                                error;
  QList<sch::core::recordrules::Omitted> omitted;

  const NodePtr compNode = componentFromFile(path, error, omitted);
  if (compNode == nullptr) {
    problems.append(error);
    return false;
  }

  // Reported once loading is done (SchRecordRules).
  sch::core::recordrules::noteLibrary(QDir::toNativeSeparators(path), omitted);

  out.fileName    = QFileInfo(path).completeBaseName();
  out.description = descriptionOf(compNode->findFirstOf(QPI::SYM));
  out.element     = compNode;
  return true;
}

// Reads one .sch -- a whole schematic -- as an entry placed as everything
// in it. Records a schematic may not hold where they are are left out
// (SchRecordRules), as they are when a schematic is opened.
//
// Returns false, with the reason appended to `problems`, for a file
// that cannot be used.
bool readSchematicFile(const QString &path, Entry &out, QStringList &problems) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    problems.append(
        QObject::tr("Could not read %1").arg(QDir::toNativeSeparators(path)));
    return false;
  }

  const QByteArray bytes = file.readAll();
  file.close();

  // The header optional, as for a .qsym: QSpice's own files carry it,
  // but nothing is lost by accepting one without.
  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())),
      false);

  if (!result.ok) {
    problems.append(QObject::tr("Could not parse %1: %2")
                        .arg(QDir::toNativeSeparators(path),
                             QString::fromStdString(result.error)));
    return false;
  }

  const NodePtr root = result.tree.root();
  if (root == nullptr || root->getEnumID() != QPI::SCH ||
      root->children().empty()) {
    problems.append(
        QObject::tr("No schematic in %1").arg(QDir::toNativeSeparators(path)));
    return false;
  }

  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          root, sch::core::recordrules::Dest::Schematic);
  sch::core::recordrules::noteLibrary(QDir::toNativeSeparators(path), omitted);

  // A copy, independent of the parsed tree, which goes when this returns.
  const NodePtr copy = SchClpbrd::cloneSubtree(root);
  if (copy == nullptr) {
    problems.append(QObject::tr("Could not copy the schematic in %1")
                        .arg(QDir::toNativeSeparators(path)));
    return false;
  }

  out.fileName  = QFileInfo(path).completeBaseName();
  out.element   = copy;
  out.schematic = true;
  return true;
}

// Reads `dir` and everything below it into one Folder.
//
// Subfolders are sorted by name in natural order ("40V" before "100V");
// a subfolder with nothing to show is left out. Entries are sorted by
// the text the browser SHOWS, plain alphabetic -- the Qorvo order, which
// matches QSpice. Not naturalLess(): numeric collation would put ACT10
// after ACT9 where a plain comparison puts it before, and part numbers
// are full of multi-digit runs.
Folder loadTree(const QDir &dir, const QString &name, int depth,
                QStringList &problems) {
  Folder folder;
  folder.name = name;
  folder.path = dir.path();

  if (depth < kMaxDepth) {
    const QStringList subdirs =
        dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::NoSort);

    for (const QString &subdirName : subdirs) {
      Folder sub = loadTree(QDir(dir.filePath(subdirName)), subdirName,
                            depth + 1, problems);
      if (!sub.isEmpty()) folder.subfolders.append(sub);
    }

    std::sort(folder.subfolders.begin(), folder.subfolders.end(),
              [](const Folder &a, const Folder &b) {
                return naturalLess(a.name, b.name);
              });
  }

  const QStringList files =
      dir.entryList({QStringLiteral("*.qsym"), QStringLiteral("*.sch")},
                    QDir::Files, QDir::NoSort);

  for (const QString &fileName : files) {
    const QString path  = dir.filePath(fileName);
    const bool    isSch = QFileInfo(path).suffix().compare(
                           QStringLiteral("sch"), Qt::CaseInsensitive) == 0;

    Entry      entry;
    const bool ok = isSch ? readSchematicFile(path, entry, problems)
                          : readSymbolFile(path, entry, problems);
    if (ok) folder.entries.append(entry);
  }

  std::sort(folder.entries.begin(), folder.entries.end(),
            [](const Entry &a, const Entry &b) {
              return QString::compare(a.displayName(), b.displayName(),
                                      Qt::CaseInsensitive) < 0;
            });

  return folder;
}

} // namespace

QString Entry::displayName() const {
  if (schematic) return QStringLiteral("%1 (.sch)").arg(fileName);
  if (description.isEmpty()) return fileName;
  return QStringLiteral("%1 - %2").arg(fileName, description);
}

NodePtr componentFromFile(const QString &path, QString &error,
                          QList<sch::core::recordrules::Omitted> &omitted) {
  omitted.clear();

  // As BYTES, for the same reason SchBuiltIns reads that way: a path
  // does not survive the round trip through std::string on Windows.
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    error =
        QObject::tr("Could not read %1").arg(QDir::toNativeSeparators(path));
    return nullptr;
  }

  const QByteArray bytes = file.readAll();
  file.close();

  // reqFileID = FALSE: the four-byte header is optional for a .qsym.
  // QSpice writes it when it saves one, but the symbol files in its
  // install folders have none, and a strict read rejected every one of
  // them with "bad file header" -- which is why the Behavioral and Qorvo
  // branches were once empty. Everything else is still checked, so a
  // genuinely malformed file still fails here and is reported.
  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())),
      false);

  if (!result.ok) {
    error = QObject::tr("Could not parse %1: %2")
                .arg(QDir::toNativeSeparators(path),
                     QString::fromStdString(result.error));
    return nullptr;
  }

  const NodePtr symNode = symbolIn(result.tree);
  if (symNode == nullptr) {
    error = QObject::tr("No symbol in %1").arg(QDir::toNativeSeparators(path));
    return nullptr;
  }

  // Records a symbol may not hold are left out (SchRecordRules).
  omitted = sch::core::recordrules::dropForbidden(
      symNode, sch::core::recordrules::Dest::Symbol);

  // Wrap the symbol in a component at the origin. The placement gesture
  // repositions it from the cursor, so the position here is never seen.
  //
  // The symbol is CLONED into it rather than moved: the node still
  // belongs to the parsed tree, and reparenting it would leave that tree
  // inconsistent. The copy is independent, so the parsed tree can be
  // discarded when this returns.
  const NodePtr symCopy = SchClpbrd::cloneSubtree(symNode);
  if (symCopy == nullptr) {
    error = QObject::tr("Could not copy the symbol in %1")
                .arg(QDir::toNativeSeparators(path));
    return nullptr;
  }

  NodePtr compNode = TreeNode::make(ItemCmp::makePtr());
  compNode->addLast(symCopy);
  return compNode;
}

QStringList loadInstalled(const QList<Source> &sources) {
  QStringList problems;

  installedFolders.clear();

  for (const Source &source : sources) {
    // Absent or empty is not a problem: not every installation has every
    // folder, and there is nothing the user needs to fix.
    if (source.path.isEmpty()) continue;

    const QDir dir(source.path);
    if (!dir.exists()) continue;

    Folder folder = loadTree(dir, source.label, 0, problems);
    if (folder.isEmpty()) continue;

    installedFolders.append(folder);
  }

  return problems;
}

QStringList loadUser(const QStringList &folderPaths) {
  QStringList problems;

  userFolders.clear();

  for (const QString &folderPath : folderPaths) {
    // A folder given twice -- in any case, with either separator -- is
    // loaded once.
    bool seen = false;
    for (const Folder &loaded : userFolders)
      if (sch::link::prefs::sameDirectory(loaded.path, folderPath)) seen = true;
    if (seen) continue;

    const QDir dir(folderPath);

    Folder folder;
    folder.path = folderPath;

    // The folder's own name; a drive root has none, so it shows whole.
    folder.name = dir.dirName();
    if (folder.name.isEmpty())
      folder.name = QDir::toNativeSeparators(folderPath);

    if (!dir.exists()) {
      folder.missing = true;
      problems.append(QObject::tr("User symbol folder not found: %1")
                          .arg(QDir::toNativeSeparators(folderPath)));
      userFolders.append(folder);
      continue;
    }

    // Recursively, keeping the folder's own name and path.
    Folder loaded = loadTree(dir, folder.name, 0, problems);
    loaded.path   = folderPath;
    userFolders.append(loaded);
  }

  return problems;
}

const QList<Folder> &installed() { return installedFolders; }

const QList<Folder> &user() { return userFolders; }

} // namespace SymFolders
