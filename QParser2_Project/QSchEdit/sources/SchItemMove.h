#pragma once
#include <QGraphicsItem>
#include <QPointF>
#include <cmath>

#include <SchItemBase.h>

// Uniformly treats "item position" across both our model-backed
// SchItemBase-derived wrapper items and any other plain QGraphicsItem
// that might exist in a scene without a backing model (there are none
// today -- the hard-coded test graphics this originally also covered
// have been removed now that real content is fully wired up -- but the
// fallback costs nothing and keeps this safe for e.g. future UI-only
// overlay items).
//
// Several SchItemBase-derived classes keep Qt's own pos() fixed at
// (0,0) and track their position purely through their own model fields
// instead (drawing directly from those fields in paint()/boundingRect())
// -- for those, plain pos()/setPos() would silently read/write the
// wrong thing. Used by both the live move-drag code in SchViewInteract
// and MoveItemsCmd's undo()/redo(), so a move always round-trips
// through moveTo() (and therefore updates the actual model).
inline QPointF schItemPosition(QGraphicsItem *item) {
  if (sch::render::SchItemBase *schItem =
          dynamic_cast<sch::render::SchItemBase *>(item)) {
    const Point p = schItem->getPosition();
    return QPointF(p.x, p.y);
  }
  return item->pos();
}

inline void setSchItemPosition(QGraphicsItem *item, QPointF newPos) {
  if (sch::render::SchItemBase *schItem =
          dynamic_cast<sch::render::SchItemBase *>(item)) {
    schItem->moveTo(Point(static_cast<int>(std::lround(newPos.x())),
                          static_cast<int>(std::lround(newPos.y()))));
  } else {
    item->setPos(newPos);
  }
}

// Items being moved -- dragged, or floating in a placement -- draw on top
// of everything else. Each is raised by kMoveLiftZ, so they keep their
// order among themselves: above every drawing-order rank, below the
// editor's decorations.
inline constexpr double kMoveLiftZ = 50.0;
static_assert(kMoveLiftZ < sch::render::SchItemBase::kZDecoration);

inline void liftForMove(QGraphicsItem *item) {
  item->setZValue(item->zValue() + kMoveLiftZ);
}

// Back in its place: an element's Z worked out afresh, in case the move
// changed it (a wire renamed into a bus); anything else lowered again.
inline void lowerAfterMove(QGraphicsItem *item) {
  if (sch::render::SchItemBase *schItem =
          dynamic_cast<sch::render::SchItemBase *>(item)) {
    schItem->refreshDrawZ();
    return;
  }
  item->setZValue(item->zValue() - kMoveLiftZ);
}
