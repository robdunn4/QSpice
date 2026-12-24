#include "SetSymFieldCmd.h"

#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QObject>

#include <ItemDesc.h>
#include <ItemLib.h>
#include <ItemPin.h>
#include <ItemShort.h>
#include <ItemText.h>
#include <ItemType.h>
#include <SchItemBase.h>
#include <SchStringDecode.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

namespace {

QString fieldName(SetSymFieldCmd::Field field) {
  switch (field) {
  case SetSymFieldCmd::Field::Type:
    return QObject::tr("Symbol Type");
  case SetSymFieldCmd::Field::Description:
    return QObject::tr("Description");
  case SetSymFieldCmd::Field::ShortedPins:
    return QObject::tr("Shorted Pins");
  case SetSymFieldCmd::Field::LibraryFile:
    return QObject::tr("Library File");
  case SetSymFieldCmd::Field::TextContent:
    return QObject::tr("Attribute");
  case SetSymFieldCmd::Field::PinNet:
    return QObject::tr("Pin Net");
  case SetSymFieldCmd::Field::TextComment:
    return QObject::tr("Comment");
  case SetSymFieldCmd::Field::TextHidden:
    return QObject::tr("Visible");
  }

  return QObject::tr("Symbol Field");
}

} // namespace

SetSymFieldCmd::SetSymFieldCmd(const NodePtr &node, Field field,
                               const QString &oldValue, const QString &newValue,
                               SchItemBase *comp, QUndoCommand *parent)
    : QUndoCommand(fieldName(field), parent), node(node), field(field),
      oldValue(oldValue), newValue(newValue), comp(comp) {
  if (field == Field::LibraryFile && node != nullptr)
    libExisted = (node->findFirstOf(QPI::LIB) != nullptr);
}

void SetSymFieldCmd::apply(const QString &value) {
  if (node == nullptr) return;

  // Encoded on the way in, as every other write-back does: Windows-1252
  // where it fits, UTF-8 with a BOM where it does not. The symbol TYPES
  // include characters like 0xD8 and 0x80 that only exist in the high
  // half of 1252, so this is not theoretical.
  const std::string encoded = sch::core::encodeQSpiceString(value);

  // The labels may change SIZE -- a longer value, a Programmable
  // Attribute's "Value=2K" becoming "Value=2.2K" -- so each one is told
  // BEFORE its record changes, while it still reports its old bounds.
  // Qt takes an item out of the scene's index by the bounds it reports
  // at that moment; told afterwards, it would search the new bounds and
  // leave a stale entry behind (see the ordering note in SchItemBase.h),
  // and only repainting, as before, left the old text's area unpainted.
  const QList<SchItemBase *> items = refreshed();
  for (SchItemBase *item : items) item->displayChanged();

  switch (field) {
  case Field::Type:
    if (const NodePtr rec = record(QPI::TYPE))
      std::static_pointer_cast<ItemType>(rec->item())->text.setValue(encoded);
    break;

  case Field::Description:
    if (const NodePtr rec = record(QPI::DESC))
      std::static_pointer_cast<ItemDesc>(rec->item())->text.setValue(encoded);
    break;

  case Field::ShortedPins:
    // A BOOL, not text: the pane shows "true"/"false" because that is
    // what the file reads like, but the record holds the real thing.
    if (const NodePtr rec = record(QPI::SHORTED))
      std::static_pointer_cast<ItemShort>(rec->item())
          ->bShorted.setValue(
              value.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0);
    break;

  case Field::LibraryFile:
    applyLibFile(value, encoded);
    break;

  case Field::TextContent:
    if (const ItemTextPtr rec =
            std::static_pointer_cast<ItemText>(node->item()))
      rec->text.setValue(ArgString(encoded).quote().getValue());
    break;

  case Field::PinNet:
    if (const ItemPinPtr rec = std::static_pointer_cast<ItemPin>(node->item()))
      rec->netName.setValue(ArgString(encoded).quote().getValue());
    break;

  // One BIT of the flags each; the others are left as they are.
  case Field::TextComment:
  case Field::TextHidden:
    if (const ItemTextPtr rec =
            std::static_pointer_cast<ItemText>(node->item())) {
      const bool on =
          value.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
      ArgTextFlags &flags   = rec->textFlags;
      const bool    comment = (field == Field::TextComment);
      if (comment && on) flags.setComment();
      else if (comment) flags.clearComment();
      else if (on) flags.setHidden();
      else flags.clearHidden();
    }
    break;
  }

  // The component repaints as a whole: a changed refdes or pin net moves
  // what is drawn, and the label is a CHILD item, so updating the
  // component alone would leave it stale.
  if (comp != nullptr) comp->update();
  for (SchItemBase *item : items) item->update();
}

QList<SchItemBase *> SetSymFieldCmd::refreshed() const {
  QList<SchItemBase *> items;

  if (comp != nullptr)
    for (QGraphicsItem *child : comp->childItems())
      if (SchItemBase *schItem = dynamic_cast<SchItemBase *>(child))
        items.append(schItem);

  if (refreshScene != nullptr)
    for (QGraphicsItem *item : refreshScene->items())
      if (item->parentItem() == nullptr)
        if (SchItemBase *schItem = dynamic_cast<SchItemBase *>(item))
          items.append(schItem);

  return items;
}

NodePtr SetSymFieldCmd::record(QPI kind) {
  if (node == nullptr || node->getEnumID() != QPI::SYM) return node;

  if (const NodePtr found = node->findFirstOf(kind)) return found;

  // Added in RECORD ORDER, which is file order -- the same node each
  // redo, so later commands holding it still find it.
  if (created == nullptr) created = TreeNode::make(ItemBase::makeItem(kind));
  return node->addLast(created);
}

void SetSymFieldCmd::applyLibFile(const QString     &value,
                                  const std::string &encoded) {
  NodePtr lib = node->findFirstOf(QPI::LIB);

  // Back to nothing, on a symbol that had no record: take ours out
  // again, keeping it so a redo puts back the very same node.
  if (value.isEmpty() && !libExisted) {
    if (lib != nullptr) createdLib = lib->detach();
    return;
  }

  if (lib == nullptr) {
    if (createdLib == nullptr) createdLib = TreeNode::make(ItemLib::makePtr());

    // addLast() inserts in RECORD ORDER, which is file order.
    lib = node->addLast(createdLib);
    if (lib == nullptr) return;
  }

  if (const ItemLibPtr rec = std::static_pointer_cast<ItemLib>(lib->item()))
    rec->libText.setValue(encoded);
}

void SetSymFieldCmd::undo() {
  apply(oldValue);

  // A record this command added goes again.
  if (created != nullptr && created->parent() != nullptr) created->detach();
}
void SetSymFieldCmd::redo() { apply(newValue); }
