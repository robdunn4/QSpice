#pragma once

#include <QList>
#include <QPointF>
#include <QUndoCommand>

class QGraphicsItem;

// Undo/redo command for a single move-drag of one or more QGraphicsItems.
// Captures each item's position before and after the drag so undo()/
// redo() can restore either end directly, rather than replaying the
// drag's incremental per-frame deltas. Restoring goes through
// setSchItemPosition() (SchItemMove.h), which routes through moveTo()
// -- and therefore updates the underlying model -- for real,
// QParser2_Shared-backed items, falling back to plain setPos() for
// anything else (no such items exist today, but the fallback is free).
class MoveItemsCmd : public QUndoCommand {
public:
  MoveItemsCmd(const QList<QGraphicsItem *> &items,
               const QList<QPointF> &oldPos, const QList<QPointF> &newPos,
               QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  QList<QGraphicsItem *> items;
  QList<QPointF>         oldPos;
  QList<QPointF>         newPos;
};
