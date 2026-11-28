#pragma once

#include <QRectF>

class QPainter;

// A symbol document's ORIGIN AXES, as QSpice's symbol editor shows them:
// a line through (0,0) each way, a tick across each line at every
// electrical grid step (100 units) and a small circle at the origin --
// the point a component is placed by.
//
// Drawn on screen (SchView's background) and in every kind of output
// (SchView's underlay -- see SchRenderSource::renderUnderlay()), always
// (Robert, 2026-11-17). In the grid's color.
namespace symorigin {

// Draws the axes over `sceneRect`, in scene units, on `painter` as it is
// set up now. Ticks closer than a few device pixels are left out, coarser
// steps first: zoomed far out, only the lines and the circle remain.
void draw(QPainter *painter, const QRectF &sceneRect);

// The origin circle's extent -- what a printout of the whole symbol must
// take in, so the origin always shows.
QRectF extent();

} // namespace symorigin
