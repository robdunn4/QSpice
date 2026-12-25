#include "ToolIcons.h"

#include "Arrange.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>
#include <QRectF>
#include <QTransform>

#include <algorithm>
#include <cmath>

namespace {

// The lightest a color may stay dark at, on a dark menu (HSL, 0-255).
constexpr int kDarkMenuMinLightness = 160;

// The ZigZag icon's peaks and troughs together.
constexpr int kZigzagTurns = 4;

QIcon fontSizeIcon_;
QIcon textColorIcon_;
QIcon overbarIcon_;
QIcon invertCaseIcon_;

// A transparent square canvas, `size` pixels.
QPixmap canvas(int size) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);
  return pixmap;
}

// The stroke every shape is drawn with: round, about 1/12 of the icon.
QPen strokeOf(const QColor &color, int size) {
  QPen pen(color, std::max(1.25, size * 0.085));
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  return pen;
}

// A capital "A" in `font`, `height` of the icon tall, its ink centered at
// `center`.
// `text`, bold, in a font `height` pixels tall, its INK centered on
// `center`.  Returns where the ink landed.
QRectF drawInk(QPainter &painter, const QFont &font, double height,
               const QPointF &center, const QString &text) {
  QFont letter(font);
  letter.setBold(true);
  letter.setPixelSize(std::max(1, static_cast<int>(std::lround(height))));

  const QRectF  ink = QFontMetricsF(letter).tightBoundingRect(text);
  const QPointF at(center.x() - ink.width() / 2.0 - ink.left(),
                   center.y() - ink.height() / 2.0 - ink.top());

  painter.setFont(letter);
  painter.drawText(at, text);
  return ink.translated(at);
}

void drawLetter(QPainter &painter, const QFont &font, double height,
                const QPointF &center) {
  drawInk(painter, font, height, center, QStringLiteral("A"));
}

} // namespace

namespace toolicons {

QColor onMenu(const QColor &color, bool dark) {
  if (!dark) return color;

  QColor shown = color.toHsl();
  if (shown.lightness() >= kDarkMenuMinLightness) return color;

  shown.setHsl(shown.hslHue(), shown.hslSaturation(), kDarkMenuMinLightness);
  return shown;
}

QPixmap shapeButton(Shape shape, int size, const QColor &color) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(strokeOf(color, size));
  painter.setBrush(Qt::NoBrush);

  const double m = size * 0.14; // margin
  const double s = size;

  // A half circle opening downward: the arcs' shared curve.
  const double  radius = s / 2.0 - m;
  const QPointF center(s / 2.0, s * 0.70);
  const QRectF  circle(center.x() - radius, center.y() - radius, 2 * radius,
                       2 * radius);

  switch (shape) {
  case Shape::Line:
    painter.drawLine(QPointF(m, s - m), QPointF(s - m, m));
    break;

  case Shape::Box:
    painter.drawRect(QRectF(m, s * 0.26, s - 2 * m, s * 0.48));
    break;

  case Shape::Ellipse:
    painter.drawEllipse(QRectF(m, s * 0.26, s - 2 * m, s * 0.48));
    break;

  case Shape::Triangle:
    painter.drawPolygon(QPolygonF(
        {QPointF(m, s - m), QPointF(s - m, s - m), QPointF(s / 2.0, m)}));
    break;

  case Shape::Zigzag: {
    // Short leads, then two peaks and two troughs -- few enough to read
    // at 16 pixels.
    const double lead = s * 0.06;
    const double top  = s * 0.24;
    const double bot  = s * 0.76;
    const double from = m + lead;
    const double step = (s - 2 * m - 2 * lead) / kZigzagTurns;
    QPainterPath path(QPointF(m, s / 2.0));
    path.lineTo(from, s / 2.0);
    for (int i = 0; i < kZigzagTurns; ++i)
      path.lineTo(from + step * (i + 0.5), (i % 2 == 0) ? top : bot);
    path.lineTo(from + step * kZigzagTurns, s / 2.0);
    path.lineTo(s - m, s / 2.0);
    painter.drawPath(path);
    break;
  }

  case Shape::Coil: {
    // Three loops along the middle, as QSpice's.
    const double loop = (s - 2 * m) / 3.0;
    for (int i = 0; i < 3; ++i)
      painter.drawArc(
          QRectF(m + loop * i, s * 0.5 - loop / 2.0, loop, loop * 1.1), 0,
          180 * 16);
    break;
  }

  case Shape::Arc3P:
    painter.drawArc(circle, 0, 180 * 16);
    break;

  case Shape::Arc4P: {
    // The arc, and its two rays from the center to the ends -- how a
    // 4-point arc is drawn -- in a lighter stroke.
    painter.drawArc(circle, 0, 180 * 16);

    QPen ray = strokeOf(color, size);
    ray.setWidthF(std::max(1.0, ray.widthF() * 0.6));
    painter.setPen(ray);
    painter.drawLine(center, QPointF(center.x() - radius, center.y()));
    painter.drawLine(center, QPointF(center.x() + radius, center.y()));
    break;
  }
  }

  return pixmap;
}

QPixmap arrangeButton(arrange::Op op, int size, const QColor &line, bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  // Drawn on a 24-unit square, scaled to the icon.
  painter.scale(size / 24.0, size / 24.0);

  const QColor box  = dark ? QColor(110, 160, 230) : QColor(74, 127, 193);
  const auto   rect = [&painter, &box](double x, double y, double w, double h) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(box);
    painter.drawRoundedRect(QRectF(x, y, w, h), 1.0, 1.0);
  };
  const auto stroke = [&painter, &line](double x1, double y1, double x2,
                                        double y2, bool dashed) {
    QPen pen(line, 1.5);
    if (dashed) pen.setDashPattern({1.4, 1.0});
    painter.setPen(pen);
    painter.drawLine(QPointF(x1, y1), QPointF(x2, y2));
  };

  using arrange::Op;
  switch (op) {
  case Op::Left:
    stroke(3, 2, 3, 22, false);
    rect(4, 5, 14, 5);
    rect(4, 14, 9, 5);
    break;
  case Op::Center:
    stroke(12, 2, 12, 22, true);
    rect(4, 5, 16, 5);
    rect(7, 14, 10, 5);
    break;
  case Op::Right:
    stroke(21, 2, 21, 22, false);
    rect(6, 5, 14, 5);
    rect(11, 14, 9, 5);
    break;
  case Op::Top:
    stroke(2, 3, 22, 3, false);
    rect(5, 4, 5, 14);
    rect(14, 4, 5, 9);
    break;
  case Op::Middle:
    stroke(2, 12, 22, 12, true);
    rect(5, 4, 5, 16);
    rect(14, 7, 5, 10);
    break;
  case Op::Bottom:
    stroke(2, 21, 22, 21, false);
    rect(5, 6, 5, 14);
    rect(14, 11, 5, 9);
    break;
  case Op::DistributeHorizontally:
    stroke(2, 2, 2, 22, false);
    stroke(22, 2, 22, 22, false);
    rect(3.5, 7, 4, 10);
    rect(10, 5, 4, 14);
    rect(16.5, 8, 4, 8);
    break;
  case Op::DistributeVertically:
    stroke(2, 2, 22, 2, false);
    stroke(2, 22, 22, 22, false);
    rect(7, 3.5, 10, 4);
    rect(5, 10, 14, 4);
    rect(8, 16.5, 8, 4);
    break;
  }
  return pixmap;
}

QPixmap imageButton(int size, const QColor &frame, bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const double m = size * 0.12;
  const double s = size;
  const QRectF box(m, s * 0.18, s - 2 * m, s * 0.64);

  painter.setPen(Qt::NoPen);
  painter.setBrush(dark ? QColor(60, 90, 130) : QColor(200, 225, 250));
  painter.drawRect(box);

  // A mountain from the bottom edge, and a sun above it.
  painter.setBrush(dark ? QColor(90, 180, 90) : QColor(40, 150, 60));
  painter.drawPolygon(QPolygonF({box.bottomLeft(),
                                 QPointF(box.left() + box.width() * 0.40,
                                         box.top() + box.height() * 0.35),
                                 QPointF(box.left() + box.width() * 0.62,
                                         box.top() + box.height() * 0.65),
                                 QPointF(box.left() + box.width() * 0.78,
                                         box.top() + box.height() * 0.50),
                                 box.bottomRight()}));

  const double sun = box.height() * 0.26;
  painter.setBrush(QColor(250, 200, 30));
  painter.drawEllipse(
      QRectF(box.right() - sun * 1.5, box.top() + sun * 0.4, sun, sun));

  painter.setBrush(Qt::NoBrush);
  painter.setPen(QPen(frame, std::max(1.0, s / 16.0)));
  painter.drawRect(box);
  return pixmap;
}

namespace {

// The New icons' blue, lightened on a dark menu.
QColor newBlue(bool dark) {
  return dark ? QColor(120, 160, 255) : QColor(0, 0, 200);
}

} // namespace

QPixmap newSchematicButton(int size, bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const double s    = size;
  const double line = std::max(1.0, s / 16.0);
  const QColor blue = newBlue(dark);

  // Two boxes above, one below, on a grid of sixteenths.
  const double u = s / 16.0;
  const QRectF left(u * 1.0, u * 1.5, u * 5.0, u * 4.5);
  const QRectF right(u * 10.0, u * 1.5, u * 5.0, u * 4.5);
  const QRectF below(u * 5.5, u * 10.0, u * 5.0, u * 4.5);

  // The wires first: the boxes cover their ends.
  QPen wire(blue, line);
  wire.setCapStyle(Qt::FlatCap);
  painter.setPen(wire);
  const double wireY = left.center().y();
  painter.drawLine(QPointF(left.right(), wireY), QPointF(right.left(), wireY));
  painter.drawLine(QPointF(below.center().x(), wireY),
                   QPointF(below.center().x(), below.top()));

  painter.setPen(QPen(blue, line));
  painter.setBrush(QColor(255, 255, 140));
  for (const QRectF &box : {left, right, below}) painter.drawRect(box);
  return pixmap;
}

QPixmap newSymbolButton(int size, bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const double s    = size;
  const double u    = s / 16.0;
  const QColor blue = newBlue(dark);

  QPen pen(blue, std::max(1.0, s / 14.0));
  pen.setJoinStyle(Qt::MiterJoin);
  painter.setPen(pen);
  painter.setBrush(Qt::NoBrush);

  // The gate: a flat back, straight sides, and a half-round front.
  const double left   = u * 4.5;
  const double top    = u * 3.0;
  const double bottom = u * 13.0;
  const double radius = (bottom - top) / 2.0;
  const double flat   = u * 6.5; // where the round front starts

  QPainterPath gate;
  gate.moveTo(flat, top);
  gate.lineTo(left, top);
  gate.lineTo(left, bottom);
  gate.lineTo(flat, bottom);
  gate.arcTo(QRectF(flat - radius, top, radius * 2.0, radius * 2.0), -90.0,
             180.0);
  painter.drawPath(gate);

  // Two inputs and the output.
  const double front = flat + radius;
  painter.drawLine(QPointF(u * 1.0, u * 5.5), QPointF(left, u * 5.5));
  painter.drawLine(QPointF(u * 1.0, u * 10.5), QPointF(left, u * 10.5));
  painter.drawLine(QPointF(front, u * 8.0), QPointF(u * 15.0, u * 8.0));
  return pixmap;
}

QPixmap newAsciiButton(int size, bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const double s    = size;
  const double u    = s / 16.0;
  const double line = std::max(1.0, s / 16.0);
  const QColor ink  = dark ? QColor(30, 30, 30) : QColor(0, 0, 0);

  // The page, its top right corner turned down.
  const double left   = u * 2.5;
  const double right  = u * 13.5;
  const double top    = u * 1.0;
  const double bottom = u * 15.0;
  const double ear    = u * 4.0;

  const QPolygonF page({QPointF(left, top), QPointF(right - ear, top),
                        QPointF(right, top + ear), QPointF(right, bottom),
                        QPointF(left, bottom)});
  painter.setPen(QPen(ink, line, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
  painter.setBrush(Qt::white);
  painter.drawPolygon(page);

  painter.setBrush(Qt::NoBrush);
  painter.drawPolyline(
      QPolygonF({QPointF(right - ear, top), QPointF(right - ear, top + ear),
                 QPointF(right, top + ear)}));

  // Three lines of text, as dashes.
  QPen text(ink, line, Qt::CustomDashLine, Qt::FlatCap);
  text.setDashPattern({2.5, 1.0});
  painter.setPen(text);
  for (const double y : {u * 7.0, u * 9.5, u * 12.0})
    painter.drawLine(QPointF(left + u * 2.0, y), QPointF(right - u * 2.0, y));
  return pixmap;
}

QPixmap deleteButton(int size, bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const double m = size * 0.22;
  painter.setPen(
      strokeOf(dark ? QColor(255, 110, 110) : QColor(210, 30, 40), size));
  painter.drawLine(QPointF(m, m), QPointF(size - m, size - m));
  painter.drawLine(QPointF(m, size - m), QPointF(size - m, m));
  return pixmap;
}

QPixmap rotateButton(int size, const QColor &color, bool clockwise) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  // Drawn counterclockwise; clockwise is its mirror image.
  if (clockwise) {
    painter.translate(size, 0);
    painter.scale(-1, 1);
  }

  const double  s      = size;
  const double  radius = s * 0.32;
  const QPointF center(s / 2.0, s / 2.0 + s * 0.04);
  const QRectF  circle(center.x() - radius, center.y() - radius, 2 * radius,
                       2 * radius);

  // Three quarters of a circle, from the top round to the right...
  painter.setPen(strokeOf(color, size));
  painter.drawArc(circle, 90 * 16, 270 * 16);

  // ...and its head at the top, pointing left: counterclockwise.
  const double  head = s * 0.20;
  const QPointF tip(center.x() - head * 0.55, center.y() - radius);
  painter.setPen(Qt::NoPen);
  painter.setBrush(color);
  painter.drawPolygon(
      QPolygonF({tip, QPointF(tip.x() + head, tip.y() - head * 0.6),
                 QPointF(tip.x() + head, tip.y() + head * 0.6)}));
  return pixmap;
}

QPixmap mirrorButton(int size, const QColor &color) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const double s = size;
  const double m = s * 0.10;
  const double g = s * 0.08; // gap either side of the axis

  // The axis, dashed.
  QPen axis(color, std::max(1.0, s / 20.0));
  axis.setDashPattern({2.0, 2.0});
  painter.setPen(axis);
  painter.drawLine(QPointF(s / 2.0, m), QPointF(s / 2.0, s - m));

  // A solid triangle on the left pointing at the axis, its outline
  // reflected on the right.
  const QPolygonF left({QPointF(m, s * 0.25), QPointF(s / 2.0 - g, s / 2.0),
                        QPointF(m, s * 0.75)});
  const QPolygonF right({QPointF(s - m, s * 0.25),
                         QPointF(s / 2.0 + g, s / 2.0),
                         QPointF(s - m, s * 0.75)});

  painter.setPen(Qt::NoPen);
  painter.setBrush(color);
  painter.drawPolygon(left);

  painter.setPen(QPen(color, std::max(1.0, s / 16.0)));
  painter.setBrush(Qt::NoBrush);
  painter.drawPolygon(right);
  return pixmap;
}

QPixmap fontSizeButton(int size, const QColor &color, const QFont &font) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.setPen(color);

  drawLetter(painter, font, size * 0.95, QPointF(size * 0.38, size * 0.52));
  drawLetter(painter, font, size * 0.55, QPointF(size * 0.80, size * 0.66));
  return pixmap;
}

QPixmap textColorButton(int size, const QColor &color, const QFont &font,
                        bool dark) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.setPen(color);

  drawLetter(painter, font, size * 0.80, QPointF(size / 2.0, size * 0.40));

  const double bar = std::max(2.0, size * 0.16);
  painter.fillRect(
      QRectF(size * 0.14, size - bar - size * 0.06, size * 0.72, bar),
      dark ? QColor(255, 110, 110) : QColor(210, 30, 40));
  return pixmap;
}

QPixmap overbarButton(int size, const QColor &color, const QFont &font) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.setPen(color);

  // The letter low, to leave room for the bar above it.
  const QRectF ink =
      drawInk(painter, font, size * 0.92, QPointF(size / 2.0, size * 0.62),
              QStringLiteral("A"));

  // The bar: As wide as the letter, a gap above it.
  const double bar = std::max(1.5, size * 0.11);
  const double gap = std::max(1.0, size * 0.08);
  painter.fillRect(QRectF(ink.left(), ink.top() - gap - bar, ink.width(), bar),
                   color);
  return pixmap;
}

QPixmap invertCaseButton(int size, const QColor &color, const QFont &font) {
  QPixmap  pixmap = canvas(size);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::TextAntialiasing);
  painter.setPen(color);

  // "A" and "a" standing on one line.
  const QRectF upper =
      drawInk(painter, font, size * 0.86, QPointF(size * 0.32, size * 0.50),
              QStringLiteral("A"));

  QFont small(font);
  small.setBold(true);
  small.setPixelSize(std::max(1, static_cast<int>(std::lround(size * 0.70))));
  const QRectF lowerInk =
      QFontMetricsF(small).tightBoundingRect(QStringLiteral("a"));
  const double centerY = upper.bottom() - lowerInk.height() / 2.0;
  drawInk(painter, font, size * 0.70, QPointF(size * 0.77, centerY),
          QStringLiteral("a"));
  return pixmap;
}

const QIcon &fontSizeIcon() { return fontSizeIcon_; }
const QIcon &textColorIcon() { return textColorIcon_; }
const QIcon &overbarIcon() { return overbarIcon_; }
const QIcon &invertCaseIcon() { return invertCaseIcon_; }

void setMenuIcons(const QIcon &fontSize, const QIcon &textColor,
                  const QIcon &overbar, const QIcon &invertCase) {
  fontSizeIcon_   = fontSize;
  textColorIcon_  = textColor;
  overbarIcon_    = overbar;
  invertCaseIcon_ = invertCase;
}

} // namespace toolicons
