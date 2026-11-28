#include "PlaceIcons.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {

// The cursor's own size, in device-independent pixels -- the size of the
// system's arrow.
constexpr int kCursorSize = 32;

// The "A" box: a white rounded box with a black edge and a bold black
// "A", in `box`. Shared by the menu icon and the pointer.
void drawAttrBadge(QPainter &painter, const QRectF &box, const QColor &ink,
                   const QColor &paper, double edge, const QFont &font) {
  QPen pen(ink, edge);
  pen.setJoinStyle(Qt::RoundJoin);
  painter.setPen(pen);
  painter.setBrush(paper);

  const double radius = box.height() * 0.16;
  painter.drawRoundedRect(box, radius, radius);

  QFont letter(font);
  letter.setBold(true);
  letter.setPixelSize(
      std::max(1, static_cast<int>(std::lround(box.height() * 0.80))));
  painter.setFont(letter);
  painter.setPen(ink);
  painter.drawText(box, Qt::AlignCenter, QStringLiteral("A"));
}

// A cursor pixmap: `kCursorSize` device-independent pixels square at
// `ratio`, with the arrow already drawn -- the badge goes on top.
QPixmap arrowPixmap(double ratio, double &scale) {
  scale            = std::max(1.0, ratio);
  const int pixels = static_cast<int>(std::lround(kCursorSize * scale));

  QPixmap pixmap(pixels, pixels);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.scale(scale, scale);

  // The arrow: white, edged in black, its tip at (1.5, 1.5).
  QPainterPath arrow(QPointF(1.5, 1.5));
  arrow.lineTo(1.5, 21.0);
  arrow.lineTo(6.0, 16.5);
  arrow.lineTo(9.5, 24.5);
  arrow.lineTo(12.5, 23.2);
  arrow.lineTo(9.0, 15.5);
  arrow.lineTo(15.0, 15.5);
  arrow.closeSubpath();

  QPen pen(Qt::black, 1.0);
  pen.setJoinStyle(Qt::RoundJoin);
  painter.setPen(pen);
  painter.setBrush(Qt::white);
  painter.drawPath(arrow);

  return pixmap;
}

} // namespace

QPixmap placeicons::portButton(int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);

  const QColor ink   = dark ? QColor(235, 235, 235) : QColor(60, 60, 70);
  const QColor paper = dark ? QColor(70, 70, 76) : QColor(Qt::white);

  // Whole pixels, so the lead and square stay crisp when small.
  const int    edge = std::max(1, static_cast<int>(std::lround(size * 0.10)));
  const int    side = static_cast<int>(std::lround(size * 0.50));
  const int    left = size - side - static_cast<int>(std::lround(size * 0.06));
  const int    top  = (size - side) / 2;
  const double half = edge / 2.0;

  QPen pen(ink, edge);
  pen.setJoinStyle(Qt::MiterJoin);
  pen.setCapStyle(Qt::FlatCap);
  painter.setPen(pen);

  // The lead, from the left into the square's middle -- a pin's wire.
  const double mid = top + side / 2.0;
  painter.drawLine(QPointF(std::lround(size * 0.06), mid), QPointF(left, mid));

  painter.setBrush(paper);
  painter.drawRect(QRectF(left + half, top + half, side - edge, side - edge));

  return pixmap;
}

QPixmap placeicons::attrButton(int size, bool dark, const QFont &font) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::TextAntialiasing);

  const QColor ink   = dark ? QColor(235, 235, 235) : QColor(60, 60, 70);
  const QColor paper = dark ? QColor(70, 70, 76) : QColor(Qt::white);
  const double edge  = std::max(1.0, size * 0.07);

  const double inset = size * 0.10 + edge / 2.0;
  drawAttrBadge(painter,
                QRectF(inset, inset, size - inset * 2.0, size - inset * 2.0),
                ink, paper, edge, font);

  return pixmap;
}

QCursor placeicons::attrCursor(double ratio, const QFont &font) {
  double  scale  = 1.0;
  QPixmap pixmap = arrowPixmap(ratio, scale);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.scale(scale, scale);

  drawAttrBadge(painter, QRectF(16.5, 17.5, 14.0, 13.0), Qt::black, Qt::white,
                1.0, font);
  painter.end();

  pixmap.setDevicePixelRatio(scale);

  // The hot spot is in device-independent pixels.
  return QCursor(pixmap, 1, 1);
}

QCursor placeicons::pinCursor(double ratio) {
  double  scale  = 1.0;
  QPixmap pixmap = arrowPixmap(ratio, scale);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.scale(scale, scale);

  // The lead and square, first in white a little wider -- an edge that
  // keeps them visible on a dark background -- then in black.
  const QLineF lead(QPointF(16.0, 25.5), QPointF(23.0, 25.5));
  const QRectF square(23.0, 22.0, 7.0, 7.0);

  painter.setBrush(Qt::NoBrush);
  painter.setPen(QPen(Qt::white, 3.5));
  painter.drawLine(lead);
  painter.drawRect(square);

  painter.setPen(QPen(Qt::black, 1.5));
  painter.drawLine(lead);
  painter.setBrush(Qt::white);
  painter.drawRect(square);
  painter.end();

  pixmap.setDevicePixelRatio(scale);
  return QCursor(pixmap, 1, 1);
}
