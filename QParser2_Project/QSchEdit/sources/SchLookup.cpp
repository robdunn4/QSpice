#include "SchLookup.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGraphicsItem>
#include <QObject>

#include <ItemSym.h>
#include <ItemText.h>
#include <ItemTreeIO.h>
#include <QSpiceInstall.h>
#include <SchItemComp.h>

using sch::progattr::LookupSource;
using sch::progattr::LookupStatus;
using sch::render::SchItemComp;

namespace SchLookup {
namespace {

// A .qsym read as SymFolders reads one: as bytes, the four-byte header
// optional. The «symbol» node, or nullptr.
NodePtr readSymbol(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return nullptr;

  const QByteArray bytes = file.readAll();
  file.close();

  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())),
      false);
  if (!result.ok) return nullptr;

  const NodePtr root = result.tree.root();
  if (root != nullptr && root->getEnumID() == QPI::SYM) return root;
  return nullptr;
}

QString symbolNameOf(const NodePtr &symNode) {
  if (symNode == nullptr) return QString();
  const ItemSymPtr sym = std::static_pointer_cast<ItemSym>(symNode->item());
  return sch::progattr::decodeRecordString(sym->text.getValue()).trimmed();
}

void collectComponents(const NodePtr &node, std::vector<NodePtr> &out) {
  if (node == nullptr) return;

  if (node->getEnumID() == QPI::COMP) {
    out.push_back(node);
    return;
  }

  for (const NodePtr &child : node->children()) collectComponents(child, out);
}

} // namespace

QString repositoryPath() {
  const QString &install = sch::link::install::installPath();
  if (install.isEmpty()) return QString();
  return QDir(install).filePath(QStringLiteral("Repository"));
}

LookupSource sourceFor() {
  LookupSource source;

  const QString repo = repositoryPath();
  source.load        = [repo](const QString &symbolName, const QString &file,
                       LookupStatus &status, QString &detail) -> NodePtr {
    const QDir folder(QDir(repo).filePath(symbolName));
    if (repo.isEmpty() || !folder.exists()) {
      status = LookupStatus::MissingFolder;
      detail = QDir::toNativeSeparators(folder.path());
      return nullptr;
    }

    const QString path = folder.filePath(file + QStringLiteral(".qsym"));
    detail             = QDir::toNativeSeparators(path);
    if (!QFileInfo::exists(path)) {
      status = LookupStatus::MissingFile;
      return nullptr;
    }

    const NodePtr sym = readSymbol(path);
    status = (sym == nullptr) ? LookupStatus::ReadError : LookupStatus::Merged;
    return sym;
  };

  return source;
}

QString instanceName(const NodePtr &compNode) {
  const NodePtr sym =
      (compNode == nullptr) ? nullptr : compNode->findFirstOf(QPI::SYM);
  if (sym == nullptr) return QString();

  for (const NodePtr &child : sym->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;
    const ItemTextPtr text = std::static_pointer_cast<ItemText>(child->item());
    return sch::progattr::decodeRecordString(text->text.getValue());
  }

  return symbolNameOf(sym);
}

QString warningFor(const sch::progattr::LookupPlan &plan,
                   const QString                   &instance) {
  return plan.problems(instance).join(QLatin1Char('\n'));
}

Report rebuildAll(const NodePtr &root) {
  Report report;

  std::vector<NodePtr> comps;
  collectComponents(root, comps);

  const LookupSource source = sourceFor();

  for (const NodePtr &comp : comps) {
    const NodePtr sym = comp->findFirstOf(QPI::SYM);
    if (!sch::progattr::hasLookup(sym)) continue;

    const sch::progattr::LookupPlan plan =
        sch::progattr::planLookups(sym, source);
    sch::progattr::applyPlan(sym, plan, true);

    const QString name = instanceName(comp);
    if (plan.changed)
      report.changed.append(
          QObject::tr("%1: LOOKUP symbol rebuilt from the Repository")
              .arg(name));

    const QString pins = plan.pinCountNote(name);
    if (!pins.isEmpty()) report.notes.append(pins);

    const QStringList problems = plan.problems(name);
    report.problems += problems;
    if (!problems.isEmpty())
      report.warnings.insert(comp.get(), problems.join(QLatin1Char('\n')));
  }

  return report;
}

void showWarnings(const QList<QGraphicsItem *> &items, const Report &report) {
  for (QGraphicsItem *item : items) {
    SchItemComp *comp = dynamic_cast<SchItemComp *>(item);
    if (comp == nullptr || comp->node() == nullptr) continue;
    comp->setLookupWarning(report.warnings.value(comp->node().get()));
  }
}

} // namespace SchLookup
