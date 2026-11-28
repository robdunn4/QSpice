#pragma once

#include <QList>
#include <QPointF>
#include <QStringList>

class QGraphicsItem;

// Cross-probing: what a SIMULATION calls the thing under the cursor,
// for the operating-point tooltip and for plotting in the waveform
// viewer -- as QSpice does it:
//
//   a wire or net label    V(<net>)
//   a component's body     I(<designator>)
//   a component's pin      I<pin>(<designator>) -- "Ic(Q1)" -- where the
//                          data has it (multi-pin parts), else the
//                          pin's wire: V(<net>)
//
// Ground, a bus and an unnamed net give nothing; so does a junction on
// its own (the wire under it answers) and anything else on the sheet.
//
// No moc.
namespace SchProbe {

// The expressions for what is at `scenePos`, best first. `hits` are the
// elements a click there would pick (SchViewInteract::elementsAt());
// `tolerance` is how near a pin's connection point counts as on it, in
// scene units.
QStringList candidatesAt(const QList<QGraphicsItem *> &hits,
                         const QPointF &scenePos, double tolerance);

} // namespace SchProbe
