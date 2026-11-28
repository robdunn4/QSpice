#pragma once

#include <QUndoCommand>

#include <cstddef>

#include <ItemTree.h>

#include "SymPinRefs.h"

class QGraphicsItem;
class QGraphicsScene;

namespace sch::render {
class SchItemPin;
}

// Removes one PIN from a placed component -- a hierarchical block's
// port, from its pin menu's "Delete this port".
//
// Not AddRemElemsCmd. That command handles top-level elements, and on
// undo it reattaches a node with TreeNode::addLast(), which is harmless
// for wires but wrong for a pin: a symbol's pin ORDER is the order of
// its pin records, and it is what the block's ports are matched by. So
// this one remembers the pin's index among its siblings and puts it back
// exactly there, and puts the scene item back under the same component.
class RemovePinCmd : public QUndoCommand {
public:
  RemovePinCmd(sch::render::SchItemPin *target, QUndoCommand *parent = nullptr);
  ~RemovePinCmd() override;

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemPin *pin   = nullptr;
  QGraphicsItem           *comp  = nullptr; // the scene parent
  QGraphicsScene          *scene = nullptr;

  NodePtr     node;
  NodePtr     parentNode; // the symbol node the pin record hangs from
  std::size_t index = 0;  // among parentNode's children

  SymPinRefs pinRefs; // the symbol's references to its pins

  bool removed = false;
};
