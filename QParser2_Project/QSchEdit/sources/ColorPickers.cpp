#include "ColorPickers.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QToolTip>

#include <algorithm>
#include <array>
#include <cmath>

namespace {

// --- The honeycomb ----------------------------------------------------------

// Rows of 7, 8 ... 13 ... 8, 7: a hexagon of hexagons, six cells a side.
constexpr int    kRows   = 13;
constexpr int    kWidest = 13;
constexpr int    kCells  = 127;
constexpr double kHexR   = 9.0; // a cell's circumradius, in pixels
constexpr double kPi     = 3.14159265358979323846;

// MFC's standard honeycomb, row by row from the top, as RGB.
constexpr std::array<unsigned, kCells> kHoneycomb = {
    // 7
    0x000080,
    0x140080,
    0x2B0080,
    0x440080,
    0x5A0080,
    0x6F0080,
    0x800080,
    // 8
    0x001080,
    0x0000C0,
    0x2700C0,
    0x5500C0,
    0x8000C0,
    0xAA00C0,
    0xC000C0,
    0x800063,
    // 9
    0x002580,
    0x0020C0,
    0x1200FF,
    0x4E00FF,
    0x9200FF,
    0xD200FF,
    0xFF00FF,
    0xC00096,
    0x80004E,
    // 10
    0x003B80,
    0x004BC0,
    0x0042FF,
    0x5A57FF,
    0x9257FF,
    0xD257FF,
    0xFF57FF,
    0xFF00C0,
    0xC0006F,
    0x800039,
    // 11
    0x005280,
    0x0080C0,
    0x0080FF,
    0x5780FF,
    0xA1A0FF,
    0xD4A0FF,
    0xFFA0FF,
    0xFF57C0,
    0xFF0080,
    0xC00048,
    0x800025,
    // 12
    0x006780,
    0x009DC0,
    0x00C0FF,
    0x57C0FF,
    0xA0C0FF,
    0xE9E9FF,
    0xFFE9FF,
    0xFFA0C0,
    0xFF5780,
    0xFF0042,
    0xC00020,
    0x800010,
    // 13
    0x008080,
    0x00C0C0,
    0x01FFFF,
    0x57FFFF,
    0xA0FFFF,
    0xE9FFFF,
    0xFFFFFF,
    0xFFE9E9,
    0xFFA0A0,
    0xFF5757,
    0xFF0000,
    0xC00000,
    0x800000,
    // 12
    0x008067,
    0x00C09D,
    0x01FFC0,
    0x57FFC0,
    0xA0FFC0,
    0xE9FFE9,
    0xFFFFE9,
    0xFFC0A0,
    0xFF8057,
    0xFF4200,
    0xC02000,
    0x801000,
    // 11
    0x008052,
    0x00C080,
    0x01FF80,
    0x57FF80,
    0xA1FFA0,
    0xD4FFA0,
    0xFFFFA0,
    0xFFC057,
    0xFF8000,
    0xC04800,
    0x802500,
    // 10
    0x00803B,
    0x00C04B,
    0x01FF42,
    0x5AFF57,
    0x92FF57,
    0xD2FF57,
    0xFFFF57,
    0xFFC000,
    0xC06F00,
    0x803900,
    // 9
    0x008025,
    0x00C020,
    0x13FF00,
    0x4EFF00,
    0x92FF00,
    0xD2FF00,
    0xFFFF00,
    0xC09600,
    0x804E00,
    // 8
    0x008010,
    0x00C000,
    0x27C000,
    0x55C000,
    0x80C000,
    0xAAC000,
    0xC0C000,
    0x806300,
    // 7
    0x008000,
    0x148000,
    0x2B8000,
    0x448000,
    0x5A8000,
    0x6F8000,
    0x808000,
};

int rowLength(int row) { return kWidest - std::abs(row - kRows / 2); }

QColor cellColor(int cell) {
  return QColor::fromRgb(
      static_cast<QRgb>(kHoneycomb[static_cast<size_t>(cell)]));
}

// Pointed-top: the corners at 90 + 60k degrees.
QPolygonF hexAt(const QPointF &center, double radius) {
  QPolygonF hex;
  for (int k = 0; k < 6; ++k) {
    const double angle = (90.0 + 60.0 * k) * kPi / 180.0;
    hex << QPointF(center.x() + radius * std::cos(angle),
                   center.y() - radius * std::sin(angle));
  }
  return hex;
}

// Same color, ignoring alpha.
bool sameRgb(const QColor &a, const QColor &b) {
  return a.isValid() && b.isValid() && a.rgb() == b.rgb();
}

// --- The swatches -----------------------------------------------------------

constexpr int kSwatch = 18; // a cell, in pixels
constexpr int kGap    = 3;

} // namespace

// ---------------------------------------------------------------------------
// ColorHoneycomb
// ---------------------------------------------------------------------------

ColorHoneycomb::ColorHoneycomb(QWidget *parent) : QWidget(parent) {
  setMouseTracking(true); // the tooltip names the cell under the pointer
}

QSize ColorHoneycomb::sizeHint() const {
  const double width  = kWidest * std::sqrt(3.0) * kHexR;
  const double height = (kRows - 1) * 1.5 * kHexR + 2.0 * kHexR;
  return QSize(static_cast<int>(std::ceil(width)) + 4,
               static_cast<int>(std::ceil(height)) + 4);
}

QPointF ColorHoneycomb::centerOf(int cell) const {
  const double cellW = std::sqrt(3.0) * kHexR;

  // Centered in the widget, whatever size the layout gives it.
  const QSize  hint = sizeHint();
  const double left = (width() - hint.width()) / 2.0 + 2.0;
  const double top  = (height() - hint.height()) / 2.0 + 2.0;

  int row = 0;
  int at  = cell;
  while (row < kRows && at >= rowLength(row)) {
    at -= rowLength(row);
    ++row;
  }

  const int    n = rowLength(row);
  const double x =
      left + (kWidest - n) * cellW / 2.0 + cellW * at + cellW / 2.0;
  const double y = top + kHexR + row * 1.5 * kHexR;
  return QPointF(x, y);
}

int ColorHoneycomb::cellAt(const QPointF &pos) const {
  for (int cell = 0; cell < kCells; ++cell)
    if (hexAt(centerOf(cell), kHexR).containsPoint(pos, Qt::OddEvenFill))
      return cell;
  return -1;
}

void ColorHoneycomb::setCurrent(const QColor &color) {
  int match = -1;
  for (int cell = 0; cell < kCells && match < 0; ++cell)
    if (sameRgb(cellColor(cell), color)) match = cell;

  if (match == current) return;
  current = match;
  update();
}

void ColorHoneycomb::paintEvent(QPaintEvent *) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);

  // Each cell a little smaller than its slot: the white seams between
  // them, as MFC draws them.
  for (int cell = 0; cell < kCells; ++cell) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(cellColor(cell));
    painter.drawPolygon(hexAt(centerOf(cell), kHexR - 0.8));
  }

  if (current < 0) return;

  // The current cell: white inside black, readable on any color.
  const QPolygonF ring = hexAt(centerOf(current), kHexR - 0.5);
  painter.setBrush(Qt::NoBrush);
  painter.setPen(QPen(Qt::black, 3.0));
  painter.drawPolygon(ring);
  painter.setPen(QPen(Qt::white, 1.2));
  painter.drawPolygon(ring);
}

void ColorHoneycomb::mousePressEvent(QMouseEvent *event) {
  if (event->button() != Qt::LeftButton) return;

  const int cell = cellAt(event->position());
  if (cell < 0) return;

  current = cell;
  update();
  emit picked(cellColor(cell));
}

void ColorHoneycomb::mouseMoveEvent(QMouseEvent *event) {
  const int cell = cellAt(event->position());
  if (cell < 0) {
    QToolTip::hideText();
    return;
  }

  QToolTip::showText(event->globalPosition().toPoint(),
                     cellColor(cell).name().toUpper(), this);
}

// ---------------------------------------------------------------------------
// ColorSwatches
// ---------------------------------------------------------------------------

ColorSwatches::ColorSwatches(const QList<QColor> &colors, int columns,
                             QWidget *parent)
    : QWidget(parent), swatches(colors), cols(std::max(1, columns)) {
  setMouseTracking(true);
}

void ColorSwatches::setColors(const QList<QColor> &colors) {
  swatches = colors;
  current  = -1;
  updateGeometry();
  update();
}

void ColorSwatches::setCurrent(const QColor &color) {
  int match = -1;
  for (int cell = 0; cell < swatches.size() && match < 0; ++cell)
    if (sameRgb(swatches[cell], color)) match = cell;

  if (match == current) return;
  current = match;
  update();
}

QSize ColorSwatches::sizeHint() const {
  const int count = std::max(1, static_cast<int>(swatches.size()));
  const int rows  = (count + cols - 1) / cols;
  return QSize(cols * (kSwatch + kGap) + kGap, rows * (kSwatch + kGap) + kGap);
}

QRect ColorSwatches::rectOf(int cell) const {
  const int row = cell / cols;
  const int col = cell % cols;
  return QRect(kGap + col * (kSwatch + kGap), kGap + row * (kSwatch + kGap),
               kSwatch, kSwatch);
}

int ColorSwatches::cellAt(const QPoint &pos) const {
  for (int cell = 0; cell < swatches.size(); ++cell)
    if (rectOf(cell).contains(pos)) return cell;
  return -1;
}

void ColorSwatches::paintEvent(QPaintEvent *) {
  QPainter painter(this);

  for (int cell = 0; cell < swatches.size(); ++cell) {
    const QRect box = rectOf(cell);

    // An empty slot: an outline only.
    if (!swatches[cell].isValid()) {
      painter.setPen(QPen(palette().color(QPalette::Mid), 1, Qt::DotLine));
      painter.setBrush(Qt::NoBrush);
      painter.drawRect(box.adjusted(0, 0, -1, -1));
      continue;
    }

    painter.setPen(QPen(palette().color(QPalette::Mid), 1));
    painter.setBrush(swatches[cell]);
    painter.drawRect(box.adjusted(0, 0, -1, -1));
  }

  if (current < 0) return;

  const QRect ring = rectOf(current).adjusted(-2, -2, 1, 1);
  painter.setBrush(Qt::NoBrush);
  painter.setPen(QPen(palette().color(QPalette::Highlight), 2));
  painter.drawRect(ring);
}

void ColorSwatches::mousePressEvent(QMouseEvent *event) {
  if (event->button() != Qt::LeftButton) return;

  const int cell = cellAt(event->position().toPoint());
  if (cell < 0 || !swatches[cell].isValid()) return;

  current = cell;
  update();
  emit picked(swatches[cell]);
}

void ColorSwatches::mouseMoveEvent(QMouseEvent *event) {
  const int cell = cellAt(event->position().toPoint());
  if (cell < 0 || !swatches[cell].isValid()) {
    QToolTip::hideText();
    return;
  }

  QToolTip::showText(event->globalPosition().toPoint(),
                     swatches[cell].name().toUpper(), this);
}
