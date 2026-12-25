#include "DocRead.h"

#include <QByteArray>
#include <QFile>
#include <QFileInfo>

#include <string>
#include <string_view>

#include <ItemCmp.h>

namespace sch::app {
namespace {

// A failure with `error` and no line: The parser does not keep one per
// record.
ItemTreeIO::ParseResult failure(const std::string &error) {
  ItemTreeIO::ParseResult out;
  out.error = error;
  return out;
}

// "a component at (x,y) has no symbol" for the first such, or empty.
std::string componentWithoutSymbol(const NodePtr &node) {
  if (node->getEnumID() == QPI::COMP &&
      node->findFirstOf(QPI::SYM) == nullptr) {
    const ItemCmpPtr comp = std::static_pointer_cast<ItemCmp>(node->item());
    const Point      at   = comp->pt1.getValue();
    return "a component at (" + std::to_string(at.x) + "," +
           std::to_string(at.y) + ") has no symbol";
  }
  for (const NodePtr &child : node->children()) {
    const std::string found = componentWithoutSymbol(child);
    if (!found.empty()) return found;
  }
  return std::string();
}

} // namespace

ItemTreeIO::ParseResult readDocument(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    ItemTreeIO::ParseResult failed;
    failed.error = file.errorString().toStdString();
    return failed;
  }
  const QByteArray bytes = file.readAll();

  const QString suffix = QFileInfo(path).suffix();
  const bool    isSymbol =
      suffix.compare(QStringLiteral("qsym"), Qt::CaseInsensitive) == 0;
  const bool isSchematic =
      suffix.compare(QStringLiteral("qsch"), Qt::CaseInsensitive) == 0;

  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())),
      !isSymbol);
  if (!result.ok) return result;

  // Parsed is not yet valid (Robert, 2026-12-19): A .qsch holds a
  // schematic, a .qsym a symbol, and every component its symbol.  Other
  // file names are not checked.
  const QPI root = result.tree.root()->getEnumID();
  if (isSchematic && root != QPI::SCH)
    return failure("the top-level record is a " +
                   std::string(ItemTypes::getStr(root)) + ", not a schematic");
  if (isSymbol && root != QPI::SYM)
    return failure("the top-level record is a " +
                   std::string(ItemTypes::getStr(root)) + ", not a symbol");

  const std::string bare = componentWithoutSymbol(result.tree.root());
  if (!bare.empty()) return failure(bare);
  return result;
}

} // namespace sch::app
