#include "SchEditAnchor.h"

#include <QBrush>
#include <QPainter>
#include <QPen>

SchEditAnchor::SchEditAnchor(QGraphicsItem *parent) : QGraphicsItem(parent) {
  setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
  setZValue(1001.0); // above the edit box itself
}

void SchEditAnchor::setActive(bool on) {
  if (on == active) return;
  active = on;
  update();
}

QRectF SchEditAnchor::boundingRect() const {
  // Always sized for the outer ring, active or not -- the ring appears
  // and disappears as the active point changes, and a boundingRect that
  // changed with it would need a prepareGeometryChange() on every
  // reanchor for no benefit.
  const double r = kOuterRadius + 1.0; // +1 for the pen width
  return QRectF(-r, -r, r * 2, r * 2);
}

void SchEditAnchor::paint(QPainter *painter, const QStyleOptionGraphicsItem *,
                          QWidget *) {
  painter->setRenderHint(QPainter::Antialiasing, true);

  QPen pen(Qt::black);
  pen.setCosmetic(true);
  painter->setPen(pen);

  // Every point -- active or not -- is a red-filled, black-bordered
  // circle. The ACTIVE one is distinguished by the larger unfilled ring
  // around it, not by the fill, so all nine read as equally clickable.
  painter->setBrush(QBrush(Qt::red));
  painter->drawEllipse(QPointF(0.0, 0.0), kInnerRadius, kInnerRadius);

  if (!active) return;

  painter->setBrush(Qt::NoBrush);
  painter->drawEllipse(QPointF(0.0, 0.0), kOuterRadius, kOuterRadius);
}
