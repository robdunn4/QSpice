#include "NetlistDeps.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>

#include <string>
#include <string_view>

#include <ItemText.h>
#include <ItemTreeIO.h>
#include <ItemTypes.h>
#include <SchHierBlock.h>
#include <SchStringDecode.h>

#include "AppInstances.h"

#ifdef Q_OS_WIN
// Before windows.h, always: it defines min and max as macros otherwise.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace NetlistDeps {

namespace {

// One key per file, however its path was spelled: absolute, cleaned,
// case-insensitive.
QString keyFor(const QString &path) {
  return QDir::cleanPath(QFileInfo(path).absoluteFilePath()).toLower();
}

// A unique temporary file name: "<prefix><pid>_<tag><n>_<base>.qsch".
// `tag` keeps these apart from NetlistRun's own "<prefix><pid>_<n>_..."
// copies, which count separately.
QString tempName(const QString &prefix, const QString &tag,
                 const QString &base) {
  static int counter = 0;
  ++counter;

  return QStringLiteral("%1%2_%3%4_%5")
      .arg(prefix)
      .arg(QCoreApplication::applicationPid())
      .arg(tag)
      .arg(counter)
      .arg(base);
}

// The tree in `bytes`, or an empty tree. The file header is optional:
// what matters here is the records.
ItemTree parse(const QByteArray &bytes) {
  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())),
      false);

  if (!result.ok) return ItemTree();
  return result.tree;
}

ItemTree readTree(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return ItemTree();

  const QByteArray bytes = file.readAll();
  file.close();
  return parse(bytes);
}

// The modified sheet's content, as its window holds it, through a
// scratch file in %TEMP% that is deleted at once.
ItemTree readFromWindow(const QWidget *self, quintptr window,
                        const QString &path, const QString &tempPrefix) {
  const QString scratch = QDir::temp().filePath(
      tempName(tempPrefix, QStringLiteral("x"), QStringLiteral("export")) +
      QStringLiteral(".qsch"));

  if (!AppInstances::requestExport(self, window, path, scratch)) {
    QFile::remove(scratch);
    return ItemTree();
  }

  const ItemTree tree = readTree(scratch);
  QFile::remove(scratch);
  return tree;
}

// The «text» record holding a block's schematic name: its symbol's
// SECOND text record (the first string attribute) -- see
// sch::core::hier::schematicName().
ItemTextPtr nameRecord(const NodePtr &compNode) {
  if (compNode == nullptr) return nullptr;

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return nullptr;

  int textIndex = 0;
  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;
    if (textIndex++ == 0) continue;

    return std::static_pointer_cast<ItemText>(child->item());
  }

  return nullptr;
}

// Points a block at another file in the SAME folder: the last part of
// the name as written is replaced by `base`, so a relative name stays
// relative and an absolute one absolute.
void renameBlock(const NodePtr &compNode, const QString &base) {
  const ItemTextPtr text = nameRecord(compNode);
  if (text == nullptr) return;

  const QString written =
      sch::core::decodeQSpiceString(text->text.getValue()).trimmed();

  const qsizetype slash   = qMax(written.lastIndexOf(QLatin1Char('\\')),
                                 written.lastIndexOf(QLatin1Char('/')));
  const QString   renamed = written.left(slash + 1) + base;

  text->text.setValue("\"" + sch::core::encodeQSpiceString(renamed) + "\"");
}

// Writes `tree` to `path`, hidden and marked temporary as NetlistRun's
// own copy is.
bool writeTemp(const ItemTree &tree, const QString &path, QString &error) {
  const std::string data = ItemTreeIO::writeString(tree);

  QFile file(path);
  if (data.empty() || !file.open(QIODevice::WriteOnly)) {
    error = QCoreApplication::translate(
                "NetlistDeps",
                "Could not write a temporary copy for QUX:\n%1\n\n%2")
                .arg(QDir::toNativeSeparators(path), file.errorString());
    return false;
  }

  const qint64 want    = static_cast<qint64>(data.size());
  const qint64 written = file.write(data.data(), want);
  file.close();

  if (written != want) {
    error = QCoreApplication::translate(
                "NetlistDeps",
                "Could not write a temporary copy for QUX:\n%1\n\n%2")
                .arg(QDir::toNativeSeparators(path), file.errorString());
    QFile::remove(path);
    return false;
  }

#ifdef Q_OS_WIN
  const QString native = QDir::toNativeSeparators(path);
  SetFileAttributesW(reinterpret_cast<LPCWSTR>(native.utf16()),
                     FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY);
#endif

  return true;
}

} // namespace

bool Graph::anyModified() const {
  for (const Sheet &sheet : sheets)
    if (sheet.modified) return true;
  return false;
}

QStringList Graph::modifiedPaths() const {
  QStringList paths;
  for (const Sheet &sheet : sheets)
    if (sheet.modified) paths.append(QDir::toNativeSeparators(sheet.path));
  return paths;
}

Graph scan(const QWidget *self, const ItemTree &topTree, const QString &topPath,
           const QString &tempPrefix) {
  Graph graph;

  Sheet top;
  top.path =
      topPath.isEmpty() ? QString() : QFileInfo(topPath).absoluteFilePath();
  top.tree = topTree.clone();
  graph.sheets.append(top);

  QHash<QString, int> indexOf;
  if (!top.path.isEmpty()) indexOf.insert(keyFor(top.path), 0);

  // Breadth first; sheets are appended as they are found.
  for (int i = 0; i < graph.sheets.size(); ++i) {
    const NodePtr root = graph.sheets[i].tree.root();
    if (root == nullptr) continue;

    const QString sheetPath = graph.sheets[i].path;

    for (const NodePtr &child : root->children()) {
      if (child->getEnumID() != QPI::COMP) continue;

      QString childPath;
      if (sch::core::hier::schematicPath(child, sheetPath, childPath) !=
          sch::core::hier::Result::Ok)
        continue;

      const QString key = keyFor(childPath);
      if (indexOf.contains(key)) {
        graph.sheets[i].blocks.append({child, indexOf.value(key)});
        continue;
      }

      Sheet sheet;
      sheet.path = childPath;

      const AppInstances::FileState state =
          AppInstances::fileState(self, childPath, sheet.window);

      if (state == AppInstances::FileState::Modified) {
        sheet.modified = true;
        sheet.tree = readFromWindow(self, sheet.window, childPath, tempPrefix);
      } else {
        sheet.window = 0;
        sheet.tree   = readTree(childPath);
      }

      if (sheet.tree.empty()) {
        graph.unread.append(QDir::toNativeSeparators(childPath));
        qWarning().noquote() << "Netlist: could not read hierarchical sheet"
                             << QDir::toNativeSeparators(childPath);
        continue;
      }

      const int index = static_cast<int>(graph.sheets.size());
      indexOf.insert(key, index);
      graph.sheets.append(sheet);
      graph.sheets[i].blocks.append({child, index});
    }
  }

  return graph;
}

bool saveModified(const QWidget *self, const Graph &graph,
                  QStringList &failed) {
  failed.clear();

  for (const Sheet &sheet : graph.sheets) {
    if (!sheet.modified) continue;
    if (AppInstances::requestSave(self, sheet.window, sheet.path)) continue;

    failed.append(QDir::toNativeSeparators(sheet.path));
  }

  return failed.isEmpty();
}

bool prepareTemps(Graph &graph, const QString &tempPrefix,
                  QByteArray &topContent, sch::link::NetlistDependents &deps,
                  QString &error) {
  topContent.clear();
  deps = sch::link::NetlistDependents();
  error.clear();

  if (!graph.anyModified()) return true;

  const int count = static_cast<int>(graph.sheets.size());

  // Which sheets QUX must read from a copy: the modified ones, and every
  // sheet with such a sheet anywhere below it. Repeated until nothing
  // changes, which also settles a sheet that names itself.
  QList<bool> needs(count, false);
  for (int i = 0; i < count; ++i) needs[i] = graph.sheets[i].modified;

  for (bool grew = true; grew;) {
    grew = false;
    for (int i = 0; i < count; ++i) {
      if (needs[i]) continue;
      for (const QPair<NodePtr, int> &block : graph.sheets[i].blocks) {
        if (!needs[block.second]) continue;
        needs[i] = true;
        grew     = true;
        break;
      }
    }
  }

  // A temporary name for each such child, beside its original.
  QList<QString> tempBase(count);
  for (int i = 1; i < count; ++i) {
    if (!needs[i]) continue;
    tempBase[i] = tempName(tempPrefix, QStringLiteral("d"),
                           QFileInfo(graph.sheets[i].path).completeBaseName());
  }

  // Blocks pointed at the copies. The trees are the graph's own: the
  // top one a copy of the document, the rest read for this netlist.
  for (int i = 0; i < count; ++i) {
    if (!needs[i]) continue;
    for (const QPair<NodePtr, int> &block : graph.sheets[i].blocks) {
      if (block.second == 0 || !needs[block.second]) continue;
      renameBlock(block.first, tempBase[block.second]);
    }
  }

  // The copies themselves. On any failure, the ones already written go.
  for (int i = 1; i < count; ++i) {
    if (!needs[i]) continue;

    const QString path = QFileInfo(graph.sheets[i].path)
                             .absoluteDir()
                             .filePath(tempBase[i] + QStringLiteral(".qsch"));

    if (!writeTemp(graph.sheets[i].tree, path, error)) {
      for (const QString &written : deps.tempFiles) QFile::remove(written);
      deps = sch::link::NetlistDependents();
      return false;
    }

    deps.tempFiles.append(path);
    deps.names.append(
        {tempBase[i], QFileInfo(graph.sheets[i].path).completeBaseName()});
  }

  // The top sheet always needs its copy once anything below it does;
  // NetlistRun writes it.
  const std::string data = ItemTreeIO::writeString(graph.sheets[0].tree);
  topContent = QByteArray(data.data(), static_cast<qsizetype>(data.size()));

  return true;
}

} // namespace NetlistDeps
