#pragma once

#include <QList>
#include <QString>
#include <QUndoCommand>

#include <ArgUtils.h>
#include <ItemTree.h>

#include "SymPinRefs.h"

class QGraphicsItem;

namespace sch::render {
class SchItemBase;
class SchItemPin;
} // namespace sch::render

// Undo commands for a hierarchical block's pins, beside RemovePinCmd.

// Tells a component its box is about to change. A component's bounds
// are computed from its children, so moving or reshaping one changes
// the component's own geometry -- and Qt must hear of that BEFORE it
// happens (see the ordering note in SchItemBase.h), in both directions.
// A gesture puts one of these FIRST and one LAST among its children:
// redo runs the children in order and undo in reverse, so either way
// one runs before anything moves.
class BlockGeometryCmd : public QUndoCommand {
public:
  BlockGeometryCmd(sch::render::SchItemBase *block, QUndoCommand *parent)
      : QUndoCommand(parent), comp(block) {}

  void undo() override { notify(); }
  void redo() override { notify(); }

protected:
  void notify();

  sch::render::SchItemBase *comp = nullptr;
};

// Adds a new CHILD element to a placed component: a pin (a block's
// port, from Draw Hierarchical Entry) or an attribute (Add New
// Attribute). Its record goes LAST among the symbol's records of its
// kind -- a new port last in the pin order, a new attribute after the
// others, as in QSpice.
//
// The item is built by the caller, already parented to the component;
// this command takes it over. While undone, the command owns it.
class AddChildCmd : public QUndoCommand {
public:
  AddChildCmd(sch::render::SchItemBase *newItem, const NodePtr &symbolNode,
              const QString &text, QUndoCommand *parent = nullptr);
  ~AddChildCmd() override;

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemBase *child = nullptr;
  QGraphicsItem            *comp  = nullptr;
  NodePtr                   node;
  NodePtr                   symNode;
  bool                      added = true; // in the scene as built
};

// A new pin: AddChildCmd as "Add Port".
class AddPinCmd : public AddChildCmd {
public:
  AddPinCmd(sch::render::SchItemPin *newPin, const NodePtr &symbolNode,
            QUndoCommand *parent = nullptr);
};

// Moves a pin's LABEL on its own: its offset from the pin's point (pt2).
class SetPinLabelOffsetCmd : public QUndoCommand {
public:
  SetPinLabelOffsetCmd(sch::render::SchItemPin *target, const Point &from,
                       const Point &to, QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemPin *pin = nullptr;
  Point                    oldOffset;
  Point                    newOffset;
};

// Puts a symbol's pins -- or, with `kind` QPI::TEXT, its texts -- into a
// new ORDER: the order of their records, which for pins is the block's
// port order and for texts says which is the refdes. `newOrder` holds
// the nodes of that kind, all of them, in the order wanted. Pin
// references follow the pins (SymPinRefs).
class ReorderPinsCmd : public QUndoCommand {
public:
  ReorderPinsCmd(const NodePtr &symbolNode, const QList<NodePtr> &newOrder,
                 QUndoCommand *parent = nullptr, QPI kind = QPI::PIN);

  void undo() override;
  void redo() override;

protected:
  void apply(const QList<NodePtr> &order);

  NodePtr        symNode;
  QList<NodePtr> oldOrder;
  QList<NodePtr> newOrder;
  SymPinRefs     pinRefs;
};
