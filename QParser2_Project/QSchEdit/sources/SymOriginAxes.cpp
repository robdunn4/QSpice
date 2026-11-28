#include "SymOriginAxes.h"

#include <QPainter>
#include <QPen>

#include <algorithm>
#include <cmath>

#include <RenderStyle.h>
#include <SchPen.h>

namespace symorigin {

namespace {

// In scene units, as measured from QSpice's symbol editor.
constexpr double kTickStep     = 100.0; // the electrical grid
constexpr double kTickHalf     = 25.0;  // each tick's half length
constexpr double kOriginRadius = 8.0;

// Never smaller than these, in device pixels.
constexpr double kMinTickGapPx  = 8.0;
constexpr double kMinTickHalfPx = 4.0;
constexpr double kMinRadiusPx   = 4.0;

} // namespace

void draw(QPainter *painter, const QRectF &sceneRect) {
  if (painter == nullptr || sceneRect.isEmpty()) return;

  const double scale = sch::render::SchPen::painterScale(painter);
  if (scale <= 0.0) return;

  const QRectF area   = sceneRect.normalized();
  const double radius = std::max(kOriginRadius, kMinRadiusPx / scale);
  const double half   = std::max(kTickHalf, kMinTickHalfPx / scale);

  // A step ten times coarser while the fine one is too dense, none at
  // all when even that is.
  double step = kTickStep;
  if (step * scale < kMinTickGapPx) step *= 10.0;
  if (step * scale < kMinTickGapPx) step = 0.0;

  QPen pen(sch::render::RenderStyle::current().grid, 1);
  pen.setCosmetic(true);
  sch::render::SchPen::enforcePrintMin(pen, painter);

  painter->save();
  painter->setRenderHint(QPainter::Antialiasing, true);
  painter->setPen(pen);
  painter->setBrush(Qt::NoBrush);

  // The X axis, with a tick across it at every step.
  if (area.top() - half <= 0.0 && area.bottom() + half >= 0.0) {
    painter->drawLine(QPointF(area.left(), 0.0), QPointF(area.right(), 0.0));

    if (step > 0.0)
      for (double x = std::ceil(area.left() / step) * step; x <= area.right();
           x += step) {
        if (std::abs(x) < step / 2.0) continue; // the circle is there
        painter->drawLine(QPointF(x, -half), QPointF(x, half));
      }
  }

  // The Y axis, the same way.
  if (area.left() - half <= 0.0 && area.right() + half >= 0.0) {
    painter->drawLine(QPointF(0.0, area.top()), QPointF(0.0, area.bottom()));

    if (step > 0.0)
      for (double y = std::ceil(area.top() / step) * step; y <= area.bottom();
           y += step) {
        if (std::abs(y) < step / 2.0) continue;
        painter->drawLine(QPointF(-half, y), QPointF(half, y));
      }
  }

  painter->drawEllipse(QPointF(0.0, 0.0), radius, radius);
  painter->restore();
}

QRectF extent() {
  return QRectF(-kOriginRadius, -kOriginRadius, kOriginRadius * 2.0,
                kOriginRadius * 2.0);
}

} // namespace symorigin
