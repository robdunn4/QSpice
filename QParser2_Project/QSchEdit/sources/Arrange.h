#pragma once

#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>

// Edit > Align and Distribute (Robert, 2026-12-24): Align and Distribute the
// selected components.  Only components take part, hierarchical blocks
// included; any other item selected with them is neither counted nor moved.  (A
// ground is a net name in QSpice's files, not a component.)
//
// Each component is judged by its symbol's drawing and pins
// (SchItemComp::getRect()), not its attribute texts, which go with it.
// Align brings the chosen edge or center of each to the same edge or
// center of the selection's bounding box.
//
// Distribute works across the other axis (Robert, 2026-12-24): Distribute
// Horizontally takes the components from top to bottom, leaves the top
// and bottom ones where they are, and moves the others only in x so they
// step evenly from the top one over to the bottom one.  Distribute
// Vertically likewise takes them from left to right and moves them in y.
// The steps are equal gaps between neighbors in that order, or equal
// steps between centers where gaps will not fit (anchors in a column,
// say, which then keeps the others in it).
//
// Every move is rounded to the 100-unit pin grid, so pins stay on it
// (and so connected): An alignment can be up to 50 units off.  The wires
// on a moved component's pins follow them
// (SchViewInteract::arrangeSelection()).
//
// This file is the arithmetic only, in scene coordinates, where y grows
// UPWARD (the view flips it): A box's top on screen is its rect's
// bottom().
namespace arrange {

enum class Op {
  Left,
  Center, // horizontally: On a vertical line
  Right,
  Top,
  Middle, // vertically: On a horizontal line
  Bottom,
  DistributeHorizontally,
  DistributeVertically,
};

// How many components `op` needs: Two to align, three to distribute.
int minimumCount(Op op);

// The undo step's name: "Align Left", "Distribute Horizontally".
QString undoText(Op op);

// The move for each box in `boxes`, in order, each a multiple of `grid`
// in x and y.  Nothing for fewer boxes than minimumCount().
QList<QPointF> deltas(Op op, const QList<QRectF> &boxes, double grid);

} // namespace arrange
