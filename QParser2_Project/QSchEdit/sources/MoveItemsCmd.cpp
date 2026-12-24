#include "MoveItemsCmd.h"

#include <QGraphicsItem>
#include <QObject>

#include "SchItemMove.h"

MoveItemsCmd::MoveItemsCmd(const QList<QGraphicsItem *> &items,
                           const QList<QPointF>         &oldPos,
                           const QList<QPointF> &newPos, QUndoCommand *parent)
    : QUndoCommand(items.size() == 1 ? QObject::tr("Move Item")
                                     : QObject::tr("Move Items"),
                   parent),
      items(items), oldPos(oldPos), newPos(newPos) {}

void MoveItemsCmd::undo() {
  for (int i = 0; i < items.size(); ++i)
    setSchItemPosition(items[i], oldPos[i]);
}

void MoveItemsCmd::redo() {
  for (int i = 0; i < items.size(); ++i)
    setSchItemPosition(items[i], newPos[i]);
}
