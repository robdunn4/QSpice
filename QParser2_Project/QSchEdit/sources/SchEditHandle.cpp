#include "SchEditHandle.h"

#include <QPainter>
#include <QPen>

SchEditHandle::SchEditHandle(QGraphicsItem *parent) : QGraphicsItem(parent) {
  setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
  setZValue(1000.0); // always drawn above ordinary schematic content
}

QRectF SchEditHandle::boundingRect() const {
  return QRectF(-kHalfSize, -kHalfSize, kHalfSize * 2, kHalfSize * 2);
}

void SchEditHandle::paint(QPainter *painter, const QStyleOptionGraphicsItem *,
                          QWidget *) {
  QPen pen(Qt::black);
  pen.setCosmetic(true);
  painter->setPen(pen);
  painter->setBrush(QColor(255, 255, 0));
  painter->drawRect(boundingRect());
}
