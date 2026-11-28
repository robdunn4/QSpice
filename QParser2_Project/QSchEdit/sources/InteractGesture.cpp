#include "InteractGesture.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QObject>
#include <QPen>
#include <QSet>
#include <QUndoCommand>
#include <QUndoStack>
#include <QtGlobal>

#include <cmath>

#include <SchAlign.h>
#include <SchHierBlock.h>
#include <SchItemBase.h>
#include <SchItemComp.h>
#include <SchItemJunction.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchItemTap.h>
#include <SchItemText.h>
#include <SchItemWire.h>
#include <SchPointKey.h>

#include "AddRemElemsCmd.h"
#include "DllBlock.h"
#include "EditControlPointCmd.h"
#include "InteractFocus.h"
#include "MoveItemsCmd.h"
#include "PinCmds.h"
#include "SchConnect.h"
#include "SchEditHandle.h"
#include "SchEditText.h"
#include "SchItemMove.h"
#include "SchViewInteract.h"

using sch::render::SchItemBase;
using sch::render::SchItemComp;
using sch::render::SchItemJunction;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemRect;
using sch::render::SchItemTap;
using sch::render::SchItemText;
using sch::render::SchItemWire;

namespace {
constexpr qreal kRubberBandZValue = 1000.0;

// LABELS -- attributes and pin labels -- connect to nothing, so they are
// not held to the graphics grid: 10 units, or freehand (whole units) with
// Shift held during the drag. The DELTA is snapped, so a label keeps its
// offset from wherever QSpice put it.
qreal labelSnapStep(Qt::KeyboardModifiers mods) {
  return mods.testFlag(Qt::ShiftModifier) ? 1.0 : 10.0;
}
} // namespace

// ---------------------------------------------------------------------------
// RubberBandGesture
// ---------------------------------------------------------------------------

RubberBandGesture::~RubberBandGesture() {
  // Never left behind: a band nothing points at could not be selected,
  // deleted or redrawn away.
  if (band == nullptr) return;
  if (band->scene() != nullptr) band->scene()->removeItem(band);
  delete band;
}

void RubberBandGesture::begin() {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr) return;

  const QPointF anchor = interact.selAnchorScenePos;

  // Inside a block: that block's parts only.
  scope = interact.blockInteriorAt(anchor);

  band = new QGraphicsRectItem(QRectF(anchor, anchor));
  band->setZValue(kRubberBandZValue);
  band->setFlag(QGraphicsItem::ItemIsSelectable, false);
  scene->addItem(band);
}

void RubberBandGesture::update(QMouseEvent *event) {
  if (band == nullptr) return;

  const QPointF curr   = interact.view->mapToScene(event->pos());
  const QPointF anchor = interact.selAnchorScenePos;

  // LTSpice-style direction convention: dragging DOWNWARD ON SCREEN
  // means inclusive; dragging upward means exclusive. A perfectly
  // horizontal drag defaults to inclusive.
  //
  // Note the comparison direction: SchView applies a view-level Y-flip,
  // so scene Y increases UPWARD on screen and a downward drag produces
  // a SMALLER scene y. Written the natural way round (>=) this was
  // exactly inverted -- dragging down selected exclusively, which
  // requires the band to enclose an element completely, so an
  // "inclusive" drag across a symbol appeared to select nothing.
  inclusive = (curr.y() <= anchor.y());

  QPen pen(QColor(0, 120, 215), 2, inclusive ? Qt::SolidLine : Qt::DashLine);
  pen.setCosmetic(true); // a constant 2px on screen, at any zoom
  const QBrush brush(QColor(0, 120, 215, 40));

  band->setPen(pen);
  band->setBrush(brush);
  band->setRect(QRectF(anchor, curr).normalized());

  interact.view->viewport()->setCursor(SchViewInteract::rubberBandCursorFor(
      interact.currSelOperation(event->modifiers())));
}

bool RubberBandGesture::commit(QMouseEvent *event) {
  end(/*apply=*/true, event->modifiers());
  interact.view->viewport()->unsetCursor();

  // The band changed the selection while it was still in flight, and
  // updtSelHandles() ignores everything during a gesture -- so a band
  // selecting one wire, or a connected net, showed no handles or anchor
  // until something else refreshed them.
  return true;
}

void RubberBandGesture::cancel() {
  // Dropped without applying, so the selection is left exactly as it was
  // before the drag began -- the band was only ever a preview.
  end(/*apply=*/false, Qt::NoModifier);
}

QList<QGraphicsItem *> RubberBandGesture::items() const {
  if (band == nullptr) return {};
  return {band};
}

void RubberBandGesture::end(bool apply, Qt::KeyboardModifiers mods) {
  if (band == nullptr) return;

  const QRectF sceneRect = band->rect();

  if (band->scene() != nullptr) band->scene()->removeItem(band);
  delete band;
  band = nullptr;

  if (!apply) return;

  if (scope != nullptr)
    interact.applyPartsSel(scope, sceneRect, inclusive,
                           interact.currSelOperation(mods));
  else interact.applySel(sceneRect, inclusive, interact.currSelOperation(mods));
}

// ---------------------------------------------------------------------------
// MoveGesture
// ---------------------------------------------------------------------------

void MoveGesture::begin() {
  QGraphicsScene *scene = interact.view->scene();

  lastScenePos = interact.selAnchorScenePos;

  if (scene != nullptr) {
    for (QGraphicsItem *item : scene->selectedItems()) {
      moveItems.append(item);
      oldPos.append(schItemPosition(item));
    }
  }

  // Dragged items draw on top of the rest -- see liftForMove().
  for (QGraphicsItem *item : moveItems) liftForMove(item);

  // A net's DESCRIPTION comes down for the drag -- see
  // SchItemNet::setDescHidden().
  for (QGraphicsItem *item : moveItems)
    if (SchItemNet *net = dynamic_cast<SchItemNet *>(item))
      net->setDescHidden(true);

  buildPlan();

  // Selection handles come down for the duration of the drag.
  //
  // Pressing an ALREADY-selected wire went through the live-edit branch
  // of the press, which removed them; pressing an UNSELECTED one selects
  // it as the drag starts, and that selectionChanged creates them --
  // after which nothing moved them, so they sat at the wire's old
  // position for the whole drag. Same gesture, two different outcomes
  // depending on what was selected beforehand.
  if (const std::shared_ptr<HandlesFocus> handles = interact.handlesFocus())
    if (handles->fromSelection()) interact.releaseFocus();
}

void MoveGesture::buildPlan() {
  QGraphicsScene *scene = interact.view->scene();

  bool anyElectrical = false;
  for (QGraphicsItem *item : moveItems) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem != nullptr && schItem->isElectrical()) anyElectrical = true;
  }

  // Every coordinate the selection connects at: a component's pins, a
  // selected wire's own endpoints, a net label's anchor. Exact integer
  // keys -- coincidence in QSpice is exact, never within a tolerance.
  QSet<sch::core::PointKey> selPoints;
  for (QGraphicsItem *item : moveItems)
    for (const QPointF &p : SchConnect::scenePoints(item))
      selPoints.insert(sch::core::keyFor(p));

  // A NET stretches its wires like anything else, alone or not -- as
  // QSpice does. Dragging a connected label carries the wire ends at its
  // anchor with it; on release the connectivity passes re-anchor the
  // label (it goes through as TOUCHED), so it may visibly hop to the
  // anchor that suits its new wiring.
  //
  // This used to be an exception: a net dragged on its own left its
  // wires behind, on the theory that labels are tidied constantly. It
  // made the label detach from its own net, which QSpice never does.
  // Moving just the anchor POINT is still available: a press on the
  // anchor picks the point, not the label.
  if (scene != nullptr && !selPoints.isEmpty()) {
    for (QGraphicsItem *item : scene->items()) {
      SchItemWire *wire = dynamic_cast<SchItemWire *>(item);
      if (wire == nullptr || wire->isSelected()) continue;

      // A wire with ONE endpoint on the selection stretches; with BOTH,
      // both endpoints follow and it translates, which needs no special
      // case -- the same per-endpoint rule produces it.
      const QList<QPointF> ends = SchConnect::scenePoints(wire);
      const QList<Point>   ctrl = wire->controlPoints();
      for (int i = 0; i < ends.size() && i < ctrl.size(); ++i) {
        if (!selPoints.contains(sch::core::keyFor(ends[i]))) continue;
        StretchEndpoint sp;
        sp.wire   = wire;
        sp.index  = i;
        sp.origin = ctrl[i];
        stretchPoints.append(sp);
      }
    }
  }

  // Junction dots on any coordinate the selection connects at travel
  // with it. They are recomputed at the end of the gesture anyway, so
  // this is purely so the dot doesn't lag behind its own wires while
  // the mouse is down.
  if (scene != nullptr && !selPoints.isEmpty()) {
    for (QGraphicsItem *item : scene->items()) {
      SchItemJunction *junction = dynamic_cast<SchItemJunction *>(item);
      if (junction == nullptr) continue;

      const QList<QPointF> pts = SchConnect::scenePoints(junction);
      if (pts.isEmpty()) continue;
      if (!selPoints.contains(sch::core::keyFor(pts.first()))) continue;

      DragJunction dj;
      dj.junction = junction;
      dj.origin   = junction->getPosition();
      dragJunctions.append(dj);
    }
  }

  // Electrical geometry must land on the 100-unit grid or QSpice will
  // not see the items as connected, so that grid wins whenever anything
  // electrical is in play -- including when the selection itself is
  // purely graphical but is dragging a wire endpoint along with it. A
  // wholly graphical move takes the graphics grid, which Shift makes
  // finer -- see snappedDelta().
  electrical = anyElectrical || !stretchPoints.isEmpty();

  snapStep = electrical ? sch::core::kElectricalGrid : sch::core::kGraphicGrid;
}

QPointF MoveGesture::snappedDelta(Qt::KeyboardModifiers mods) const {
  // Shift gives the 10-unit grid for a wholly GRAPHICAL move, as it does
  // for placing graphics (snapGraphicPoint()). Read per mouse-move, so
  // pressing or releasing it mid-drag takes effect on the next movement.
  // Never for anything electrical: that stays on 100.
  const qreal step = electrical ? snapStep : interact.graphicSnapStep(mods);

  if (step <= 0.0) return totalDelta;
  return QPointF(qRound(totalDelta.x() / step) * step,
                 qRound(totalDelta.y() / step) * step);
}

void MoveGesture::update(QMouseEvent *event) {
  const QPointF curr = interact.view->mapToScene(event->pos());
  totalDelta += (curr - lastScenePos);
  lastScenePos = curr;

  const QPointF delta = snappedDelta(event->modifiers());

  for (int i = 0; i < moveItems.size(); ++i)
    setSchItemPosition(moveItems[i], oldPos[i] + delta);

  // Wires attached to the selection stretch to follow it. The delta is
  // already snapped, so an endpoint that started on the electrical grid
  // stays on it -- and stays coincident with whatever pin or endpoint it
  // is connected to, since that moved by the same amount.
  const Point deltaPt(static_cast<int>(std::lround(delta.x())),
                      static_cast<int>(std::lround(delta.y())));
  for (const StretchEndpoint &sp : stretchPoints)
    sp.wire->setControlPoint(
        sp.index, Point(sp.origin.x + deltaPt.x, sp.origin.y + deltaPt.y));

  for (const DragJunction &dj : dragJunctions)
    dj.junction->moveTo(
        Point(dj.origin.x + deltaPt.x, dj.origin.y + deltaPt.y));

  interact.followNetAnchorMarks();
}

bool MoveGesture::commit(QMouseEvent *) {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;

  QList<QPointF> newPos;
  bool           anyItemMoved = false;

  for (int i = 0; i < moveItems.size(); ++i) {
    const QPointF itemNewPos = schItemPosition(moveItems[i]);
    newPos.append(itemNewPos);
    if (itemNewPos != oldPos[i]) anyItemMoved = true;
  }

  if (anyItemMoved && undoStack != nullptr) {
    // One gesture, one undo step -- even though it can change three
    // different kinds of thing. QUndoCommand cascades to its children,
    // so a parent with the move, the stretched endpoints and any
    // deletions beneath it undoes and redoes as a unit. Splitting these
    // into separate pushes would let an undo leave wires detached from
    // the items they were connected to.
    QUndoCommand *gesture = new QUndoCommand(
        stretchPoints.isEmpty() ? QObject::tr("Move Items")
                                : QObject::tr("Move and Stretch"));

    new MoveItemsCmd(moveItems, oldPos, newPos, gesture);

    QList<QGraphicsItem *> zeroLength;
    for (const StretchEndpoint &sp : stretchPoints) {
      const QList<Point> ctrl = sp.wire->controlPoints();
      if (sp.index >= ctrl.size()) continue;

      new EditControlPointCmd(sp.wire, sp.index, sp.origin, ctrl[sp.index],
                              gesture);

      // A wire stretched until its two endpoints coincide has zero
      // length, which QSpice does not allow -- delete it rather than
      // write out a degenerate record. Collected first and removed once,
      // since both endpoints of the same wire can appear in
      // stretchPoints.
      if (ctrl.size() >= 2 && ctrl[0].x == ctrl[1].x &&
          ctrl[0].y == ctrl[1].y && !zeroLength.contains(sp.wire))
        zeroLength.append(sp.wire);
    }

    if (!zeroLength.isEmpty() && scene != nullptr)
      new AddRemElemsCmd(scene, zeroLength, AddRemElemsCmd::Mode::Remove,
                         nullptr, gesture);

    // Any wire endpoint that has landed partway along another wire
    // splits it, producing the coincident endpoints that a junction is
    // derived from. Computed from the FINAL positions, after the move
    // and stretch children are in place, and added to the same gesture
    // so it all undoes together.
    //
    // Junctions themselves are not created here: updtJunctions() runs
    // off the undo stack's indexChanged, so pushing this derives them --
    // and undoing re-derives them just as correctly, which hand-placing
    // them here would not. The moved items go through as TOUCHED, so
    // only labels this drag actually carried are re-anchored.
    SchConnect::normalizeConnectivity(scene, interact.treeRootNode(), gesture,
                                      moveItems);

    undoStack->push(gesture);
  }

  // Descriptions come back, now that the anchor has settled.
  for (QGraphicsItem *item : moveItems)
    if (SchItemNet *net = dynamic_cast<SchItemNet *>(item))
      net->setDescHidden(false);

  for (QGraphicsItem *item : moveItems) lowerAfterMove(item);

  // Handles need putting back on the wire at its new position -- the
  // selection didn't change, so nothing else will.
  return true;
}

void MoveGesture::cancel() {
  // Every moved item back where it started. No command has been pushed
  // yet -- commands are only created on release -- so there is nothing
  // to undo, only to restore.
  for (int i = 0; i < moveItems.size() && i < oldPos.size(); ++i)
    setSchItemPosition(moveItems[i], oldPos[i]);

  // Stretched wire endpoints too -- they were dragged along without
  // being selected, so nothing else would put them back.
  for (const StretchEndpoint &sp : stretchPoints)
    sp.wire->setControlPoint(sp.index, sp.origin);

  // Junction dots too. Canceling pushes nothing, so the undo-stack signal
  // that normally re-derives them never fires -- they have to be put back
  // by hand or they stay where the canceled drag left them.
  for (const DragJunction &dj : dragJunctions) dj.junction->moveTo(dj.origin);

  // Descriptions too. A CANCELED drag pushes nothing, so the release path
  // that normally restores them never runs -- and they would stay hidden
  // until the next drag happened to end properly.
  for (QGraphicsItem *item : moveItems)
    if (SchItemNet *net = dynamic_cast<SchItemNet *>(item))
      net->setDescHidden(false);

  for (QGraphicsItem *item : moveItems) lowerAfterMove(item);
}

// ---------------------------------------------------------------------------
// HandleGesture
// ---------------------------------------------------------------------------

bool HandleGesture::valid() const {
  return handles != nullptr && interact.handlesFocus() == handles &&
         index >= 0 && index < handles->count();
}

void HandleGesture::update(QMouseEvent *event) {
  if (!valid()) return;

  SchItemBase  *item = handles->element();
  const QPointF curr = interact.view->mapToScene(event->pos());

  // Dragging a single control point positions it absolutely, so here the
  // POSITION is snapped rather than a delta -- the opposite of a move,
  // and correct for the same reason: there is no relative geometry to
  // preserve, just one point to land on the grid.
  //
  // The SAME snap the placing tools use, chosen by what is being dragged:
  // the electrical grid for wires and pins -- an endpoint off it cannot
  // connect to anything -- and the graphics grid for annotation.
  //
  // This used to compute its own spacing from prefs->gridSpacing() for
  // non-electrical items, which is the DISPLAY grid and is typically 100
  // -- so a line could be drawn on 10-unit coordinates and then only
  // edited on 100-unit ones. Asking snapGraphicPoint() means the two
  // cannot disagree.
  const Point p = item->isElectrical()
                      ? interact.snapWirePoint(curr)
                      : interact.snapGraphicPoint(curr, event->modifiers());
  item->setControlPoint(index, p);
  handles->moveHandle(index, p);
  handles->refreshGuide();
}

bool HandleGesture::commit(QMouseEvent *) {
  if (!valid()) return false;

  SchItemBase    *item      = handles->element();
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;

  const Point        oldP    = handles->origin(index);
  const QList<Point> currPts = item->controlPoints();
  if (index >= currPts.size()) return false;

  const Point newP = currPts[index];
  if ((oldP.x == newP.x && oldP.y == newP.y) || undoStack == nullptr)
    return false;

  // Composite, for the same reason a move is: dropping an endpoint can
  // split the wire it landed on, and the split has to undo with the drag
  // that caused it rather than as a separate step.
  //
  // This was missed at first -- splitting was wired into the move's
  // release only, so dragging a wire BODY onto another wire split it
  // while dragging its ENDPOINT (the more natural way to do it, and now
  // the one the selection handles invite) did nothing.
  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Edit Control Point"));

  new EditControlPointCmd(item, index, oldP, newP, gesture);

  // An endpoint dragged onto its own wire's other end leaves a
  // zero-length wire, which QSpice does not allow -- same rule as a
  // stretched wire collapsing during a move.
  if (item->isElectrical() && currPts.size() >= 2 &&
      currPts[0].x == currPts[1].x && currPts[0].y == currPts[1].y &&
      scene != nullptr) {
    new AddRemElemsCmd(scene, {item}, AddRemElemsCmd::Mode::Remove, nullptr,
                       gesture);
  } else {
    SchConnect::normalizeConnectivity(scene, interact.treeRootNode(), gesture);
  }

  // Recorded BEFORE the push: pushing can split or delete the element,
  // and the handles with it.
  handles->setOrigin(index, newP);
  undoStack->push(gesture);

  // The wire this endpoint belonged to may have just been split or
  // deleted, in which case the handles point at an element that no
  // longer exists.
  return true;
}

void HandleGesture::cancel() {
  if (!valid()) return;

  // The point back to its pre-drag value.
  const Point orig = handles->origin(index);
  handles->element()->setControlPoint(index, orig);
  handles->moveHandle(index, orig);
  handles->refreshGuide();
}

// ---------------------------------------------------------------------------
// TextSelectGesture
// ---------------------------------------------------------------------------

void TextSelectGesture::update(QMouseEvent *event) {
  if (interact.editor() != nullptr)
    interact.editor()->updtMouseSelect(interact.view->mapToScene(event->pos()));
  interact.notifyEditStateChanged();
}

bool TextSelectGesture::commit(QMouseEvent *) {
  if (interact.editor() != nullptr) interact.editor()->endMouseSelect();
  return false;
}

void TextSelectGesture::cancel() {
  // Only a selection was being dragged out; nothing to restore. The edit
  // itself stays open -- canceling a drag is not abandoning the edit,
  // which a second Escape does.
  if (interact.editor() != nullptr) interact.editor()->endMouseSelect();
}

// ---------------------------------------------------------------------------
// VertexGesture
// ---------------------------------------------------------------------------

void VertexGesture::update(QMouseEvent *event) {
  // The inserting press waits for a real drag: a hand's jitter on a
  // Ctrl+click would otherwise snap the vertex back onto the line, and
  // the release would then unwind the vertex the click was meant to
  // leave held.
  if (inserting && !dragged) {
    const int distance =
        (event->pos() - interact.pressViewportPos).manhattanLength();
    if (distance < QApplication::startDragDistance()) return;
  }
  dragged = true;

  interact.updtInsertVertex(interact.view->mapToScene(event->pos()),
                            event->modifiers());
}

bool VertexGesture::commit(QMouseEvent *) {
  // A Ctrl+click that never became a drag: the vertex stays held.
  if (inserting && !dragged) return false;

  // The drag is over, and its result decides everything: collinear (or
  // degenerate) unwinds with no undo entry, anything else commits as one
  // step.
  interact.releaseVertex();
  return false;
}

void VertexGesture::cancel() {
  // Abandoned entirely -- unwound rather than resolved, so even a
  // shape-changing drag leaves nothing behind.
  interact.unwindVertex();
}

// ---------------------------------------------------------------------------
// PointGesture
// ---------------------------------------------------------------------------

void PointGesture::update(QMouseEvent *event) {
  interact.updtPointDrag(interact.view->mapToScene(event->pos()),
                         event->modifiers());
}

bool PointGesture::commit(QMouseEvent *) {
  // BEFORE finishPointDrag(), which may clear the pick -- after it, there
  // would be no members left to put back.
  interact.setPickedDescHidden(false);
  interact.finishPointDrag();
  return false;
}

void PointGesture::cancel() {
  interact.setPickedDescHidden(false);
  interact.cancelPointDrag();
  interact.clearPickedPoint();
}

// ---------------------------------------------------------------------------
// LabelGesture
// ---------------------------------------------------------------------------

LabelGesture::LabelGesture(SchViewInteract &owner, const QPointF &grabScenePos)
    : InteractGesture(owner) {
  sch::render::SchItemText *text = interact.activeLabel();
  if (text == nullptr) return;

  QGraphicsItem *parent = text->parentItem();
  grabParent =
      (parent != nullptr) ? parent->mapFromScene(grabScenePos) : grabScenePos;
  origin = text->getPosition();
}

void LabelGesture::update(QMouseEvent *event) {
  sch::render::SchItemText *text = interact.activeLabel();
  if (text == nullptr) return;

  QGraphicsItem *parent = text->parentItem();
  if (parent == nullptr) return;

  // Measured in the PARENT's coordinates: a label's pt1 lives in the
  // symbol's frame, which may be rotated or mirrored, so a scene-space
  // delta would move it the wrong way on a rotated component.
  const QPointF now =
      parent->mapFromScene(interact.view->mapToScene(event->pos()));
  const QPointF delta = now - grabParent;

  // A few pixels of slack before a press counts as a drag, so hand jitter
  // on a click does not move the label -- and does not stop the click
  // opening the editor.
  if (!dragged) {
    if (std::hypot(delta.x(), delta.y()) < interact.pickRadiusScene() / 2.0)
      return;
    dragged = true;
  }

  // 10 units, or freehand with Shift (labelSnapStep()). The DELTA is
  // snapped, in the symbol's frame, so a label keeps its offset from
  // wherever QSpice put it rather than being pulled onto a grid of its
  // own.
  const qreal  step = labelSnapStep(event->modifiers());
  const double dx   = qRound(delta.x() / step) * step;
  const double dy   = qRound(delta.y() / step) * step;

  text->moveTo(Point(origin.x + static_cast<int>(std::lround(dx)),
                     origin.y + static_cast<int>(std::lround(dy))));

  interact.updtAttrTextDecor();
}

bool LabelGesture::commit(QMouseEvent *) {
  sch::render::SchItemText *text = interact.activeLabel();
  if (text == nullptr) return false;

  // A click, not a drag: edit it.
  if (!dragged) {
    interact.beginAttrTextEdit();
    return false;
  }

  const Point now = text->getPosition();
  if (now.x == origin.x && now.y == origin.y) return false;
  if (interact.undoStack == nullptr) return false;

  interact.undoStack->push(new MoveItemsCmd(
      {text}, {QPointF(origin.x, origin.y)}, {QPointF(now.x, now.y)}));
  return false;
}

void LabelGesture::cancel() {
  sch::render::SchItemText *text = interact.activeLabel();
  if (text == nullptr) return;

  text->moveTo(origin);
  interact.updtAttrTextDecor();
}

// ---------------------------------------------------------------------------
// Hierarchical blocks: shared pieces
// ---------------------------------------------------------------------------

namespace {
// The grid a block's pins and box edges sit on, in the block's own frame.
constexpr double kPinGrid = 100.0;

// The smallest a box may be resized to, across either way.
constexpr double kMinBoxSize = kPinGrid;

double snapToPinGrid(double v) { return qRound(v / kPinGrid) * kPinGrid; }

int roundToInt(double v) { return static_cast<int>(std::lround(v)); }

// Whatever is wired to the scene point `at`: everything electrical
// meeting it, as a picked connection point collects it (PointFocus) --
// but never a component, and never a pin or a tap, which do not move on
// their own.
QList<AttachedEnd> attachedAt(QGraphicsScene *scene, const QPointF &at) {
  QList<AttachedEnd> out;
  if (scene == nullptr) return out;

  const sch::core::PointKey key = sch::core::keyFor(at);
  const QRectF              probe(at.x() - 1.0, at.y() - 1.0, 2.0, 2.0);

  for (QGraphicsItem *item : scene->items(probe)) {
    if (item->parentItem() != nullptr) continue; // top-level elements only

    SchItemBase *schItem = dynamic_cast<SchItemBase *>(item);
    if (schItem == nullptr || !schItem->isElectrical()) continue;

    if (dynamic_cast<SchItemComp *>(item) != nullptr) continue;
    if (dynamic_cast<SchItemPin *>(item) != nullptr) continue;
    if (dynamic_cast<SchItemTap *>(item) != nullptr) continue;

    const QList<QPointF> pts  = SchConnect::scenePoints(item);
    const QList<Point>   ctrl = schItem->controlPoints();

    for (int i = 0; i < pts.size(); ++i) {
      if (!(sch::core::keyFor(pts[i]) == key)) continue;

      AttachedEnd end;
      end.item = schItem;

      if (i < ctrl.size()) {
        // A wire: this end only.
        end.index  = i;
        end.origin = ctrl[i];
      } else {
        // A net label or junction: the element is the point.
        end.index  = -1;
        end.origin = schItem->getPosition();
      }

      out.append(end);
    }
  }

  return out;
}

// The ends to the scene point `at`, or back where they were.
void moveEnds(const QList<AttachedEnd> &ends, const Point &at) {
  for (const AttachedEnd &end : ends)
    if (end.index >= 0) end.item->setControlPoint(end.index, at);
    else end.item->moveTo(at);
}

void restoreEnds(const QList<AttachedEnd> &ends) {
  for (const AttachedEnd &end : ends)
    if (end.index >= 0) end.item->setControlPoint(end.index, end.origin);
    else end.item->moveTo(end.origin);
}

// The ends' moves, as children of `gesture`.
void recordEnds(const QList<AttachedEnd> &ends, const Point &at,
                QUndoCommand *gesture, QList<QGraphicsItem *> &touched) {
  for (const AttachedEnd &end : ends) {
    if (end.index >= 0)
      new EditControlPointCmd(end.item, end.index, end.origin, at, gesture);
    else
      new MoveItemsCmd({end.item}, {QPointF(end.origin.x, end.origin.y)},
                       {QPointF(at.x, at.y)}, gesture);

    touched.append(end.item);
  }
}

Point sceneOf(const QGraphicsItem *comp, const Point &local) {
  const QPointF at = comp->mapToScene(QPointF(local.x, local.y));
  return Point(roundToInt(at.x()), roundToInt(at.y()));
}

// Before anything about a block's children changes: its own bounds are
// computed from them. See BlockGeometryCmd.
void noteBlockGeometry(QGraphicsItem *comp) {
  if (SchItemBase *owner = dynamic_cast<SchItemBase *>(comp))
    owner->displayChanged();
}
} // namespace

// ---------------------------------------------------------------------------
// blockpin
// ---------------------------------------------------------------------------

bool blockpin::isPortBlock(const NodePtr &compNode) {
  return sch::core::hier::isBlock(compNode) || DllBlock::isDllBlock(compNode);
}

QRectF blockpin::blockBox(const QGraphicsItem *block) {
  QRectF best;
  if (block == nullptr) return best;

  double bestArea = 0.0;
  for (QGraphicsItem *child : block->childItems()) {
    const SchItemRect *rect = dynamic_cast<const SchItemRect *>(child);
    if (rect == nullptr) continue;

    const QRectF box = child->mapRectToParent(rect->elementRect()).normalized();
    const double area = box.width() * box.height();
    if (area <= bestArea) continue;

    bestArea = area;
    best     = box;
  }

  return best;
}

Point blockpin::newPinOffset(const QRectF &box, const Point &p) {
  // The indent on the SIDE edges, as the parent schematic generator gives
  // its pins. A label on the top or bottom edge sits at its pin.
  constexpr int kIndent = 10;
  const Point   westward(kIndent, 0);

  if (box.isNull() || p.x <= box.left()) return westward;
  if (p.x >= box.right()) return Point(-kIndent, 0);
  if (p.y >= box.bottom() || p.y <= box.top()) return Point(0, 0);

  return westward;
}

int blockpin::newPinAlign(const QRectF &box, const Point &p) {
  const int westMid = sch::core::kAlignHWest | sch::core::kAlignVCenter;
  if (box.isNull()) return westMid;

  if (p.x <= box.left()) return westMid;
  if (p.x >= box.right())
    return sch::core::kAlignHEast | sch::core::kAlignVCenter;

  // The block's frame is Y-UP: the larger Y is the edge drawn at the top,
  // and a label there hangs DOWN into the box -- anchored at its north.
  if (p.y >= box.bottom())
    return sch::core::kAlignHCenter | sch::core::kAlignVNorth;
  if (p.y <= box.top())
    return sch::core::kAlignHCenter | sch::core::kAlignVSouth;

  return westMid;
}

// ---------------------------------------------------------------------------
// BlockResizeGesture
// ---------------------------------------------------------------------------

QGraphicsItem *BlockResizeGesture::blockOfBox(const SchItemBase *item) {
  if (dynamic_cast<const SchItemRect *>(item) == nullptr) return nullptr;

  QGraphicsItem     *parent = item->parentItem();
  const SchItemComp *comp   = dynamic_cast<const SchItemComp *>(parent);
  if (comp == nullptr || !blockpin::isPortBlock(comp->node())) return nullptr;

  // THE box: the largest rectangle, as blockpin::blockBox() picks.
  const QRectF box = blockpin::blockBox(parent);
  const QRectF own = item->elementRect().normalized();
  if (own.width() * own.height() < box.width() * box.height()) return nullptr;

  return parent;
}

QList<Point> BlockResizeGesture::handleCorners(const SchItemBase   *rect,
                                               const QGraphicsView *view) {
  if (rect == nullptr || view == nullptr) return {};

  const QRectF         box     = rect->elementRect().normalized();
  const QList<QPointF> corners = {box.topLeft(), box.topRight(),
                                  box.bottomLeft(), box.bottomRight()};

  // On SCREEN: the view may flip Y, and the block may be turned or
  // mirrored, so the record's own top-left means nothing here.
  int    first = 0;
  int    last  = 0;
  double low   = 0.0;
  double high  = 0.0;
  for (int i = 0; i < corners.size(); ++i) {
    const QPoint at  = view->mapFromScene(rect->mapToScene(corners[i]));
    const double sum = at.x() + at.y();
    if (i == 0 || sum < low) {
      low   = sum;
      first = i;
    }
    if (i == 0 || sum > high) {
      high = sum;
      last = i;
    }
  }

  return {Point(static_cast<int>(std::lround(corners[first].x())),
                static_cast<int>(std::lround(corners[first].y()))),
          Point(static_cast<int>(std::lround(corners[last].x())),
                static_cast<int>(std::lround(corners[last].y())))};
}

BlockResizeGesture::BlockResizeGesture(SchViewInteract              &owner,
                                       std::shared_ptr<HandlesFocus> on,
                                       int corner, const QPointF &grabScenePos)
    : InteractGesture(owner), handles(std::move(on)) {
  if (handles == nullptr) return;

  rect = handles->element();
  comp = blockOfBox(rect);
  if (comp == nullptr) {
    rect = nullptr;
    return;
  }

  grabLocal  = comp->mapFromScene(grabScenePos);
  box        = rect->elementRect().normalized();
  rectOrigin = rect->controlPoints();

  // The edges that meet at the corner pressed -- a handle's corner, which
  // need not be one the record stores (see handleCorners()).
  const Point at = handles->origin(corner);
  edges          = ((at.x == box.left()) ? MinX : MaxX) |
          ((at.y == box.top()) ? MinY : MaxY);

  QGraphicsScene *scene = interact.view->scene();

  // What rides on a moving edge: pins, with whatever is wired to them,
  // and attribute text. Exact coordinates -- a pin is on an edge or it
  // is not.
  for (QGraphicsItem *child : comp->childItems()) {
    SchItemBase *item = dynamic_cast<SchItemBase *>(child);
    if (item == nullptr || item == rect) continue;

    SchItemPin *asPin  = dynamic_cast<SchItemPin *>(child);
    const bool  isText = (dynamic_cast<SchItemText *>(child) != nullptr);
    if (asPin == nullptr && !isText) continue;
    if (asPin != nullptr && asPin->isInternal()) continue;

    const Point p       = item->getPosition();
    const bool  alongX  = (p.y >= box.top() && p.y <= box.bottom());
    const bool  alongY  = (p.x >= box.left() && p.x <= box.right());
    int         onEdges = 0;
    if (alongX && p.x == box.left()) onEdges |= MinX;
    if (alongX && p.x == box.right()) onEdges |= MaxX;
    if (alongY && p.y == box.top()) onEdges |= MinY;
    if (alongY && p.y == box.bottom()) onEdges |= MaxY;

    onEdges &= edges;
    if (onEdges == 0) continue;

    Rider rider;
    rider.item   = item;
    rider.origin = p;
    rider.edges  = onEdges;
    if (asPin != nullptr)
      rider.ends = attachedAt(scene, comp->mapToScene(QPointF(p.x, p.y)));

    riders.append(rider);
  }
}

void BlockResizeGesture::apply(const QRectF &next) {
  noteBlockGeometry(comp);

  // The rectangle's corners, each to whichever side it was on.
  for (int i = 0; i < rectOrigin.size(); ++i) {
    const Point o = rectOrigin[i];
    const int x = roundToInt((o.x == box.left()) ? next.left() : next.right());
    const int y = roundToInt((o.y == box.top()) ? next.top() : next.bottom());
    rect->setControlPoint(i, Point(x, y));
  }

  for (const Rider &rider : riders) {
    Point p = rider.origin;
    if (rider.edges & MinX) p.x = roundToInt(next.left());
    if (rider.edges & MaxX) p.x = roundToInt(next.right());
    if (rider.edges & MinY) p.y = roundToInt(next.top());
    if (rider.edges & MaxY) p.y = roundToInt(next.bottom());

    if (dynamic_cast<SchItemPin *>(rider.item) != nullptr)
      rider.item->setControlPoint(0, p);
    else rider.item->moveTo(p);

    moveEnds(rider.ends, sceneOf(comp, p));
  }
}

void BlockResizeGesture::update(QMouseEvent *event) {
  if (comp == nullptr || rect == nullptr) return;

  const QPointF delta =
      comp->mapFromScene(interact.view->mapToScene(event->pos())) - grabLocal;

  double left   = box.left();
  double right  = box.right();
  double top    = box.top();
  double bottom = box.bottom();

  // Each moving edge snapped, and never closer than the minimum to the
  // edge opposite it.
  if (edges & MinX)
    left = qMin(snapToPinGrid(box.left() + delta.x()), right - kMinBoxSize);
  if (edges & MaxX)
    right = qMax(snapToPinGrid(box.right() + delta.x()), left + kMinBoxSize);
  if (edges & MinY)
    top = qMin(snapToPinGrid(box.top() + delta.y()), bottom - kMinBoxSize);
  if (edges & MaxY)
    bottom = qMax(snapToPinGrid(box.bottom() + delta.y()), top + kMinBoxSize);

  const QRectF next(QPointF(left, top), QPointF(right, bottom));
  changed = (next != box);
  apply(next);
  refreshHandles();
}

void BlockResizeGesture::refreshHandles() {
  if (handles == nullptr || interact.handlesFocus() != handles) return;

  const QList<Point> corners = handleCorners(rect, interact.view);
  for (int i = 0; i < corners.size(); ++i) handles->moveHandle(i, corners[i]);
}

bool BlockResizeGesture::commit(QMouseEvent *) {
  if (comp == nullptr || rect == nullptr || !changed) return false;

  QUndoStack *undoStack = interact.undoStack;
  if (undoStack == nullptr) {
    cancel();
    return false;
  }

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Resize Block"));
  new BlockGeometryCmd(dynamic_cast<SchItemBase *>(comp), gesture);

  const QList<Point> corners = rect->controlPoints();
  for (int i = 0; i < corners.size() && i < rectOrigin.size(); ++i)
    new EditControlPointCmd(rect, i, rectOrigin[i], corners[i], gesture);

  QList<QGraphicsItem *> touched;
  for (const Rider &rider : riders) {
    const Point now = rider.item->getPosition();

    if (dynamic_cast<SchItemPin *>(rider.item) != nullptr)
      new EditControlPointCmd(rider.item, 0, rider.origin, now, gesture);
    else
      new MoveItemsCmd({rider.item}, {QPointF(rider.origin.x, rider.origin.y)},
                       {QPointF(now.x, now.y)}, gesture);

    recordEnds(rider.ends, sceneOf(comp, now), gesture, touched);
  }

  new BlockGeometryCmd(dynamic_cast<SchItemBase *>(comp), gesture);

  SchConnect::normalizeConnectivity(interact.view->scene(),
                                    interact.treeRootNode(), gesture, touched);
  undoStack->push(gesture);

  // The handles stay on the box, at its new corners, for the next drag.
  if (handles != nullptr && interact.handlesFocus() == handles)
    handles->rebuild();
  return false;
}

void BlockResizeGesture::cancel() {
  if (comp == nullptr || rect == nullptr) return;

  noteBlockGeometry(comp);

  for (int i = 0; i < rectOrigin.size(); ++i)
    rect->setControlPoint(i, rectOrigin[i]);

  for (const Rider &rider : riders) {
    if (dynamic_cast<SchItemPin *>(rider.item) != nullptr)
      rider.item->setControlPoint(0, rider.origin);
    else rider.item->moveTo(rider.origin);

    restoreEnds(rider.ends);
  }

  refreshHandles();
}

// ---------------------------------------------------------------------------
// PartsGesture
// ---------------------------------------------------------------------------

PartsGesture::PartsGesture(SchViewInteract &owner, const QPointF &grabScenePos,
                           const SelPart &part)
    : InteractGesture(owner), pressed(part) {
  const std::shared_ptr<PartsFocus> focus = interact.partsFocus();
  if (focus == nullptr) return;

  comp = focus->owner();
  if (comp == nullptr) return;

  grabLocal = comp->mapFromScene(grabScenePos);

  QGraphicsScene *scene = interact.view->scene();

  for (const SelPart &sel : focus->parts()) {
    Moving entry;
    entry.part = sel;

    SchItemPin *pin = dynamic_cast<SchItemPin *>(sel.item);
    if (sel.kind == SelPart::Kind::Pin && pin != nullptr) {
      entry.origin = pin->getPosition();
      entry.ends   = attachedAt(
          scene, comp->mapToScene(QPointF(entry.origin.x, entry.origin.y)));
      hasPins = true;
    } else if (sel.kind == SelPart::Kind::PinLabel && pin != nullptr) {
      entry.origin = pin->labelOffset();
    } else {
      entry.origin = sel.item->getPosition();
    }

    moving.append(entry);
  }

  // The pins that stay put: a moved pin may not land on one.
  for (QGraphicsItem *child : comp->childItems()) {
    SchItemPin *pin = dynamic_cast<SchItemPin *>(child);
    if (pin == nullptr || pin->isInternal()) continue;
    if (focus->parts().contains(SelPart{SelPart::Kind::Pin, pin})) continue;
    others.append(pin->getPosition());
  }
}

void PartsGesture::applyDelta(const Point &d) {
  noteBlockGeometry(comp);

  for (const Moving &entry : moving) {
    const Point at(entry.origin.x + d.x, entry.origin.y + d.y);
    SchItemPin *pin = dynamic_cast<SchItemPin *>(entry.part.item);

    if (entry.part.kind == SelPart::Kind::Pin && pin != nullptr) {
      pin->setControlPoint(0, at);
      moveEnds(entry.ends, sceneOf(comp, at));
    } else if (entry.part.kind == SelPart::Kind::PinLabel && pin != nullptr) {
      pin->setLabelOffset(at);
    } else {
      entry.part.item->moveTo(at);
    }
  }

  delta = d;
  interact.updtPartsDecor();
}

void PartsGesture::update(QMouseEvent *event) {
  if (comp == nullptr || moving.isEmpty()) return;

  // In the COMPONENT's frame, which may be rotated or mirrored.
  const QPointF raw =
      comp->mapFromScene(interact.view->mapToScene(event->pos())) - grabLocal;

  if (!dragged) {
    if (std::hypot(raw.x(), raw.y()) < interact.pickRadiusScene() / 2.0) return;
    dragged = true;
  }

  // With pins: their grid, for everything -- labels keep their offsets.
  // Labels only: 10 units, or freehand with Shift (labelSnapStep()).
  const double step = hasPins ? kPinGrid : labelSnapStep(event->modifiers());
  double dx = qRound(raw.x() / step) * step;
  double dy = qRound(raw.y() / step) * step;

  // Pins are NOT held to the box: they may be dragged outside it.

  const Point d(roundToInt(dx), roundToInt(dy));
  if (d.x == delta.x && d.y == delta.y) return;

  // Never a pin onto one that stays: the group waits where it last was.
  for (const Moving &entry : moving) {
    if (entry.part.kind != SelPart::Kind::Pin) continue;
    const Point at(entry.origin.x + d.x, entry.origin.y + d.y);
    for (const Point &taken : others)
      if (taken.x == at.x && taken.y == at.y) return;
  }

  applyDelta(d);
}

bool PartsGesture::commit(QMouseEvent *) {
  if (comp == nullptr) return false;

  // A click: just the part pressed. A lone attribute goes back to being
  // the active label, with its click-again-to-edit.
  if (!dragged) {
    if (pressed.kind == SelPart::Kind::Attr)
      interact.selectAttrText(dynamic_cast<SchItemText *>(pressed.item));
    else interact.selectParts({pressed});
    return false;
  }

  if (delta.x == 0 && delta.y == 0) return false;

  QUndoStack *undoStack = interact.undoStack;
  if (undoStack == nullptr) {
    cancel();
    return false;
  }

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Move"));
  new BlockGeometryCmd(dynamic_cast<SchItemBase *>(comp), gesture);

  QList<QGraphicsItem *> touched;
  for (const Moving &entry : moving) {
    const Point at(entry.origin.x + delta.x, entry.origin.y + delta.y);
    SchItemPin *pin = dynamic_cast<SchItemPin *>(entry.part.item);

    if (entry.part.kind == SelPart::Kind::Pin && pin != nullptr) {
      new EditControlPointCmd(pin, 0, entry.origin, at, gesture);
      recordEnds(entry.ends, sceneOf(comp, at), gesture, touched);
    } else if (entry.part.kind == SelPart::Kind::PinLabel && pin != nullptr) {
      new SetPinLabelOffsetCmd(pin, entry.origin, at, gesture);
    } else {
      new MoveItemsCmd({entry.part.item},
                       {QPointF(entry.origin.x, entry.origin.y)},
                       {QPointF(at.x, at.y)}, gesture);
    }
  }

  new BlockGeometryCmd(dynamic_cast<SchItemBase *>(comp), gesture);

  if (hasPins)
    SchConnect::normalizeConnectivity(
        interact.view->scene(), interact.treeRootNode(), gesture, touched);

  undoStack->push(gesture);
  interact.updtPartsDecor();
  return false;
}

void PartsGesture::cancel() {
  if (comp == nullptr) return;
  applyDelta(Point(0, 0));
}
