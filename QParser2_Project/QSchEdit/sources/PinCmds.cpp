#include "PinCmds.h"

#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QObject>

#include <SchItemBase.h>
#include <SchItemPin.h>

using sch::render::SchItemBase;
using sch::render::SchItemPin;

// ---------------------------------------------------------------------------
// BlockGeometryCmd
// ---------------------------------------------------------------------------

void BlockGeometryCmd::notify() {
  if (comp != nullptr) comp->displayChanged();
}

// ---------------------------------------------------------------------------
// AddChildCmd, AddPinCmd
// ---------------------------------------------------------------------------

AddChildCmd::AddChildCmd(SchItemBase *newItem, const NodePtr &symbolNode,
                         const QString &text, QUndoCommand *parent)
    : QUndoCommand(text, parent), child(newItem), symNode(symbolNode) {
  if (child == nullptr) return;

  comp = child->parentItem();
  node = child->node();
}

AddChildCmd::~AddChildCmd() {
  // Undone: the item is this command's. Otherwise its component's.
  if (!added) delete child;
}

void AddChildCmd::redo() {
  if (child == nullptr) return;

  // The record, last of its kind -- addLast() keeps it within the
  // symbol's run of records of that kind. Not yet in the tree the first
  // time, when the item was built just before this was pushed.
  if (node != nullptr && symNode != nullptr && node->parent() == nullptr)
    symNode->addLast(node);

  if (added) return;

  if (SchItemBase *owner = dynamic_cast<SchItemBase *>(comp))
    owner->displayChanged();

  if (comp != nullptr) child->setParentItem(comp);
  added = true;
}

void AddChildCmd::undo() {
  if (child == nullptr || !added) return;

  if (SchItemBase *owner = dynamic_cast<SchItemBase *>(comp))
    owner->displayChanged();

  if (child->scene() != nullptr) child->scene()->removeItem(child);
  child->setParentItem(nullptr);

  if (node != nullptr) node->detach();

  added = false;
}

AddPinCmd::AddPinCmd(SchItemPin *newPin, const NodePtr &symbolNode,
                     QUndoCommand *parent)
    : AddChildCmd(newPin, symbolNode, QObject::tr("Add Port"), parent) {}

// ---------------------------------------------------------------------------
// SetPinLabelOffsetCmd
// ---------------------------------------------------------------------------

SetPinLabelOffsetCmd::SetPinLabelOffsetCmd(SchItemPin  *target,
                                           const Point &from, const Point &to,
                                           QUndoCommand *parent)
    : QUndoCommand(parent), pin(target), oldOffset(from), newOffset(to) {
  setText(QObject::tr("Move Pin Label"));
}

void SetPinLabelOffsetCmd::undo() {
  if (pin != nullptr) pin->setLabelOffset(oldOffset);
}

void SetPinLabelOffsetCmd::redo() {
  if (pin != nullptr) pin->setLabelOffset(newOffset);
}

// ---------------------------------------------------------------------------
// ReorderPinsCmd
// ---------------------------------------------------------------------------

ReorderPinsCmd::ReorderPinsCmd(const NodePtr        &symbolNode,
                               const QList<NodePtr> &order,
                               QUndoCommand *parent, QPI kind)
    : QUndoCommand(parent), symNode(symbolNode), newOrder(order) {
  setText((kind == QPI::TEXT) ? QObject::tr("Attribute Order")
                              : QObject::tr("Pin Order"));

  if (symNode == nullptr) return;

  for (const NodePtr &child : symNode->children())
    if (child->getEnumID() == kind) oldOrder.append(child);
}

void ReorderPinsCmd::redo() {
  pinRefs.capture(symNode);
  apply(newOrder);
  pinRefs.retarget();
}

void ReorderPinsCmd::undo() {
  apply(oldOrder);
  pinRefs.restore();
}

void ReorderPinsCmd::apply(const QList<NodePtr> &order) {
  if (symNode == nullptr) return;

  // Every one out, then back in the order given. addLast() puts each at
  // the end of the symbol's run of records of its kind, so they come
  // back together, in that order, wherever the run sits among the others.
  for (const NodePtr &pinNode : order) pinNode->detach();
  for (const NodePtr &pinNode : order) symNode->addLast(pinNode);
}
