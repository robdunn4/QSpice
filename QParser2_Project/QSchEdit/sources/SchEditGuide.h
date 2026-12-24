#pragma once

#include <QGraphicsItem>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <cmath>

#include <SchItemBase.h>

// The live-edit guide overlay: dashed construction lines and dots,
// showing what an element's handles mean. Owned by SchViewInteract and
// refreshed wherever the handles are.
//
// Lines use a cosmetic pen and dots are sized in DEVICE pixels, so the
// guide stays the same weight at any zoom -- it is an annotation of the
// element, not part of it, the same reasoning as the junction dots.
//
// Header-only and meta-object-free: no signals, no slots.
class SchEditGuide : public QGraphicsItem {
public:
  SchEditGuide() {
    // Above the element it annotates, beneath the handles.
    setZValue(sch::render::SchItemBase::kZDecoration);
    setAcceptedMouseButtons(Qt::NoButton); // never steals a click
  }

  // Scene coordinates.
  void setGuide(const QPainterPath &dashed, const QList<QPointF> &dots) {
    prepareGeometryChange();
    dashed_ = dashed;
    dots_   = dots;
  }

  QRectF boundingRect() const override {
    QRectF r = dashed_.boundingRect();
    for (const QPointF &p : dots_) r |= QRectF(p, QSizeF(0.0, 0.0));

    // Room for the dot's radius at any reasonable zoom.
    return r.adjusted(-kSlack, -kSlack, kSlack, kSlack);
  }

  void paint(QPainter *painter, const QStyleOptionGraphicsItem *,
             QWidget *) override {
    painter->setRenderHint(QPainter::Antialiasing, true);

    QPen pen(QColor(0x60, 0x60, 0x60));
    pen.setCosmetic(true);
    pen.setStyle(Qt::DashLine);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(dashed_);

    // Dots in device pixels: divide out the view's scale.
    const QTransform xform = painter->transform();
    const double     scale = std::hypot(xform.m11(), xform.m12());
    const double     r     = (scale > 0.0) ? kDotRadiusPx / scale : 0.0;

    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(0x60, 0x60, 0x60));
    for (const QPointF &p : dots_) painter->drawEllipse(p, r, r);
  }

protected:
  static constexpr double kDotRadiusPx = 3.0;
  static constexpr double kSlack       = 200.0;

  QPainterPath   dashed_;
  QList<QPointF> dots_;
};
