#include "Arrange.h"

#include <QObject>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

namespace arrange {

namespace {

// `value` to the nearest multiple of `grid`.
double rounded(double value, double grid) {
  return grid > 0.0 ? std::round(value / grid) * grid : value;
}

// A box along one axis: Its low and high edges.  Horizontal is x; vertical
// is y, low being the bottom on screen.
struct Span {
  double low  = 0.0;
  double high = 0.0;
  double size() const { return high - low; }
  double center() const { return (low + high) / 2.0; }
};

Span spanOf(const QRectF &box, bool horizontal) {
  return horizontal ? Span{box.left(), box.right()}
                    : Span{box.top(), box.bottom()};
}

// Distribute: `spans` along the axis they move on; `keys` the order to
// take them in, along the other axis.  The first and last in that order
// stay, and the others step evenly from the first to the last: Equal gaps
// between neighbors, or equal steps between centers where the gaps would
// be negative (they do not fit side by side between the two).
QList<double> distributed(QList<Span> spans, const QList<double> &keys) {
  const int        count = static_cast<int>(spans.size());
  std::vector<int> order(count);
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(),
                   [&keys](int a, int b) { return keys.at(a) < keys.at(b); });

  // Stepping toward lower values is the same as stepping toward higher
  // ones on the axis turned around: Mirrored here and back at the end.
  const bool mirrored =
      spans.at(order.back()).center() < spans.at(order.front()).center();
  if (mirrored)
    for (Span &span : spans) span = Span{-span.high, -span.low};

  const Span &first = spans.at(order.front());
  const Span &last  = spans.at(order.back());
  double      inner = 0.0;
  for (int i = 1; i < count - 1; ++i) inner += spans.at(order[i]).size();
  const double gap = (last.low - first.high - inner) / (count - 1);

  // Each placed from the IDEAL position of the one before, so rounding
  // does not accumulate.
  QList<double> moves(count, 0.0);
  if (gap >= 0.0) {
    double edge = first.high;
    for (int i = 1; i < count - 1; ++i) {
      const Span &span = spans.at(order[i]);
      moves[order[i]]  = edge + gap - span.low;
      edge += gap + span.size();
    }
  } else {
    const double step = (last.center() - first.center()) / (count - 1);
    for (int i = 1; i < count - 1; ++i)
      moves[order[i]] = first.center() + i * step - spans.at(order[i]).center();
  }

  if (mirrored)
    for (double &move : moves) move = -move;
  return moves;
}

} // namespace

int minimumCount(Op op) {
  return (op == Op::DistributeHorizontally || op == Op::DistributeVertically)
             ? 3
             : 2;
}

QString undoText(Op op) {
  switch (op) {
  case Op::Left:
    return QObject::tr("Align Left");
  case Op::Center:
    return QObject::tr("Align Center");
  case Op::Right:
    return QObject::tr("Align Right");
  case Op::Top:
    return QObject::tr("Align Top");
  case Op::Middle:
    return QObject::tr("Align Middle");
  case Op::Bottom:
    return QObject::tr("Align Bottom");
  case Op::DistributeHorizontally:
    return QObject::tr("Distribute Horizontally");
  case Op::DistributeVertically:
    return QObject::tr("Distribute Vertically");
  }
  return QString();
}

QList<QPointF> deltas(Op op, const QList<QRectF> &boxes, double grid) {
  if (boxes.size() < minimumCount(op)) return {};

  QRectF all;
  for (const QRectF &box : boxes) all = all.united(box);

  const bool horizontal = op == Op::Left || op == Op::Center ||
                          op == Op::Right || op == Op::DistributeHorizontally;

  QList<Span> spans;
  for (const QRectF &box : boxes) spans.append(spanOf(box, horizontal));
  const Span whole = spanOf(all, horizontal);

  // The move along the axis, before rounding.
  QList<double> moves;
  switch (op) {
  case Op::Left:
  case Op::Bottom:
    for (const Span &span : spans) moves.append(whole.low - span.low);
    break;
  case Op::Right:
  case Op::Top:
    for (const Span &span : spans) moves.append(whole.high - span.high);
    break;
  case Op::Center:
  case Op::Middle:
    for (const Span &span : spans) moves.append(whole.center() - span.center());
    break;
  case Op::DistributeHorizontally:
  case Op::DistributeVertically: {
    // Horizontally: Taken from top to bottom, which is from high y to low.
    // Vertically: From left to right.
    QList<double> keys;
    for (const QRectF &box : boxes)
      keys.append(horizontal ? -box.center().y() : box.center().x());
    moves = distributed(spans, keys);
    break;
  }
  }

  QList<QPointF> result;
  for (const double move : moves) {
    const double step = rounded(move, grid);
    result.append(horizontal ? QPointF(step, 0.0) : QPointF(0.0, step));
  }
  return result;
}

} // namespace arrange
