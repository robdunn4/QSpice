#include "SymPinRefs.h"

#include <memory>

#include <ItemArc3P.h>
#include <ItemArc4P.h>
#include <ItemCoil.h>
#include <ItemEllipse.h>
#include <ItemLine.h>
#include <ItemRect.h>
#include <ItemText.h>
#include <ItemTriangle.h>
#include <ItemZigzag.h>

namespace {

template <typename T> ArgPinNdx *fieldOf(const NodePtr &node) {
  const std::shared_ptr<T> rec = std::static_pointer_cast<T>(node->item());
  return (rec != nullptr) ? &rec->pinNdx : nullptr;
}

// The symbol's pins, in record order.
QList<NodePtr> pinsOf(const NodePtr &symNode) {
  QList<NodePtr> pins;
  for (const NodePtr &child : symNode->children())
    if (child->getEnumID() == QPI::PIN) pins.append(child);
  return pins;
}

} // namespace

ArgPinNdx *SymPinRefs::pinNdxOf(const NodePtr &node) {
  if (node == nullptr) return nullptr;

  switch (node->getEnumID()) {
  case QPI::ARC3P:
    return fieldOf<ItemArc3P>(node);
  case QPI::ARC4P:
    return fieldOf<ItemArc4P>(node);
  case QPI::COIL:
    return fieldOf<ItemCoil>(node);
  case QPI::ELLIPSE:
    return fieldOf<ItemEllipse>(node);
  case QPI::LINE:
    return fieldOf<ItemLine>(node);
  case QPI::RECT:
    return fieldOf<ItemRect>(node);
  case QPI::TEXT:
    return fieldOf<ItemText>(node);
  case QPI::TRIANGLE:
    return fieldOf<ItemTriangle>(node);
  case QPI::ZIGZAG:
    return fieldOf<ItemZigzag>(node);
  default:
    return nullptr;
  }
}

void SymPinRefs::capture(const NodePtr &symNode) {
  sym = nullptr;
  refs.clear();
  if (symNode == nullptr || symNode->getEnumID() != QPI::SYM) return;

  sym                       = symNode;
  const QList<NodePtr> pins = pinsOf(symNode);
  for (const NodePtr &child : symNode->children()) {
    const ArgPinNdx *field = pinNdxOf(child);
    if (field == nullptr) continue;

    const int index = field->getValue();
    if (index < 0 || index >= pins.size()) continue;

    refs.append(Ref{child, pins.at(index), index});
  }
}

void SymPinRefs::retarget() {
  if (sym == nullptr) return;

  const QList<NodePtr> pins = pinsOf(sym);
  for (const Ref &ref : refs)
    if (ArgPinNdx *field = pinNdxOf(ref.record))
      field->setValue(static_cast<int>(pins.indexOf(ref.pin)));
}

void SymPinRefs::restore() {
  for (const Ref &ref : refs)
    if (ArgPinNdx *field = pinNdxOf(ref.record)) field->setValue(ref.oldIndex);
}
