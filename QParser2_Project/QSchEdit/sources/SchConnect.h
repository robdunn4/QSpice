#pragma once

#include <QHash>
#include <QList>
#include <QPair>
#include <QPointF>
#include <QString>

#include <ArgUtils.h> // Point
#include <ItemTree.h>
#include <SchPointKey.h>

class QGraphicsItem;
class QGraphicsScene;
class QUndoCommand;
namespace sch::render {
class SchItemBase;
}
namespace sch::render {
class SchItemLine;
}
namespace sch::render {
class SchItemRect;
}
namespace sch::render {
class SchItemWire;
}

// Electrical connectivity helpers -- the editing side: passes that plan
// from the records and apply through undo commands, junction upkeep,
// and the pin-grid audit. The grids, PointKey and keyFor() are
// sch::core's (SchPointKey.h).
namespace SchConnect {

// The record-level coordinate types, as this namespace has always named
// them (they live in sch::core).
using sch::core::kElectricalGrid;
using sch::core::keyFor;
using sch::core::kFineGrid;
using sch::core::kGraphicGrid;
using sch::core::kJunctionMinEndpoints;
using sch::core::PointKey;

// An item's connection points mapped into scene coordinates.
QList<QPointF> scenePoints(const QGraphicsItem *item);

// Brings the scene's junctions into line with the wires WHERE THE WIRES
// CHANGED: at every point whose count of non-bus wire endpoints
// (sch::core::NetModel::wireEndCounts() -- pins and labels do not count)
// differs from the last call, a junction is created if the count is now
// kJunctionMinEndpoints or more and removed if it is not. Everywhere
// else the junctions are left exactly as they are. Returns the number
// of junctions added plus removed.
//
// So a junction a FILE brings is kept until wires are connected to or
// disconnected from its point -- QSpice wrote it, and QSpice's rules
// for where one goes are not exactly ours. The first call after
// setJunctionBaseline() compares with the state recorded there; with no
// baseline (a new document), with nothing.
//
// Run after any operation that moves, adds or removes a wire (MainWin
// runs it on every undo-stack change). Calling it again with nothing
// changed does nothing.
//
// parentNode is the container the junction records live under (the
// schematic root). Junctions are created and destroyed in BOTH the
// scene and the tree, so a derived junction survives a save. The scene
// must be the SchScene showing that tree; otherwise there is no model
// to count from and nothing is done.
int updtJunctions(QGraphicsScene *scene, const NodePtr &parentNode);

// Records the wire endpoint counts as they are NOW, changing nothing.
// Call when a document is loaded: the file's junctions stand as written,
// and only later wire changes move them.
void setJunctionBaseline(QGraphicsScene *scene, const NodePtr &parentNode);

// Builds a new wire from a to b that inherits `like`'s net name,
// wrapped for the scene and linked to a fresh DETACHED tree node --
// AddRemElemsCmd attaches it when the command runs.
//
// Shared by wire splitting and the insert-vertex gesture, which both
// replace one wire with several and must not re-quote the net name
// while doing it (ItemWire's constructor quotes what it is given, and
// the stored value is already quoted).
QGraphicsItem *makeWireLike(const sch::render::SchItemWire *like,
                            const Point &a, const Point &b);

// Runs every pass an ANNOTATION gesture needs: degenerate-shape removal
// and the collinear collapse. The annotation counterpart of
// normalizeConnectivity(), and kept as one function for the same
// reason -- so a gesture cannot quietly omit one of them.
void normalizeAnnotations(QGraphicsScene *scene, const NodePtr &parentNode,
                          QUndoCommand *parentCmd);

// Removes elements that have collapsed to nothing: a box whose two
// corners coincide, and a wire or line whose two ends do.
//
// A zero-area box is invisible but still selectable and still saved, so
// it becomes a thing the user cannot see, cannot easily click, and
// cannot get rid of. Dragging one corner onto the other is an easy
// accident, which is why this runs on resize as well as on creation.
//
// Returns the number removed.
int removeDegenerateShapes(QGraphicsScene *scene, QUndoCommand *parentCmd);

// Builds a new LINE from a to b, inheriting `like`'s style, wrapped for
// the scene and linked to a fresh detached tree node -- the line
// equivalent of makeWireLike().
QGraphicsItem *makeLineLike(const sch::render::SchItemLine *like,
                            const Point &a, const Point &b);

// Collapses collinear LINES that touch or overlap into single lines.
//
// The line equivalent of mergeOverlappingWires() and
// mergeCollinearWires() together, and deliberately simpler than either:
// a line has no junctions and nothing connects to it, so there is no
// case where two collinear lines meeting at a point should stay
// separate. Touching end to end and overlapping are therefore treated
// the same -- both become one line spanning the union.
//
// Returns the number of unions produced.
int mergeLines(QGraphicsScene *scene, const NodePtr &parentNode,
               QUndoCommand *parentCmd);

// Splits a newly drawn wire where it passes over component PINS, and
// removes the parts that run THROUGH a component.
//
// Rules, in order:
//   - Every pin lying exactly on the segment is a cut. Exactly: the
//     pin's coordinate must be on the line, with no tolerance, which is
//     the same rule connection uses everywhere else. A diagonal segment
//     will therefore almost never cut anything, since its interior
//     points are mostly off the 100-unit grid -- correct, but
//     surprising the first time it is seen.
//   - Cuts are ordered along the segment.
//   - A span between two CONSECUTIVE cuts whose pins belong to the same
//     component is dropped: that span runs through the component's
//     body. Consecutive is what makes this simple -- a third
//     component's pin between them breaks the adjacency, so no span is
//     dropped and there is no containment case to reason about.
//
// Handles any number of components along one segment: a wire drawn down
// through two stacked resistors leaves three pieces, one above, one
// between, one below.
//
// Returns the segments that should exist, from and to inclusive. A
// single-element result means nothing was cut.
QList<QPair<Point, Point>>
splitSegmentAtPins(QGraphicsScene *scene, const Point &from, const Point &to);

// Splits wires where any electrical CONNECTION POINT -- a wire
// endpoint, a net label's anchor, a component pin -- has landed
// somewhere along another wire's span, creating the coincident
// endpoints that connection and junction derivation both rely on.
//
// Only a point strictly BETWEEN a wire's two ends splits it: a point
// landing exactly on an endpoint is already coincident and needs no
// split.
//
// Every change is recorded as a child of parentCmd, so the split
// undoes with whatever gesture caused it rather than as a separate
// step. Returns the number of wires split.
int splitWiresAtConnections(QGraphicsScene *scene, const NodePtr &parentNode,
                            QUndoCommand *parentCmd);

// The inverse of splitting: where exactly two wire endpoints meet, with
// nothing else connected there and the two segments collinear, replaces
// the pair with a single wire spanning their far ends.
//
// All three conditions matter. A third endpoint makes the meeting a
// junction; a pin or net label there is a real connection point even
// though only two wires meet; and two wires meeting at an angle are a
// corner, not a redundant split.
//
// Without this the model only ever fragments: drag a wire away from a
// junction and back, and the schematic keeps the extra records forever.
// Merging restores the canonical form.
//
// Chains merge fully -- three collinear segments in a row collapse to
// one, not two -- because merging is resolved in memory before any
// command is emitted.
//
// Junctions are deliberately ignored when deciding whether something
// else is connected: they are derived from the wires, so treating one
// as a blocker would let a stale junction prevent the very merge that
// makes it stale.
//
// Returns the number of merged runs produced.
// Runs every connectivity pass, in the order they depend on each other.
//
// ONE function because every gesture needs all of them and the order
// matters, and because a gesture that quietly omits one is a bug that
// looks like a rendering fault: the pin-crossing rule once lived only
// in the wire tool, so drawing a wire across a resistor cut it while
// moving a wire across the same resistor did not.
//
// Order:
//   1. splitWiresAtConnections -- cut wires at pins and endpoints that
//      landed on them, and drop spans running through a component.
//   2. mergeOverlappingWires   -- collapse wires lying on each other.
//   3. mergeCollinearWires     -- join wires meeting end to end.
//   4. updtNetAnchors          -- re-point net labels and grounds.
//
// Splitting first, because the merges should see the final set of
// endpoints. Overlap before end-to-end, because a union can create the
// end-to-end case but not the reverse.
//
// All commands are children of parentCmd, so the whole lot undoes with
// the gesture that caused it.
//
// RECORDS FIRST (step 5 of the connectivity rework): parentCmd's
// existing children are redone first, so scene AND document tree show
// the gesture's edits, and every pass then plans from the records and
// applies each command as it makes it. Every command's redo() is
// idempotent, so the push that follows changes nothing further.
// `touchedNets` is passed through to updtNetAnchors() -- see there.
void normalizeConnectivity(
    QGraphicsScene *scene, const NodePtr &parentNode, QUndoCommand *parentCmd,
    const QList<QGraphicsItem *> &touchedNets = QList<QGraphicsItem *>());

// Replaces OVERLAPPING collinear wires with a single wire spanning
// their union.
//
// Distinct from mergeCollinearWires(), which joins wires meeting
// end-to-end at a shared point. This one handles wires that lie ON each
// other: exact duplicates, one contained in another, or two whose spans
// partly coincide. Dragging produces these routinely -- move a wire
// onto another and the schematic ends up with two records where the
// user sees one line.
//
// Same slope and more than a single point in common is the test.
// Touching end-to-end is NOT overlap; that is the other pass's job, and
// it correctly declines when a third wire or a pin meets at the joint.
//
// Chains resolve fully: three mutually overlapping wires become one,
// because the union is computed in memory before any command is
// emitted.
//
// Returns the number of unions produced.
int mergeOverlappingWires(QGraphicsScene *scene, const NodePtr &parentNode,
                          QUndoCommand *parentCmd);

int mergeCollinearWires(QGraphicsScene *scene, const NodePtr &parentNode,
                        QUndoCommand *parentCmd);

// Chooses every net item's anchor from what connects to it.
//
// GROUND symbols (GND/EARTH/CHASSIS) face away from the incoming wire,
// restricted to the four cardinal directions since the graphic has no
// 45-degree variants.
//
// NET LABELS sit straight above, below, left or right of the anchor,
// using a corner only beside a straight diagonal line through it -- see
// labelAnchorFor() in the .cpp for the rule and the measurements behind
// it.
//
// Orientation is stored in the net's rotateAlign, so this WRITES TO THE
// MODEL and its changes are recorded as children of parentCmd -- a
// reorientation is part of the gesture that moved the wire, not a
// separate undo step.
//
// Rules:
//   - Direction is the reverse of the average direction the connected
//     wires leave the anchor, snapped to the nearest of the four axes.
//   - A tie (a wire at exactly 45 degrees, or an average that lands on
//     a diagonal) resolves to VERTICAL -- up or down.
//   - Nothing connected resets it to the unconnected default: a label
//     CENTRE-BOTTOM, a ground CENTRE-TOP (hanging down).
//
// Returns the number of symbols reoriented.
// Works out which wires form each net and names them.
//
// Wires are grouped by CONNECTIVITY, which is transitive: A meets B and
// B meets C puts all three on one net even though A never touches C.
// Union-find does that in one pass; walking each wire's direct
// neighbors does not, and is the easy way to get this wrong.
//
// Endpoints alone are enough because splitWiresAtConnections() has
// already cut every wire where anything meets it -- a T-junction is
// three wires by the time this runs, not one wire touched mid-span.
//
// A net takes its name from a NET LABEL sitting on one of its
// coordinates; where several do, the FIRST in record order wins, which
// is what QSpice does. A net with no label is named N01, N02 and so on,
// skipping any name a label already uses -- case-insensitively, since
// QSpice treats net names that way.
//
// Returns the number of wires renamed.
int nameNets(QGraphicsScene *scene, const NodePtr &parentNode,
             QUndoCommand *parentCmd);

// `touched` is the labels this gesture actually moved -- and ONLY those
// are re-anchored.
//
// Measured against QSpice: dragging one label re-anchors that label and
// leaves every other alone, even one whose wire the drag reshaped.
// Reconsidering the whole document on every gesture meant labels
// shifting under the user for no reason they could see, and quietly
// rewriting a QSpice file the moment anything was dragged.
//
// Empty means none: a pass with nothing to re-anchor does nothing,
// which is the right default for the many gestures that touch no label.
//
// Unconnected, a label sits CENTRE-BOTTOM and a ground CENTRE-TOP (it
// hangs down from its anchor). normalizeConnectivity() also passes
// every ground still in that unconnected orientation, so a wire drawn
// or dragged to a ground turns it to face the wire.
int updtNetAnchors(QGraphicsScene *scene, QUndoCommand *parentCmd,
                   const QList<QGraphicsItem *> &touched);

// Debug audit: verifies every pin in the scene sits exactly on a
// kElectricalGrid boundary, reporting each violation via qWarning (and
// therefore into the program's log -- SchApp's AppLog).
//
// Pins are the ones that matter because they cannot be edited
// individually -- they come from the symbol and are only ever moved by
// moving their component. If a pin lands off-grid, either the component
// was placed off-grid or the symbol has a pin offset that is not a
// multiple of 100. Rotation cannot cause it: every code, 45-degree ones
// included, maps the 100-unit lattice onto itself (see
// sch::core::rotdecode::rotMatrix()). Either way the component silently stops
// connecting, with nothing visibly wrong.
//
// context is included in the message so a failure identifies the
// operation that caused it. Returns true when every pin is on-grid.
bool auditPinGrid(QGraphicsScene *scene, const QString &context);

} // namespace SchConnect
