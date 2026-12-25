#pragma once

#include <QList>
#include <QPointF>
#include <QString>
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

// What is at `scenePos`, for the status bar after the coordinates, as
// QSpice shows it (Robert, 2026-12-15):
//
//   Wire  Net 'N02'                  Bus  'D[0:7]'
//   Junction  Net 'N02'              Bus Tap  Net 'D[3]'
//   Net Label  Net 'out'             Port  Net 'out'
//   Ground  Net 'GND'
//   Component 'R1' Resistor  [Pin 'A'  Net 'N02']
//   Text ".tran 5m"  Size 1          Comment "..."  Size 1
//   (each line break in a text a space)
//   Box, Picture, Ellipse, Line, Arc, Triangle, Coil, Zigzag
//   Pin 3 'en' (I:???)               (the symbol editor)
//
// The best of `hits` (SchViewInteract::elementsAt()) -- what a click
// would pick -- except that a component's pin within `tolerance` of
// `scenePos` adds itself to its component.  Empty for nothing there.
// A component's designator (R1), as its symbol's first text holds it;
// empty for none.
QString designator(const QGraphicsItem *comp);

QString describeAt(const QList<QGraphicsItem *> &hits, const QPointF &scenePos,
                   double tolerance);

} // namespace SchProbe
