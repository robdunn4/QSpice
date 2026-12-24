#include "InteractPlacing.h"

#include <QCursor>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QUndoCommand>
#include <QUndoStack>
#include <QtGlobal>

#include <cmath>

#include <SchItemBase.h>
#include <SchItemCoil.h>
#include <SchItemComp.h>
#include <SchItemTap.h>
#include <SchPointKey.h>
#include <SchRefDes.h>

#include "AddRemElemsCmd.h"
#include "InteractController.h"
#include "SchConnect.h"
#include "SchItemMove.h"
#include "SymPinRefs.h"

using sch::render::SchItemBase;
using sch::render::SchItemCoil;
using sch::render::SchItemComp;
using sch::render::SchItemTap;

PlacingActivity::PlacingActivity(SchViewInteract              &owner,
                                 const QList<QGraphicsItem *> &items,
                                 bool                          keepFree)
    : InteractActivity(owner), content(items), keepFreeRefDes(keepFree) {}

void PlacingActivity::enter() {
  interact.view->viewport()->setCursor(SchViewInteract::placementCursor());

  // Shown at once only with the pointer already in the view -- a hotkey,
  // a keyboard paste, a drag from the browser. From a menu or the
  // toolbar the pointer is elsewhere, and the content waits, inactive,
  // until it arrives (mouseMove()).
  QWidget     *port    = interact.view->viewport();
  const QPoint viewPos = port->mapFromGlobal(QCursor::pos());
  if (!port->rect().contains(viewPos)) return;

  follow(interact.view->mapToScene(viewPos));
}

void PlacingActivity::activate() {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr || active) return;
  active = true;

  // NAMED before they are shown, so the preview carries the designator
  // each component will actually keep -- R7, not the library's R1.
  //
  // Done here because every route in comes through here: hotkey, browser
  // double-click, browser drag, paste and duplicate. Naming them at each
  // entry point instead would mean four chances to forget one.
  //
  // Against the document's records as they stand, which cannot change
  // while a placement is in flight: the document lives in memory and
  // nothing else edits it. The incoming items are not in the tree yet, so
  // they never collide with themselves.
  //
  // In the order given, so a pasted run keeps its relative order -- R1,
  // R2, R3 pasted into a document holding R1..R5 become R6, R7, R8 rather
  // than being shuffled. SchRefDes renames the RECORDS; the labels that
  // changed are repainted here, found by node (a component's children
  // are not in record order).
  {
    QSet<QString> taken = sch::core::refdes::existing(interact.treeRootNode());
    for (QGraphicsItem *item : content) {
      SchItemComp *comp = dynamic_cast<SchItemComp *>(item);
      if (comp == nullptr) continue;
      const QString renamed =
          keepFreeRefDes ? sch::core::refdes::assignKeeping(comp->node(), taken)
                         : sch::core::refdes::assign(comp->node(), taken);
      if (renamed.isEmpty()) continue;

      const NodePtr textNode = sch::core::refdes::refDesNode(comp->node());
      for (QGraphicsItem *child : comp->childItems()) {
        SchItemBase *label = dynamic_cast<SchItemBase *>(child);
        if (label == nullptr || label->node() != textNode) continue;
        label->update();
        break;
      }
    }
  }

  QRectF bounds;
  for (QGraphicsItem *item : content) {
    scene->addItem(item);

    // Floating content draws on top of the document, as a drag does --
    // raised once it is in the scene, which sets its own Z.
    liftForMove(item);
    origPos.append(schItemPosition(item));

    // mapRectToScene, NOT the raw rect.
    //
    // elementRect() is in the item's OWN coordinates, and a component
    // carries its position in pos() rather than in its geometry -- its
    // rect is the union of its children around the component's local
    // origin. Using it unmapped put the center near (0,0) instead of
    // where the component actually sits, so the pasted content arrived
    // offset by that difference. It still tracked the cursor, because the
    // error is a constant.
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    const QRectF       rect    = item->mapRectToScene(
        (schItem != nullptr) ? schItem->elementRect() : item->boundingRect());
    bounds = bounds.isNull() ? rect : bounds.united(rect);
  }

  origCenter = bounds.center();

  // Selected while it floats, so the content carries the same highlight
  // it will have once dropped -- it reads as "this is what you are
  // placing" rather than as scenery, and there is no visual change at the
  // moment of the drop.
  for (QGraphicsItem *item : content) item->setSelected(true);
}

void PlacingActivity::end() {
  discard();
  interact.view->viewport()->unsetCursor();

  // Ended without a drop: what was selected before comes back -- unless
  // another placement is taking over, which keeps it set aside.
  if (!interact.replacingPlacement) interact.restoreSelection();
}

void PlacingActivity::discard() {
  if (content.isEmpty()) return;

  // Before the items go: the markers point at them. Removing a selected
  // item re-runs updtSelHandles(), which would rebuild them anyway, but
  // not until partway through the loop below.
  interact.clearNetAnchorMarks();

  // Never committed, so there is nothing to undo -- the items are simply
  // discarded. They own their tree nodes, which were never attached to
  // the document, so deleting them takes those with them.
  //
  // Still FLOATING while they go (content is cleared after), so the
  // selection changes this causes leave the handles alone -- see
  // SchViewInteract::updtSelHandles().
  QGraphicsScene *scene = interact.view->scene();
  for (QGraphicsItem *item : content) {
    if (scene != nullptr && item->scene() == scene) scene->removeItem(item);
    delete item;
  }

  content.clear();
  origPos.clear();
}

void PlacingActivity::follow(const QPointF &cursorScene) {
  if (content.isEmpty()) return;

  // The first time the pointer is in the view: the content appears.
  if (!active) activate();
  if (!active) return;

  // The DELTA is snapped, not the destination. Pasted geometry is already
  // on the 100-unit grid, so moving it by a multiple of 100 keeps every
  // pin and wire endpoint there -- which is the whole point of dragging it
  // into place rather than dropping it at an offset. Snapping the cursor
  // position instead would leave the content off-grid by whatever its
  // center's offset happened to be.
  const qreal   grid     = sch::core::kElectricalGrid;
  const QPointF rawDelta = cursorScene - origCenter;
  delta                  = QPointF(qRound(rawDelta.x() / grid) * grid,
                                   qRound(rawDelta.y() / grid) * grid);

  for (int i = 0; i < content.size() && i < origPos.size(); ++i)
    setSchItemPosition(content[i], origPos[i] + delta);

  interact.followNetAnchorMarks();
}

void PlacingActivity::clearForeignPinRefs(
    const QList<QGraphicsItem *> &items) const {
  const NodePtr root = interact.treeRootNode();
  if (root == nullptr || root->getEnumID() != QPI::SYM) return;

  // The pins there will be: the symbol's and any arriving.
  int pinCount = 0;
  for (const NodePtr &child : root->children())
    if (child->getEnumID() == QPI::PIN) ++pinCount;
  for (const QGraphicsItem *item : items) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem != nullptr && schItem->node() != nullptr &&
        schItem->node()->getEnumID() == QPI::PIN)
      ++pinCount;
  }

  for (const QGraphicsItem *item : items) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem == nullptr) continue;

    ArgPinNdx *field = SymPinRefs::pinNdxOf(schItem->node());
    if (field == nullptr) continue;

    const int index = field->getValue();
    if (index < -1 || index >= pinCount) field->setValue(-1);
  }
}

void PlacingActivity::drop() {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;
  if (content.isEmpty() || scene == nullptr || undoStack == nullptr) return;

  // Nothing is dropped that was never shown.
  if (!active) return;

  // No longer floating from here on: the selection changes below must
  // rebuild the handles for the dropped content.
  const QList<QGraphicsItem *> dropped = content;
  content.clear();
  origPos.clear();

  // Deliberately LEFT IN THE SCENE.
  //
  // They used to be removed here so the Add command could put them back,
  // which read tidily but broke connectivity: the passes below examine
  // the scene, so a pasted net dropped partway along a wire was invisible
  // to them and the wire never split. AddRemElemsCmd skips the scene half
  // when an item is already in a scene, so the command still owns the
  // tree half and still undoes correctly.
  clearForeignPinRefs(dropped);

  QUndoCommand *gesture =
      new QUndoCommand(undoText.isEmpty() ? QObject::tr("Paste") : undoText);
  new AddRemElemsCmd(scene, dropped, AddRemElemsCmd::Mode::Add,
                     interact.treeRootNode(), gesture);

  // Pasted wires can land on existing ones, complete a collinear run, or
  // change which wires meet a ground -- the same consequences a drag has,
  // handled the same way and in the same undo step.
  //
  // The pasted items are TOUCHED: a label arriving on a wire anchors to
  // it, while labels already on the sheet are left as they are.
  SchConnect::normalizeConnectivity(scene, interact.treeRootNode(), gesture,
                                    dropped);

  undoStack->push(gesture);

  // Dropped: back in the drawing order with the rest.
  for (QGraphicsItem *item : dropped) lowerAfterMove(item);

  interact.view->viewport()->unsetCursor();

  // The dropped content is the selection now; the one set aside is not
  // coming back.
  interact.forgetSelection();
  scene->clearSelection();
  for (QGraphicsItem *item : dropped) item->setSelected(true);

  if (interact.controller != nullptr) interact.controller->finished(this);
}

bool PlacingActivity::mousePress(QMouseEvent *event) {
  // The click is consumed either way, so it cannot also start a selection
  // or a drag. A press with no move before it (the pointer arriving and
  // clicking at once) shows the content where it is, then drops it.
  if (event->button() == Qt::LeftButton) {
    if (!active) follow(interact.view->mapToScene(event->pos()));
    drop();
    return true;
  }

  if (event->button() == Qt::RightButton) {
    if (interact.controller != nullptr) interact.controller->stop();
    return true;
  }

  return false;
}

bool PlacingActivity::mouseMove(QMouseEvent *event) {
  follow(interact.view->mapToScene(event->pos()));
  return true;
}

bool PlacingActivity::mouseRelease(QMouseEvent *) { return false; }

bool PlacingActivity::mouseDoubleClick(QMouseEvent *event) {
  // Qt sends the second click of a quick pair as a double-click instead
  // of a press: it drops, like any other click.
  return mousePress(event);
}

bool PlacingActivity::keyPress(QKeyEvent *event) {
  if (event->key() == Qt::Key_Escape) {
    if (interact.controller != nullptr) interact.controller->stop();
    return true;
  }

  // A built-in symbol hotkey: the next symbol of the same group, or
  // another group -- either replaces this placement. Only with no
  // modifier: Ctrl+R is rotate, not a resistor.
  if (event->modifiers() == Qt::NoModifier && !event->text().isEmpty()) {
    const QChar key = event->text().at(0).toUpper();
    if (key.isLetter() && interact.beginBuiltInInsert(key)) return true;
  }

  return false;
}

void PlacingActivity::restoreCursor() {
  interact.view->viewport()->setCursor(SchViewInteract::placementCursor());
}

void PlacingActivity::setHotkey(QChar key, int entryIndex) {
  hotkeyKey   = key;
  hotkeyEntry = entryIndex;
}

void PlacingActivity::transform(SchViewInteract::Xform xform) {
  QGraphicsScene *scene = interact.view->scene();
  if (content.isEmpty() || scene == nullptr) return;

  // Inactive -- not yet in the view -- it is not turned: what appears is
  // what was picked.
  if (!active) return;

  // The same pivot a selection would use: a single component its anchor,
  // a single graphic its center, a group the center of its bounds -- found
  // on the FIRST turn and then kept for the whole placement, in the
  // content's own (pre-cursor) coordinates, so turns never walk it. See
  // the sticky pivot in SchViewInteract::transformSel().
  Point center2;
  if (pivotValid) {
    center2 =
        Point(pivotOrig2.x + static_cast<int>(std::lround(delta.x() * 2.0)),
              pivotOrig2.y + static_cast<int>(std::lround(delta.y() * 2.0)));
  } else {
    if (!SchViewInteract::pivot2Of(content, center2)) return;
    pivotOrig2 =
        Point(center2.x - static_cast<int>(std::lround(delta.x() * 2.0)),
              center2.y - static_cast<int>(std::lround(delta.y() * 2.0)));
    pivotValid = true;
  }

  int m11 = 1, m12 = 0, m21 = 0, m22 = 1;
  switch (xform) {
  case SchViewInteract::Xform::RotateCcw:
    m11 = 0;
    m12 = -1;
    m21 = 1;
    m22 = 0;
    break;
  case SchViewInteract::Xform::RotateCw:
    m11 = 0;
    m12 = 1;
    m21 = -1;
    m22 = 0;
    break;
  case SchViewInteract::Xform::MirrorX:
    m11 = -1;
    m12 = 0;
    m21 = 0;
    m22 = 1;
    break;
  case SchViewInteract::Xform::MirrorY:
    m11 = 1;
    m12 = 0;
    m21 = 0;
    m22 = -1;
    break;
  }

  // Applied DIRECTLY, with no commands: the content is not in the
  // document, and the drop records it as it then stands.
  for (int i = 0; i < content.size() && i < origPos.size(); ++i) {
    QGraphicsItem *item    = content[i];
    SchItemBase   *schItem = dynamic_cast<SchItemBase *>(item);
    if (schItem == nullptr) continue;

    if (SchItemTap *tap = dynamic_cast<SchItemTap *>(item)) {
      // Both ends, as in a group turn.
      const Point end0 = tap->end(0);
      const Point end1 = tap->end(1);
      tap->setControlPoint(0, SchViewInteract::mapAboutCenter2(
                                  end0, center2, m11, m12, m21, m22));
      tap->setControlPoint(1, SchViewInteract::mapAboutCenter2(
                                  end1, center2, m11, m12, m21, m22));
    } else if (SchItemCoil *coil = dynamic_cast<SchItemCoil *>(item)) {
      // QSpice's way, as in a selection turn -- see
      // SchViewInteract::coilAfterXform().
      const QList<Point> ctrl = coil->controlPoints();
      if (ctrl.size() == 2) {
        Point p1   = ctrl[0];
        Point p2   = ctrl[1];
        int   code = coil->orientCode();
        SchViewInteract::coilAfterXform(xform, center2, m11, m12, m21, m22, p1,
                                        p2, code);
        coil->setControlPoint(0, p1);
        coil->setControlPoint(1, p2);
        coil->setOrientCode(code);
      }
    } else if (!schItem->controlPoints().isEmpty()) {
      // Mapped, with a mirror's swaps; a box shape's code turns too -- as
      // in a selection turn.
      const QList<Point> after = SchViewInteract::controlPointsAfterXform(
          schItem, xform, center2, m11, m12, m21, m22);
      for (int c = 0; c < after.size(); ++c)
        schItem->setControlPoint(c, after[c]);

      const int code = schItem->orientCode();
      if (code >= 0)
        schItem->setOrientCode(SchViewInteract::boxCodeAfterXform(xform, code));
    } else {
      const Point to = SchViewInteract::mapAboutCenter2(
          schItem->getPosition(), center2, m11, m12, m21, m22);
      const int code = schItem->orientCode();

      int newCode = code;
      switch (xform) {
      case SchViewInteract::Xform::RotateCcw:
        newCode = schItem->orientAfterTurn(true);
        break;
      case SchViewInteract::Xform::RotateCw:
        newCode = schItem->orientAfterTurn(false);
        break;
      case SchViewInteract::Xform::MirrorX:
      case SchViewInteract::Xform::MirrorY:
        newCode = schItem->orientAfterMirror();
        break;
      }

      // A built-in component with the library's drawing for the new
      // rotation is REPLACED by it -- inside the placement, so the
      // replacement follows the cursor and is what the drop records.
      QGraphicsItem *variant = (code >= 0 && newCode != code)
                                   ? interact.buildVariant(schItem, newCode, to)
                                   : nullptr;

      if (variant != nullptr) {
        scene->removeItem(item);
        delete item; // never in the document: its record goes with it

        scene->addItem(variant);
        variant->setSelected(true);
        content[i] = variant;
        item       = variant;
      } else {
        schItem->moveTo(to);
        if (code >= 0 && newCode != code) schItem->setOrientCode(newCode);
      }
    }

    // The new baseline: where it is now, less the cursor offset in force,
    // so the next mouse move keeps it where it is.
    origPos[i] = schItemPosition(item) - delta;
  }

  interact.followNetAnchorMarks();
}
