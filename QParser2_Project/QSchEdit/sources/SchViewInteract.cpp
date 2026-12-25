#include <SchViewBase.h>

#include "SchViewInteract.h"
#include "SelGuideDlg.h" // inside the block: these bring in <QDialog>
#include "StdValueDlg.h"

#include <QActionGroup>
#include <QApplication>
#include <QBrush>
#include <QCheckBox>
#include <QClipboard>
#include <QColor>
#include <QCursor>
#include <QDebug>
#include <QFileInfo>
#include <QGraphicsLineItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QObject>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QScrollBar>
#include <QSet>
#include <QStyleOptionGraphicsItem> // inside the block: SelHiLiteItem.h, below,
                                    // would bring it in first otherwise --
                                    // and with it <QRegularExpression>, whose
                                    // headers then warn C4251
#include <QTimer>
#include <QTransform>
#include <QUndoStack>
#include <QWheelEvent>
#include <QtGlobal>

#include <cmath>
#include <functional>
#include <typeinfo>

#include <ArgUtils2.h>
#include <ItemArc3P.h>
#include <ItemArc4P.h>
#include <ItemCoil.h>
#include <ItemEllipse.h>
#include <ItemLine.h>
#include <ItemPin.h>
#include <ItemRect.h>
#include <ItemSym.h>
#include <ItemTap.h>
#include <ItemText.h>
#include <ItemTreeIO.h>
#include <ItemTriangle.h>
#include <ItemZigzag.h>
#include <RenderStyle.h>
#include <SchBoxFrame.h>
#include <SchHierBlock.h>
#include <SchItemArc3P.h>
#include <SchItemArc4P.h>
#include <SchItemBase.h>
#include <SchItemCoil.h>
#include <SchItemComp.h>
#include <SchItemEllipse.h>
#include <SchItemJunction.h>
#include <SchItemLine.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchItemTap.h>
#include <SchItemText.h>
#include <SchItemTriangle.h>
#include <SchItemWire.h>
#include <SchItemZigzag.h>
#include <SchNetModel.h>
#include <SchPointKey.h>
#include <SchRefDes.h>
#include <SchRotDecode.h>
#include <SchStringDecode.h>
#include <SchTextLayout.h>
#include <SchTreeBuilder.h>
#include <SelHiLiteItem.h>

#include "AddRemElemsCmd.h"
#include "Arrange.h"
#include "DllBlock.h"
#include "EditControlPointCmd.h"
#include "InputPrefs.h"
#include "InteractController.h"
#include "InteractFocus.h"
#include "InteractGesture.h"
#include "InteractPlacing.h"
#include "InteractTextEdit.h"
#include "InteractTools.h"
#include "MoveItemsCmd.h"
#include "NetHighlight.h"
#include "PinCmds.h"
#include "PinOrderDlg.h"
#include "PortTypeMenu.h"
#include "PropMenu.h"
#include "RemovePinCmd.h"
#include "SchBuiltIns.h"
#include "SchClpbrd.h"
#include "SchConnect.h"
#include "SchEditAnchor.h"
#include "SchEditGuide.h"
#include "SchEditHandle.h"
#include "SchEditText.h"
#include "SchEditTextCtx.h"
#include "SchHelp.h"
#include "SchItemMove.h"
#include "SchNetDescDlg.h"
#include "SetCommentCmd.h"
#include "SetNetDescCmd.h"
#include "SetNetPortCmd.h"
#include "SetOrientCmd.h"
#include "SymPinAssocDlg.h"
#include "SymPinNdxCmd.h"
#include "ToolIcons.h"

#include <algorithm>

// SchRender names used in this file.
using sch::render::fontPixelSize;
namespace SchBoxFrame = sch::render::SchBoxFrame;
using sch::render::invertOverbars;
using sch::render::Rect;
using sch::render::RenderStyle;
using sch::render::sameTextEditState;
using sch::render::SchItemArc3P;
using sch::render::SchItemArc4P;
using sch::render::SchItemBase;
using sch::render::SchItemCoil;
using sch::render::SchItemComp;
using sch::render::SchItemEllipse;
using sch::render::SchItemJunction;
using sch::render::SchItemLine;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemRect;
using sch::render::SchItemTap;
using sch::render::SchItemText;
using sch::render::SchItemTriangle;
using sch::render::SchItemWire;
using sch::render::SchItemZigzag;
using sch::render::SchTextEditInfo;
using sch::render::SelFlashTarget;
using sch::render::SelHiLiteItem;
using sch::render::SelHiLiteStyle;
namespace SchTreeBuilder = sch::render::SchTreeBuilder;

namespace {

// Picking priority by kind of element, highest first -- see
// SchViewInteract::hitsAt().
int kindRank(const QGraphicsItem *item) {
  if (dynamic_cast<const SchItemText *>(item) != nullptr) return 4;
  if (dynamic_cast<const SchItemPin *>(item) != nullptr) return 3;
  if (dynamic_cast<const SchItemJunction *>(item) != nullptr) return 3;
  if (dynamic_cast<const SchItemComp *>(item) != nullptr) return 2;
  if (dynamic_cast<const SchItemWire *>(item) != nullptr) return 1;
  if (dynamic_cast<const SchItemNet *>(item) != nullptr) return 1;
  if (dynamic_cast<const SchItemTap *>(item) != nullptr) return 1;
  return 0;
}

QPointF snappedToGrid(const QPointF &point, qreal spacing) {
  if (spacing <= 0.0) return point;

  return QPointF(qRound(point.x() / spacing) * spacing,
                 qRound(point.y() / spacing) * spacing);
}
} // namespace

SchViewInteract::SchViewInteract(QGraphicsView *view, const Prefs *prefs,
                                 QUndoStack *undoStack)
    : view(view), prefs(prefs), undoStack(undoStack) {}

// ---------------------------------------------------------------------------
// Mouse press
// ---------------------------------------------------------------------------

bool SchViewInteract::handleMousePress(QMouseEvent *event) {
  // Right-click while a left-button drag is in progress cancels it.
  // Checked before anything else, so it can't be mistaken for the start
  // of some other interaction, and swallowed (return true) so no
  // context menu or selection change follows the cancel.
  if (event->button() == Qt::RightButton && leftButtonDown) {
    if (cancelActiveDrag()) return true;
    leftButtonDown = false; // pressed but never became a drag
    return true;
  }

  // Press bookkeeping happens HERE, before any branch below can return
  // early.
  //
  // CONFIRMED bug: the vertex, picked-point and attribute-text branches
  // all return true without reaching the ordinary left-button block
  // further down, which is where pressViewportPos, selAnchorScenePos
  // and pressedItem used to be set. A later mouse-move then saw
  // no gesture with press state left over from an EARLIER
  // gesture, and started a rubber band anchored at that stale point --
  // a selection rectangle with one corner somewhere far away. It also
  // made picking intermittent, since whether a band appeared depended
  // on what the previous press had been.
  //
  // A left press while a drag is still in progress means that drag's
  // RELEASE never arrived -- something took the mouse mid-drag (a popup,
  // a message box, a window switch) and the release went elsewhere. It
  // is canceled properly first: simply forgetting the gesture used to
  // leave its temporary items in the scene, and a rubber band left that
  // way was then orphaned by the next one -- a box no one could select or
  // delete. See also the matching check in handleMouseMove().
  if (event->button() == Qt::LeftButton && dragGesture != nullptr) {
    qWarning("SchViewInteract: a drag's release never arrived; canceled "
             "at the next press");
    cancelActiveDrag();
  }

  if (event->button() == Qt::LeftButton) notePress(event);

  // A highlighted net lasts until the next left click in the schematic,
  // wherever it lands -- on the net itself included.
  if (event->button() == Qt::LeftButton) clearNetHighlight();

  // Right-click on a text element opens its orientation menu, provided
  // no gesture is in flight -- a right-click during a drag still means
  // "cancel".
  if (event->button() == Qt::RightButton && dragGesture == nullptr &&
      !vertexHeld()) {
    const QPoint globalPos = event->globalPosition().toPoint();

    // SEVERAL selected parts, right-clicked on one of them: a menu for
    // all of them.
    if (!isTextEditing())
      if (const std::shared_ptr<PartsFocus> parts = partsFocus();
          parts != nullptr && parts->parts().size() >= 2) {
        SelPart hitPart;
        if (partAt(view->mapToScene(event->pos()), hitPart)) {
          bool inSelection = false;
          for (const SelPart &part : parts->parts())
            if (part.item == hitPart.item) inSelection = true;

          if (inSelection) {
            showPartsMenu(globalPos);
            return true;
          }
        }
      }

    // A hierarchical block's PIN has a menu of its own. Not while text is
    // being edited: a right-click inside the editor is for its menu, and
    // that one comes through showTextElementMenu() below.
    if (!isTextEditing())
      if (SchItemPin *pin = blockPinAt(view->mapToScene(event->pos()))) {
        showPinMenu(pin, globalPos);
        return true;
      }

    // What a left click there would pick -- but an element there that is
    // already selected wins, so a pick made by cycling or from the list
    // is the one the menu is for.
    const QList<QGraphicsItem *> hits =
        clickHitsAt(view->mapToScene(event->pos()));
    QGraphicsItem *hit = hits.isEmpty() ? nullptr : hits.first();
    for (QGraphicsItem *candidate : hits) {
      if (!candidate->isSelected()) continue;
      hit = candidate;
      break;
    }

    const bool hitSelectable =
        (hit != nullptr) && (hit->flags() & QGraphicsItem::ItemIsSelectable);

    // Right-clicking an UNSELECTED element selects it first, so the
    // menu's actions have something to act on. An element already in a
    // multi-selection is left alone, so the menu applies to the whole
    // selection.
    //
    // BEFORE the text menu, not after it. showTextElementMenu() finds its
    // subject in the SELECTION, so right-clicking an unselected net label
    // found nothing there, fell through to the element branch -- which
    // then selected the net and offered the generic menu. Only a net
    // already selected by a left-click got its own menu.
    //
    // Not while editing text or with a label active: both of those name
    // the menu's subject themselves.
    if (hitSelectable && !hit->isSelected() && !isTextEditing() &&
        labelFocus() == nullptr) {
      view->scene()->clearSelection();
      hit->setSelected(true);
    }

    // Precedence: a gesture in flight means "cancel" and never reaches
    // here; a text element or net label gets its own menu; any other
    // element gets the ELEMENT menu; empty canvas gets the schematic one.
    // Right-clicking a component and being offered "Add Wire" was never
    // useful.
    if (showTextElementMenu(globalPos)) return true;

    if (hitSelectable && elementMenuCb) {
      if (!hit->isSelected()) {
        view->scene()->clearSelection();
        hit->setSelected(true);
      }

      elementMenuCb(globalPos);
      return true;
    }

    if (contextMenuCb) {
      contextMenuCb(globalPos);
      return true;
    }
  }

  // A held vertex resolves on the next activity -- but NAVIGATING is not
  // activity. Panning and zooming are how the user gets to the place
  // they want to drag the vertex to, so they must leave it alone;
  // middle-drag is handled below and the wheel never reaches here.
  if (vertexHeld()) {
    if (event->button() == Qt::MiddleButton) {
      // Pan: fall through, vertex untouched.
    } else if (event->button() == Qt::RightButton) {
      // Explicit cancel, and swallowed so it cannot also mean anything
      // else.
      unwindVertex();
      return true;
    } else if (event->button() == Qt::LeftButton) {
      if (hitsVertexBox(view->mapToScene(event->pos()))) {
        startGesture(
            std::make_shared<VertexGesture>(*this, /*inserting=*/false));
        leftButtonDown = true;
        return true;
      }
      // A click elsewhere ends the hold, then goes on to do whatever
      // that click would normally have done.
      releaseVertex();
    }
  }

  // A picked point: a press on its box starts the drag, a press
  // anywhere else drops the pick and carries on.
  if (pointPicked() && event->button() == Qt::LeftButton) {
    if (pointFocus()->hitsBox(view->mapToScene(event->pos()))) {
      startGesture(std::make_shared<PointGesture>(*this));
      leftButtonDown = true;

      setPickedDescHidden(true);
      return true;
    }
    clearPickedPoint();
  }

  // PARTS of a component -- a block's pins and pin labels, any symbol's
  // attributes. Selecting and dragging are SEPARATE: a plain press on a
  // SELECTED part drags the parts selected; a press on any other part
  // only notes it -- a click selects it on the release (or adds or removes
  // it, with the modifiers; see modifyParts()), and a drag from it is a
  // band. The ACTIVE label goes on to its own handling below: dragged, or
  // clicked again to edit.
  if (event->button() == Qt::LeftButton) {
    const QPointF      scenePos  = view->mapToScene(event->pos());
    const SelOperation operation = currSelOperation(event->modifiers());

    SelPart part;
    if (partAt(scenePos, part)) {
      const std::shared_ptr<PartsFocus> parts = partsFocus();
      const bool inSelection = (parts != nullptr) && parts->contains(part);
      const bool isActive =
          (activeLabel() != nullptr) && (activeLabel() == part.item);

      if (operation == SelOperation::Replace && inSelection) {
        clearAttrText();
        exitLiveEdit();
        startGesture(std::make_shared<PartsGesture>(*this, scenePos, part));
        return true;
      }

      if (!(operation == SelOperation::Replace && isActive)) {
        pressedPartItem = part.item;
        pressedPartKind = static_cast<int>(part.kind);
        return true;
      }
    }
  }

  // Ctrl+press on a wire body splits it provisionally and follows the
  // drag until the release; a Ctrl+click that is not dragged leaves the
  // vertex held, with its drag box. Checked before selection so the press
  // cannot also select the wire underneath. (A right-click context menu
  // item should take this over once menus exist -- the modifier is a
  // stand-in.)
  //
  // The drag used to start a RUBBER BAND instead, leaving the vertex held
  // and unmoved.
  if (event->button() == Qt::LeftButton &&
      event->modifiers().testFlag(Qt::ControlModifier)) {
    if (beginInsertVertex(view->mapToScene(event->pos()))) {
      startGesture(std::make_shared<VertexGesture>(*this, /*inserting=*/true));
      return true;
    }
  }

  // Clicking the ACTIVE label again starts a drag -- and, if the press
  // never becomes one, opens the editor on release. Without the
  // no-drag rule every attempt to drag a label would open the editor
  // instead.
  const std::shared_ptr<LabelFocus> label = labelFocus();
  if (event->button() == Qt::LeftButton && label != nullptr &&
      label->hitsBox(view->mapToScene(event->pos()))) {
    if (label->text()->parentItem() != nullptr) {
      startGesture(std::make_shared<LabelGesture>(
          *this, view->mapToScene(event->pos())));
      leftButtonDown = true;
      return true;
    }
  }

  // A plain click near a connection point picks the POINT, before any
  // item hit-testing. It has to come first: an endpoint always lies on
  // its wire's body too, so hit-testing items would always answer
  // "the wire" and the point could never be reached.
  // (No vertex is held by now: a left press elsewhere released it above.)
  if (event->button() == Qt::LeftButton &&
      event->modifiers() == Qt::NoModifier) {
    // (A hierarchical block's PIN was taken above, with the parts: its
    // point is usually a wire's end too, and the pin is what a press
    // there is for -- the wire follows it. A wire end on a block pin is
    // still reached by dragging the wire from elsewhere.)

    if (pickPointAt(view->mapToScene(event->pos()))) {
      // Draggable in the SAME gesture: the press picks the point and
      // arms the drag, so holding and moving moves it. Releasing
      // without moving simply leaves it picked, since finishPointDrag()
      // records nothing when nothing moved.
      //
      // Leaving no gesture here was what let a mouse-move fall through to
      // the rubber-band branch instead.
      startGesture(std::make_shared<PointGesture>(*this));

      setPickedDescHidden(true);
      return true;
    }

    // Then attribute text, BEFORE any element hit-testing -- a label
    // lying inside its symbol's outline has to win, or it could never
    // be reached.
    if (SchItemText *text = attrTextAt(view->mapToScene(event->pos()))) {
      selectAttrText(text);
      leftButtonDown = true;
      return true;
    }
  }

  // Anything else cancels an active label, or selected parts -- a PLAIN
  // press. With the add / remove modifiers they stay, and the release
  // refuses to mix elements in (see handleMouseRelease()).
  if (event->button() == Qt::LeftButton &&
      currSelOperation(event->modifiers()) == SelOperation::Replace) {
    clearAttrText();
    if (partsFocus() != nullptr) releaseFocus();
  }

  // Alt+click: the list of everything a click here could pick -- unless
  // Alt alone has been made a selection modifier.
  if (event->button() == Qt::LeftButton &&
      event->modifiers() == Qt::AltModifier &&
      currSelOperation(event->modifiers()) == SelOperation::Replace &&
      !isTextEditing() && !vertexHeld()) {
    const QList<QGraphicsItem *> hits = clickHitsAt(selAnchorScenePos);
    if (!hits.isEmpty()) {
      leftButtonDown = false; // the menu takes the release
      exitLiveEdit();
      showPickList(hits, event->globalPosition().toPoint());
      return true;
    }
  }

  if (event->button() == Qt::LeftButton) {
    // State already recorded at the top of this function.

    // Live-edit handles: a press on one starts a manual drag of that
    // point (HandleGesture -- deliberately not QGraphicsItem's own
    // ItemIsMovable drag, which has no "cancel and snap back" hook, which
    // Escape-to-revert needs). A press on anything else lets the handles
    // go first, then is processed normally.
    if (const std::shared_ptr<HandlesFocus> handles = handlesFocus()) {
      const int index = handles->handleAt(selAnchorScenePos);
      if (index >= 0) {
        // A hierarchical block's box resizes as a BLOCK: snapped to its
        // pin grid, with the pins on its edges.
        if (BlockResizeGesture::blockOfBox(handles->element()) != nullptr)
          startGesture(std::make_shared<BlockResizeGesture>(
              *this, handles, index, selAnchorScenePos));
        else
          startGesture(std::make_shared<HandleGesture>(*this, handles, index));
        pressedItem = nullptr;
        return true;
      }
      exitLiveEdit();
    }

    // Both answers now; which one applies is known only once the
    // pointer either moves (a drag) or comes back up (a click). Hits
    // are TOP-LEVEL elements: any part of a component means the
    // component.
    const QList<PickHit> hits = hitsAt(selAnchorScenePos);
    pressedItem               = dragTargetOf(hits);
    for (const PickHit &hit : hits)
      if (hit.level >= SchItemBase::HitLevel::Weak)
        pressClickHits.append(hit.item);

    return true;
  }

  return false;
}

// ---------------------------------------------------------------------------
// Mouse move
// ---------------------------------------------------------------------------

bool SchViewInteract::handleMouseMove(QMouseEvent *event) {
  // A LOST RELEASE, caught as soon as the mouse moves: the view thinks
  // the left button is down, the event says it is not. Whatever drag was
  // under way is canceled -- its temporary items removed, anything it
  // moved put back -- rather than left half-done. See the matching check
  // in handleMousePress().
  if (leftButtonDown && !event->buttons().testFlag(Qt::LeftButton)) {
    qWarning("SchViewInteract: the left button is up but its release "
             "never arrived; drag canceled");
    cancelActiveDrag();
    leftButtonDown = false;
  }

  // Moving away ends click cycling: the next click starts from the best
  // pick again.
  if (cycleIndex >= 0 && (event->pos() - cycleViewportPos).manhattanLength() >=
                             QApplication::startDragDistance()) {
    cycleItems.clear();
    cycleIndex = -1;
  }

  if (!leftButtonDown) return false;

  // No gesture yet: a press becomes one once the pointer has moved far
  // enough to be a drag rather than a click -- a move if it was on
  // something movable, else a rubber band.
  if (dragGesture == nullptr) {
    const int distance = (event->pos() - pressViewportPos).manhattanLength();
    if (distance < QApplication::startDragDistance()) {
      // Still within click tolerance; not a drag yet.
      return true;
    }

    // Selecting and dragging are SEPARATE. A drag from the SELECTION
    // moves it -- all of it, when several things are selected. A drag
    // from anything else -- empty canvas, an element not selected, a
    // part pressed above -- is a band: it selects, by the modifiers, and
    // moves nothing.
    pressedPartItem = nullptr;
    if (pressedItem != nullptr &&
        (pressedItem->flags() & QGraphicsItem::ItemIsMovable) &&
        pressedItem->isSelected()) {
      startGesture(std::make_shared<MoveGesture>(*this));
    } else {
      startGesture(std::make_shared<RubberBandGesture>(*this));
    }
  }

  // Held: an update can end the gesture (the band's cursor change does
  // not, but nothing promises that).
  const std::shared_ptr<InteractGesture> current = dragGesture;
  if (current != nullptr) current->update(event);
  return true;
}

// ---------------------------------------------------------------------------
// Mouse release
// ---------------------------------------------------------------------------

bool SchViewInteract::handleMouseRelease(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton && leftButtonDown) {
    leftButtonDown = false;

    bool restoreSelHandles = false;

    if (dragGesture != nullptr) {
      const std::shared_ptr<InteractGesture> ending = dragGesture;

      if (ending->endsBeforeCommit()) {
        // No longer in flight while it commits: a label's click opens its
        // editor, and the point and vertex commits work on a pick that
        // outlives the drag.
        dragGesture.reset();
        ending->commit(event);
        pressedItem = nullptr;
        return true;
      }

      // Still in flight while it commits, so updtSelHandles() leaves the
      // handles alone until the end of this function.
      restoreSelHandles = ending->commit(event);
      if (dragGesture == ending) dragGesture.reset();
    } else if (view->scene() != nullptr) {
      // A plain click (no drag ever started). Reuses the same
      // SelOperation/modifier logic as rubber-band selection (see
      // currSelOperation()) so a plain click replaces the selection with
      // just the clicked item, while the configured add/remove modifiers
      // (Shift/Alt+Shift by default) still allow building a
      // multi-selection one click at a time, consistent with how
      // rubber-band selection already treats those same modifiers.
      //
      // CONFIRMED bug in an earlier version: it called
      // pressedItem->setSelected(!pressedItem->isSelected())
      // unconditionally -- toggling only the clicked item's own state
      // without ever clearing anything else, so clicking a new item while
      // others were already selected just added to the selection instead
      // of replacing it.
      //
      // What is picked is the CLICK answer (pressClickHits), not the drag
      // one: inside an unselected frame a drag rubber-bands, while a
      // click there picks whatever the frame contains.
      const SelOperation operation = currSelOperation(event->modifiers());

      // A CLICK on a part: it is selected now -- alone, or added or
      // removed by the modifiers. A lone attribute is the active label.
      if (pressedPartItem != nullptr) {
        const SelPart part{static_cast<SelPart::Kind>(pressedPartKind),
                           pressedPartItem};
        pressedPartItem = nullptr;

        if (operation != SelOperation::Replace) {
          modifyParts({part}, operation);
        } else if (part.kind == SelPart::Kind::Attr) {
          clearAttrText();
          selectAttrText(dynamic_cast<SchItemText *>(part.item));
        } else {
          clearAttrText();
          exitLiveEdit();
          selectParts({part});
        }

        pressedItem = nullptr;
        pressClickHits.clear();
        return true;
      }

      // Parts selected: whole elements are not added to them, nor taken
      // from them -- a beep, and nothing changes.
      if (operation != SelOperation::Replace && !currentParts().isEmpty()) {
        if (!pressClickHits.isEmpty()) QApplication::beep();
      } else if (operation == SelOperation::Replace)
        clickSelect(pressClickHits);
      else if (!pressClickHits.isEmpty())
        pressClickHits.first()->setSelected(operation != SelOperation::Remove);
      else view->scene()->clearSelection();
    }

    pressedItem = nullptr;
    pressClickHits.clear();

    if (restoreSelHandles) updtSelHandles();
    return true;
  }

  return false;
}

// ---------------------------------------------------------------------------
// Double-click -- enter live-edit
// ---------------------------------------------------------------------------

bool SchViewInteract::handleMouseDoubleClick(QMouseEvent *event) {
  if (event->button() != Qt::LeftButton || view->scene() == nullptr)
    return false;

  const QPointF scenePos = view->mapToScene(event->pos());

  // A hierarchical block's pin: its label is edited.
  if (SchItemPin *pin = blockPinAt(scenePos)) {
    beginPinLabelEdit(pin);
    return true;
  }

  // Double-clicking a label edits it directly, without the intermediate
  // selected state.
  if (SchItemText *text = attrTextAt(scenePos)) {
    selectAttrText(text);
    beginAttrTextEdit();
    return true;
  }

  // The element the first click of the pair picked, if it is here --
  // it may have been reached by cycling -- else the best pick.
  const QList<QGraphicsItem *> hits = clickHitsAt(scenePos);
  QGraphicsItem               *hit  = hits.isEmpty() ? nullptr : hits.first();
  for (QGraphicsItem *candidate : hits) {
    if (!candidate->isSelected()) continue;
    hit = candidate;
    break;
  }

  SchItemBase *schItem = dynamic_cast<SchItemBase *>(hit);
  if (schItem == nullptr) {
    exitLiveEdit();
    return true;
  }

  // A hierarchical block: its BOX, for resizing -- the box's two corner
  // handles, as a graphics box has, and nothing else selected. (Its pins
  // and labels were taken above. Enter Schematic is on the block's menu.)
  if (dynamic_cast<SchItemComp *>(schItem) != nullptr &&
      blockpin::isPortBlock(schItem->node())) {
    SchItemBase *box = nullptr;
    for (QGraphicsItem *child : schItem->childItems()) {
      SchItemBase *candidate = dynamic_cast<SchItemBase *>(child);
      if (BlockResizeGesture::blockOfBox(candidate) == nullptr) continue;
      box = candidate;
      break;
    }

    exitLiveEdit();
    if (box == nullptr) return true;

    view->scene()->clearSelection();
    showHandles(box, /*fromSelection=*/false);
    return true;
  }

  // Components/symbols don't support live-edit yet (planned, deferred
  // work -- see project notes). SchItemComp's default controlPoints()
  // is empty and its textKind() is None, so this check naturally
  // excludes it without naming it explicitly, and will naturally start
  // working the day SchItemComp overrides either of those.
  if (schItem->controlPoints().isEmpty() &&
      schEditTextCtxFor(schItem->textKind()) == nullptr) {
    exitLiveEdit();
    return true;
  }

  view->scene()->clearSelection();
  enterLiveEdit(schItem);
  return true;
}

// ---------------------------------------------------------------------------
// Key press -- Escape cancels a live-edit drag, or exits live-edit
// ---------------------------------------------------------------------------

bool SchViewInteract::handleKeyPress(QKeyEvent *event) {
  // Mid-gesture, only Escape -- which cancels it -- means anything. The
  // rest are swallowed: Delete, a symbol hotkey, ";" or Backspace acting
  // on what the mouse is holding would leave the release to record a
  // gesture on things that had changed or gone.
  if (gestureActive() && event->key() != Qt::Key_Escape) {
    event->accept();
    return true;
  }

  // Escape mid-drag cancels the DRAG, first and only. It used to come
  // after the checks below, so Escape while dragging a picked point, an
  // active label or a held vertex let go of the point, label or vertex
  // and left the drag itself running; and Escape while selecting text
  // with the mouse closed the whole editor.
  if (event->key() == Qt::Key_Escape && cancelActiveDrag()) return true;

  // (Text editing never gets here: the editor is an activity of its own,
  // TextEditActivity, and takes the keys itself.)
  //
  // Any keystroke counts as "other activity" for a held vertex. Escape
  // discards it; anything else resolves it (commit or unwind) and then
  // carries on being that keystroke.
  //
  // Zoom and pan bound to menu actions (Zoom to Fit, and so on) never
  // arrive here -- QAction shortcuts are consumed before the view sees
  // a key event -- so navigation leaves the vertex alone by that route
  // too.
  if (vertexHeld()) {
    if (event->key() == Qt::Key_Escape) {
      unwindVertex();
      return true;
    }
    releaseVertex();
  }

  // Escape also drops the focus -- a picked connection point, an active
  // attribute label, the handles. None is a drag, so cancelActiveDrag()
  // never saw them -- which once left a picked point's box on screen with
  // no way to dismiss it.
  if (event->key() == Qt::Key_Escape && focus != nullptr) {
    escapeFocus();
    return true;
  }

  // A built-in symbol hotkey. Checked AFTER the editor guard above and
  // before anything else claims plain letters, but only when no
  // modifier is held -- Ctrl+R is rotate, not a resistor.
  if (event->modifiers() == Qt::NoModifier && !event->text().isEmpty()) {
    const QChar key = event->text().at(0).toUpper();
    if (key.isLetter() && beginBuiltInInsert(key)) return true;
  }

  // ";" toggles a selected text element between directive and comment.
  // Only outside the editor, where the key is an ordinary character.
  if (event->key() == Qt::Key_Semicolon && toggleSelectedComment()) return true;

  // Selected PARTS: Delete deletes the pins among them, as one step --
  // a pin label or an attribute is not deleted (an attribute is hidden
  // from the Symbol Properties pane instead). Nothing to delete, a beep.
  if (event->key() == Qt::Key_Delete && partsFocus() != nullptr) {
    deleteParts();
    return true;
  }

  if (event->key() == Qt::Key_Delete) return deleteSelectionOrUnderCursor();

  return false;
}

// ---------------------------------------------------------------------------
// Live-edit
// ---------------------------------------------------------------------------

void SchViewInteract::enterLiveEdit(SchItemBase *item) {
  exitLiveEdit(); // the previous live edit, if any, ends first

  if (item == nullptr) return;

  // A component's ATTRIBUTE is edited as on a double-click: its anchor is
  // the component's, not the drawing's, and the label editor centers the
  // box on the label as drawn. The generic editor took that anchor for a
  // drawing position and opened the box as if the component sat at the
  // origin (Robert, 2026-11-20). A Multiple Choice attribute stays
  // selected, for Symbol Properties.
  if (SchItemText *attr = dynamic_cast<SchItemText *>(item);
      attr != nullptr && attr->parentItem() != nullptr) {
    selectAttrText(attr);
    beginAttrTextEdit();
    return;
  }

  if (schEditTextCtxFor(item->textKind()) != nullptr) {
    beginTextEdit(item);
    return;
  }

  // Opened on it, not from the selection: kept until something else
  // takes the focus.
  showHandles(item, /*fromSelection=*/false);
}

void SchViewInteract::exitLiveEdit(bool commitText) {
  if (const std::shared_ptr<TextEditActivity> edit = textEditing()) {
    if (commitText) edit->commit();
    else edit->cancel();
  }

  if (handlesFocus() != nullptr) releaseFocus();
}

void SchViewInteract::showHandles(SchItemBase *item, bool fromSelection) {
  if (item == nullptr || item->controlPoints().isEmpty()) return;
  setFocusTo(std::make_shared<HandlesFocus>(*this, item, fromSelection));
}

std::shared_ptr<HandlesFocus> SchViewInteract::handlesFocus() const {
  if (focus == nullptr || focus->kind() != InteractFocus::Kind::Handles)
    return nullptr;
  return std::static_pointer_cast<HandlesFocus>(focus);
}

std::shared_ptr<TextEditActivity> SchViewInteract::textEditing() const {
  if (controller == nullptr ||
      controller->activity() != InteractController::Activity::TextEdit)
    return nullptr;
  return std::static_pointer_cast<TextEditActivity>(
      controller->currentActivity());
}

SchEditText *SchViewInteract::editor() const {
  const std::shared_ptr<TextEditActivity> edit = textEditing();
  return (edit != nullptr) ? edit->editor() : nullptr;
}

SchItemBase *SchViewInteract::editedElement() const {
  const std::shared_ptr<TextEditActivity> edit = textEditing();
  return (edit != nullptr) ? edit->element() : nullptr;
}

SchItemBase *SchViewInteract::liveEditTarget() const {
  // A block's box stands for the BLOCK: Ctrl+R turns the block, not the
  // rectangle inside it.
  if (const std::shared_ptr<HandlesFocus> handles = handlesFocus()) {
    if (QGraphicsItem *block =
            BlockResizeGesture::blockOfBox(handles->element()))
      return dynamic_cast<SchItemBase *>(block);
    return handles->element();
  }
  return editedElement();
}

void SchViewInteract::notePress(QMouseEvent *event) {
  leftButtonDown    = true;
  pressViewportPos  = event->pos();
  selAnchorScenePos = view->mapToScene(event->pos());
  pressedItem       = nullptr;
  pressedPartItem   = nullptr;
  pressClickHits.clear();
}

SchTextSession SchViewInteract::captureTextSession(SchItemBase *item) const {
  SchTextSession state;
  if (item == nullptr) return state; // stays uncaptured -- see the struct

  state.captured   = true;
  state.info       = item->textEditInfo();
  state.orientCode = item->orientCode();
  state.fontSize   = item->fontSize();
  state.textColor  = item->textColorRaw();

  if (const SchItemText *text = dynamic_cast<const SchItemText *>(item)) {
    state.hasComment = true;
    state.comment    = text->isComment();
  }

  return state;
}

void SchViewInteract::applyTextSession(SchItemBase          *item,
                                       const SchTextSession &state) const {
  if (item == nullptr) return;

  // As in EditTextSessionCmd::apply(): an uncaptured snapshot would
  // blank the element and hide it.
  if (!state.captured) {
    qWarning("applyTextSession: refusing an uncaptured session");
    return;
  }

  if (state.orientCode >= 0) item->setOrientCode(state.orientCode);
  if (state.fontSize > 0.0) item->setFontSize(state.fontSize);
  if (state.textColor >= 0) item->setTextColorRaw(state.textColor);

  if (state.hasComment)
    if (SchItemText *text = dynamic_cast<SchItemText *>(item))
      text->setComment(state.comment);

  item->applyTextEdit(state.info);
}

void SchViewInteract::beginTextEdit(SchItemBase *item) {
  if (item == nullptr || view->scene() == nullptr || controller == nullptr)
    return;
  if (schEditTextCtxFor(item->textKind()) == nullptr) return;

  controller->starting(InteractController::Activity::TextEdit);
  controller->enter(TextEditActivity::openOn(*this, item));
  notifyEditStateChanged();
}

bool SchViewInteract::beginNewTextEdit(SchItemBase   *item,
                                       const QString &undoText) {
  if (item == nullptr || view->scene() == nullptr || controller == nullptr)
    return false;

  exitLiveEdit(); // the previous live edit, if any, ends first
  controller->starting(InteractController::Activity::TextEdit);

  const std::shared_ptr<TextEditActivity> edit =
      TextEditActivity::openOn(*this, item);
  if (edit == nullptr) return false;

  edit->setCreating(undoText);
  controller->enter(edit);
  notifyEditStateChanged();
  return true;
}

// One selection -- see selectionTouched(). Pointers are compared, and
// followed only once found among the scene's items: an item an undo
// took out is not there.
struct SelNote {
  QSet<QGraphicsItem *> items;
  QList<SelPart>        parts;
  SchItemText          *label = nullptr;
};

std::shared_ptr<SelNote> SchViewInteract::currentSelection() const {
  std::shared_ptr<SelNote> now = std::make_shared<SelNote>();

  if (view->scene() != nullptr)
    for (QGraphicsItem *item : view->scene()->selectedItems())
      now->items.insert(item);

  if (SchItemText *label = activeLabel()) now->label = label;
  else if (const std::shared_ptr<PartsFocus> parts = partsFocus())
    now->parts = parts->parts();
  return now;
}

void SchViewInteract::selectionTouched() {
  if (idleQueued) return;
  idleQueued = true;
  QTimer::singleShot(0, view, [this]() { refreshIdleSelection(); });
}

void SchViewInteract::refreshIdleSelection() {
  idleQueued    = false;
  idleSelection = currentSelection();

  // The command pushed since: this is the selection it left.
  if (afterOwed != nullptr && selNotes.contains(afterOwed))
    selNotes[afterOwed].second = idleSelection;
  afterOwed = nullptr;
}

void SchViewInteract::commandPushed(const QUndoCommand               *cmd,
                                    const QSet<const QUndoCommand *> &live) {
  // Notes for commands gone from the stack (undone and replaced, or
  // cleared): their pointers could be reused.
  for (auto it = selNotes.begin(); it != selNotes.end();)
    if (live.contains(it.key())) ++it;
    else it = selNotes.erase(it);
  for (auto it = pinMerges.begin(); it != pinMerges.end();)
    if (live.contains(it.key())) ++it;
    else it = pinMerges.erase(it);
  if (cmd == nullptr) return;

  // Before the selection is noted, so the selection after it leaves out
  // a pin the merge takes away.
  mergeOverlapsAfter(cmd);

  const std::shared_ptr<SelNote> before =
      (idleSelection != nullptr) ? idleSelection : std::make_shared<SelNote>();
  selNotes.insert(cmd, {before, currentSelection()});

  // ...its AFTER again once idle (selectionTouched()).
  afterOwed = cmd;
  selectionTouched();
}

void SchViewInteract::commandMerged(const QUndoCommand *cmd) {
  mergeOverlapsAfter(cmd);
  if (cmd == nullptr || !selNotes.contains(cmd)) return;
  afterOwed = cmd;
  selectionTouched();
}

void SchViewInteract::undoStepped(const QUndoCommand *cmd, bool after) {
  afterOwed = nullptr;

  // A redone command's pin merges follow it (undoStep() took them back
  // before an undo).
  if (after && cmd != nullptr) {
    const auto merges = pinMerges.constFind(cmd);
    if (merges != pinMerges.constEnd())
      for (const std::shared_ptr<AddRemElemsCmd> &merge : merges.value())
        merge->redo();
  }
  notePinPlaces();

  // Not while a text edit, placement or gesture owns the selection.
  if (isTextEditing() || isPlacing() || dragGesture != nullptr) {
    updtSelHandles();
    return;
  }

  // EVERY selection let go -- elements and their handles, block pins and
  // pin labels, a clicked attribute, a picked wire point. Net
  // highlighting is a view setting, and stays.
  releaseFocus();
  if (view->scene() != nullptr) view->scene()->clearSelection();

  // ...then the one that goes with this step, where things now are.
  const auto found = selNotes.constFind(cmd);
  if (cmd != nullptr && found != selNotes.constEnd()) {
    const std::shared_ptr<SelNote> &note =
        after ? found.value().second : found.value().first;
    if (note != nullptr) restoreSelection(*note);
  }

  updtSelHandles();
}

void SchViewInteract::restoreSelection(const SelNote &note) {
  if (view->scene() == nullptr) return;

  const QList<QGraphicsItem *> all = view->scene()->items();
  const QSet<QGraphicsItem *>  live(all.begin(), all.end());

  if (note.label != nullptr && live.contains(note.label) &&
      note.label->isDisplayed()) {
    selectAttrText(note.label);
    return;
  }

  if (!note.parts.isEmpty()) {
    QList<SelPart> parts;
    for (const SelPart &part : note.parts)
      if (live.contains(part.item)) parts.append(part);
    selectParts(parts);
    return;
  }

  for (QGraphicsItem *item : note.items)
    if (live.contains(item)) item->setSelected(true);
}

void SchViewInteract::updtSelHandles() {
  // Never while a gesture is running: rebuilding handles mid-drag would
  // delete the very handle being dragged.
  if (dragGesture != nullptr) return;

  // Selected PARTS are selected ALONE: anything joining the selection
  // lets them go. A part leaving the document (an undone Add Port) drops
  // out. Otherwise the boxes follow -- an undo or redo may have moved
  // them.
  if (const std::shared_ptr<PartsFocus> parts = partsFocus()) {
    const bool othersSelected =
        (view->scene() != nullptr) && !view->scene()->selectedItems().isEmpty();
    if (!othersSelected) parts->prune();

    if (othersSelected || parts->parts().isEmpty()) releaseFocus();
    else parts->updtDecor();
  }

  // An active label hidden by an edit (Symbol Properties' "Invis.", say)
  // is let go the same way: nothing left to see.
  if (const SchItemText *label = activeLabel();
      label != nullptr && !label->isDisplayed() && !isTextEditing())
    releaseFocus();

  // Before the placement and text-edit exits below: the markers are
  // independent of the handles, and are shown on floating content too,
  // where the endpoint handles are not.
  updtNetAnchorMarks();

  // Nor during a paste placement. The floating content is selected so it
  // shows its highlight, but endpoint handles on something that is not
  // yet in the document would be draggable in a way that makes no sense
  // -- and would be left stranded when the drop removes and re-adds the
  // items.
  if (isPlacing()) return;

  // A text edit owns the element outright while it's open.
  if (isTextEditing()) return;

  SchItemBase *target = nullptr;
  if (view->scene() != nullptr) {
    const QList<QGraphicsItem *> selItems = view->scene()->selectedItems();
    // Exactly one: handles for several elements at once would be
    // ambiguous to drag, and the multi-select gesture is a move.
    if (selItems.size() == 1) {
      SchItemBase *schItem = dynamic_cast<SchItemBase *>(selItems.first());
      if (schItem != nullptr && schItem->isElectrical() &&
          !schItem->controlPoints().isEmpty())
        target = schItem;
    }
  }

  const std::shared_ptr<HandlesFocus> handles = handlesFocus();

  // Handles opened by DOUBLE-CLICK have no selection behind them, so
  // `target` is null while they are shown. They still have to follow the
  // element -- rotating a box from the context menu moved the box and
  // left the handles where they were.
  if (target == nullptr && handles != nullptr && !handles->fromSelection()) {
    handles->rebuild();
    return;
  }

  if (handles != nullptr && target == handles->element()) {
    // Same element, but its geometry may have moved under the handles:
    // an undo, a redo, or a canceled drag all reposition a wire without
    // changing what is selected. Rebuilding is what stops handles sitting
    // at the element's previous position until it is deselected.
    if (handles->fromSelection()) handles->rebuild();
    return;
  }

  if (target == nullptr) {
    if (handles != nullptr && handles->fromSelection()) releaseFocus();
    return;
  }

  // A single selected wire: its handles, following the selection.
  exitLiveEdit();
  showHandles(target, /*fromSelection=*/true);
}

void SchViewInteract::clearNetAnchorMarks() {
  for (const NetAnchorMark &nm : netAnchorMarks) delete nm.mark;
  netAnchorMarks.clear();
}

void SchViewInteract::updtNetAnchorMarks() {
  clearNetAnchorMarks();

  if (view->scene() == nullptr) return;

  // Floating content included: it is selected while it is placed, so a
  // net being inserted shows its anchor from the start rather than only
  // once dropped. updtPlacement() keeps the marker under it.
  for (QGraphicsItem *item : view->scene()->selectedItems()) {
    SchItemNet *net = dynamic_cast<SchItemNet *>(item);
    if (net == nullptr) continue;

    const QList<QPointF> pts = SchConnect::scenePoints(net);
    if (pts.isEmpty()) continue;

    // Every selected net shows its anchor, connected or not, as QSpice
    // does. A free label's anchor is bottom-center -- updtNetAnchors()
    // puts it there -- and the marker simply sits wherever pt1 is.
    SchEditHandle *mark = new SchEditHandle();
    mark->setPos(pts.first());
    view->scene()->addItem(mark);
    netAnchorMarks.append({net, mark});
  }
}

void SchViewInteract::followNetAnchorMarks() {
  for (const NetAnchorMark &nm : netAnchorMarks) {
    const QList<QPointF> pts = SchConnect::scenePoints(nm.net);
    if (!pts.isEmpty()) nm.mark->setPos(pts.first());
  }
}

qreal SchViewInteract::graphicSnapStep(Qt::KeyboardModifiers mods) const {
  // 100 by default, 10 while Shift is held. The one rule for every
  // graphics gesture -- placing, editing a point, moving, dragging a
  // label -- so they cannot disagree.
  //
  // This used to take the GridSpacing preference (10 by default) and
  // honor SnapEnabled. Neither applies any more: graphics snap to 100
  // so they line up with the wiring and the displayed grid, and Shift is
  // the way to the finer grid.
  return mods.testFlag(Qt::ShiftModifier) ? sch::core::kFineGrid
                                          : sch::core::kGraphicGrid;
}

Point SchViewInteract::snapGraphicPoint(const QPointF        &scenePos,
                                        Qt::KeyboardModifiers mods) const {
  // Nothing connects to a graphic, but it snaps to the same 100-unit
  // grid as the wiring by default, with Shift for 10. Electrical items
  // have no finer grid at all -- see snapWirePoint().
  const double grid = graphicSnapStep(mods);

  return Point(static_cast<int>(qRound(scenePos.x() / grid) * grid),
               static_cast<int>(qRound(scenePos.y() / grid) * grid));
}

void SchViewInteract::setTool(SchTool tool) {
  if (tool == currTool() || controller == nullptr) return;

  // Disarming: whatever the tool had in progress is dropped.
  if (tool == SchTool::None) {
    if (controller->activity() == InteractController::Activity::Tool)
      controller->stop();
    return;
  }

  // Arming one: whatever else was going on ends first -- another tool
  // included, its work in progress dropped. Selection is suspended while
  // a tool is armed: clicks build geometry from here.
  controller->starting(InteractController::Activity::Tool);
  exitLiveEdit(/*commitText=*/true);
  if (view->scene() != nullptr) view->scene()->clearSelection();

  controller->enter(ToolActivity::make(*this, tool));
}

bool SchViewInteract::isBusy() const {
  // The activity's own work in progress -- content floating, text being
  // edited, a wire or shape partly drawn -- then the focus and the drag.
  return (controller != nullptr && controller->busy()) || vertexHeld() ||
         dragGesture != nullptr;
}

SchTool SchViewInteract::currTool() const {
  return (controller != nullptr) ? controller->tool() : SchTool::None;
}

Point SchViewInteract::snapWirePoint(const QPointF &scenePos) const {
  // No Shift variant. This once dropped to a 10-unit grid on the belief
  // that QSpice pins could sit on 10-unit coordinates; they cannot --
  // pins are always on the 100-unit grid -- so the finer grid only let
  // wire endpoints land where nothing could connect to them.
  const qreal grid = sch::core::kElectricalGrid;
  return Point(static_cast<int>(qRound(scenePos.x() / grid) * grid),
               static_cast<int>(qRound(scenePos.y() / grid) * grid));
}

namespace {

// The shared cursor artwork: an arrow with two endpoint handles joined
// by a segment, in whatever color the tool draws in.
QCursor makeSegmentCursor(const QColor &segColor) {
  constexpr int kSize = 32;

  QPixmap pm(kSize, kSize);
  pm.fill(Qt::transparent);

  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing, true);

  QPolygonF arrow;
  arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
        << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

  p.setPen(QPen(Qt::white, 2));
  p.setBrush(Qt::black);
  p.drawPolygon(arrow);
  p.setPen(QPen(Qt::black, 1));
  p.setBrush(Qt::black);
  p.drawPolygon(arrow);

  const QPointF a(19.5, 28.5);
  const QPointF b(28.5, 18.5);

  p.setPen(QPen(Qt::white, 3));
  p.drawLine(a, b);
  p.setPen(QPen(segColor, 1.5));
  p.drawLine(a, b);

  p.setPen(QPen(Qt::black, 1));
  p.setBrush(Qt::white);
  p.drawRect(QRectF(a.x() - 2.5, a.y() - 2.5, 5, 5));
  p.drawRect(QRectF(b.x() - 2.5, b.y() - 2.5, 5, 5));

  p.end();

  return QCursor(pm, 1, 1); // hot spot at the arrow's tip
}

} // namespace

namespace {

// Shared frame for the two-corner shape cursors: arrow, then whatever
// the caller draws between two markers.
QCursor makeShapeCursor(
    const std::function<void(QPainter &, const QRectF &)> &drawShape) {
  constexpr int kSize = 32;

  QPixmap pm(kSize, kSize);
  pm.fill(Qt::transparent);

  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing, true);

  QPolygonF arrow;
  arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
        << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

  p.setPen(QPen(Qt::white, 2));
  p.setBrush(Qt::black);
  p.drawPolygon(arrow);
  p.setPen(QPen(Qt::black, 1));
  p.setBrush(Qt::black);
  p.drawPolygon(arrow);

  const QRectF box(17.5, 16.5, 12, 11);
  drawShape(p, box);

  p.setPen(QPen(Qt::black, 1));
  p.setBrush(Qt::white);
  p.drawRect(QRectF(box.left() - 2, box.top() - 2, 4, 4));
  p.drawRect(QRectF(box.right() - 2, box.bottom() - 2, 4, 4));

  p.end();

  return QCursor(pm, 1, 1);
}

} // namespace

QCursor SchViewInteract::coilCursor() {
  static const QCursor cursor =
      makeShapeCursor([](QPainter &p, const QRectF &box) {
        // Three humps: enough to read as a winding at cursor size.
        QPainterPath path;
        const double step = box.width() / 3.0;
        path.moveTo(box.left(), box.bottom());

        for (int i = 0; i < 3; ++i) {
          const double x = box.left() + step * i;
          path.cubicTo(QPointF(x, box.top()), QPointF(x + step, box.top()),
                       QPointF(x + step, box.bottom()));
        }

        p.setPen(QPen(Qt::white, 3));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.setPen(QPen(RenderStyle::current().graphicAnnotation, 1.5));
        p.drawPath(path);
      });

  return cursor;
}

QCursor SchViewInteract::zigzagCursor() {
  static const QCursor cursor =
      makeShapeCursor([](QPainter &p, const QRectF &box) {
        QPolygonF    zig;
        const double step = box.width() / 4.0;

        for (int i = 0; i <= 4; ++i)
          zig << QPointF(box.left() + step * i,
                         (i % 2 == 0) ? box.bottom() : box.top());

        p.setPen(QPen(Qt::white, 3));
        p.drawPolyline(zig);
        p.setPen(QPen(RenderStyle::current().graphicAnnotation, 1.5));
        p.drawPolyline(zig);
      });

  return cursor;
}

QCursor SchViewInteract::arcCursor() {
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // A half-circle opening downwards, so its two ends and its
    // midpoint are all well inside the pixmap and none of the three
    // markers clips.
    const QRectF box(16.0, 17.0, 14.0, 14.0);

    p.setPen(QPen(Qt::white, 3));
    p.setBrush(Qt::NoBrush);
    p.drawArc(box, 0 * 16, 180 * 16);
    p.setPen(QPen(RenderStyle::current().graphicAnnotation, 1.5));
    p.drawArc(box, 0 * 16, 180 * 16);

    // Ends of the arc, then its midpoint -- the order the three clicks
    // go in.
    const QPointF left(box.left(), box.center().y());
    const QPointF right(box.right(), box.center().y());
    const QPointF mid(box.center().x(), box.top());

    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::white);
    for (const QPointF &pt : {left, right, mid})
      p.drawRect(QRectF(pt.x() - 2, pt.y() - 2, 4, 4));

    p.end();

    return QCursor(pm, 1, 1);
  }();

  return cursor;
}

QCursor SchViewInteract::ellipseCursor() {
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // The same box the rectangle cursor uses, drawn as an oval: the
    // gesture places two opposite corners of the bounding box, so the
    // markers sit where the box cursor's do.
    const QRectF box(17.5, 16.5, 12, 11);

    p.setPen(QPen(Qt::white, 3));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(box);
    p.setPen(QPen(RenderStyle::current().graphicAnnotation, 1.5));
    p.drawEllipse(box);

    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::white);
    p.drawRect(QRectF(box.left() - 2, box.top() - 2, 4, 4));
    p.drawRect(QRectF(box.right() - 2, box.bottom() - 2, 4, 4));

    p.end();

    return QCursor(pm, 1, 1);
  }();

  return cursor;
}

QCursor SchViewInteract::triangleCursor() {
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // Corners pulled in from the pixmap edge so the markers, which
    // straddle them, are not clipped.
    const QPointF a(23.0, 15.0);
    const QPointF b(30.0, 28.0);
    const QPointF c(16.0, 28.0);

    QPolygonF tri;
    tri << a << b << c;

    p.setPen(QPen(Qt::white, 3));
    p.setBrush(Qt::NoBrush);
    p.drawPolygon(tri);
    p.setPen(QPen(RenderStyle::current().graphicAnnotation, 1.5));
    p.drawPolygon(tri);

    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::white);
    for (const QPointF &pt : {a, b, c})
      p.drawRect(QRectF(pt.x() - 2, pt.y() - 2, 4, 4));

    p.end();

    return QCursor(pm, 1, 1);
  }();

  return cursor;
}

QCursor SchViewInteract::boxCursor() {
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // The box itself, white-backed so it stays legible over dark
    // geometry, with markers on the two corners a click places.
    const QRectF box(17.5, 16.5, 12, 11);

    p.setPen(QPen(Qt::white, 3));
    p.setBrush(Qt::NoBrush);
    p.drawRect(box);
    p.setPen(QPen(RenderStyle::current().graphicAnnotation, 1.5));
    p.drawRect(box);

    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::white);
    p.drawRect(QRectF(box.left() - 2, box.top() - 2, 4, 4));
    p.drawRect(QRectF(box.right() - 2, box.bottom() - 2, 4, 4));

    p.end();

    return QCursor(pm, 1, 1);
  }();

  return cursor;
}

QCursor SchViewInteract::annotCursor() {
  static const QCursor cursor =
      makeSegmentCursor(RenderStyle::current().graphicAnnotation);
  return cursor;
}

QCursor SchViewInteract::cursorForTool() const { return cursorFor(currTool()); }

QCursor SchViewInteract::cursorFor(SchTool tool) {
  switch (tool) {
  case SchTool::Wire:
  case SchTool::BusTap:
    return wireCursor();
  case SchTool::Box:
    return boxCursor();
  case SchTool::Triangle:
    return triangleCursor();
  case SchTool::Ellipse:
    return ellipseCursor();
  case SchTool::Arc3P:
  case SchTool::Arc4P:
    return arcCursor();
  case SchTool::Coil:
    return coilCursor();
  case SchTool::Zigzag:
    return zigzagCursor();
  case SchTool::Line:
    return annotCursor();
  case SchTool::Text:
  case SchTool::Comment:
    return textCursor();
  case SchTool::None:
    break;
  }

  return QCursor(Qt::ArrowCursor);
}

QCursor SchViewInteract::wireCursor() {
  // Two small handles joined by a diagonal line -- deliberately the
  // same shapes the editor already draws on wire endpoints, so the
  // cursor reads as "you are about to place wire endpoints" rather than
  // as a generic crosshair.
  //
  // Built ONCE: see placementCursor() for why.
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // The wire itself, drawn before the handles so they cap its ends.
    // White under blue so it stays legible over dark geometry.
    const QPointF a(19.5, 28.5);
    const QPointF b(28.5, 18.5);

    p.setPen(QPen(Qt::white, 3));
    p.drawLine(a, b);
    p.setPen(QPen(QColor(0, 0, 255), 1.5));
    p.drawLine(a, b);

    // Endpoint handles: white fill, black outline, as on screen.
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::white);
    p.drawRect(QRectF(a.x() - 2.5, a.y() - 2.5, 5, 5));
    p.drawRect(QRectF(b.x() - 2.5, b.y() - 2.5, 5, 5));

    p.end();

    return QCursor(pm, 1, 1); // hot spot at the arrow's tip
  }();

  return cursor;
}

QCursor SchViewInteract::placementCursor() {
  // An arrow with a paste badge: two overlapped pages, the convention
  // every toolbar already uses for paste, so the cursor says what the
  // pending gesture is rather than just "dragging something".
  //
  // Drawn rather than loaded from a resource so it needs no build-system
  // change; swapping in artwork later means replacing the painting here
  // and keeping the hot spot.
  //
  // Built ONCE: a cursor is set on every placement and on every pan
  // release during one, and re-rasterizing it each time would be waste.
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    // The pointer itself, white-outlined so it stays visible against
    // both the pale canvas and dark symbol line work.
    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // The badge, offset to the lower right so it never covers the tip.
    const QRectF back(16.5, 13.5, 9, 12);
    const QRectF front(20.5, 17.5, 10, 13);

    p.setPen(QPen(Qt::black, 1));
    p.setBrush(QColor(245, 245, 245));
    p.drawRect(back);
    p.drawRect(front);

    // A couple of strokes so the front page reads as a page rather than
    // an empty box at cursor size.
    p.setPen(QPen(QColor(90, 90, 90), 1));
    p.drawLine(QPointF(22.5, 21.5), QPointF(28.5, 21.5));
    p.drawLine(QPointF(22.5, 24.5), QPointF(28.5, 24.5));
    p.drawLine(QPointF(22.5, 27.5), QPointF(26.5, 27.5));

    p.end();

    // Hot spot at the arrow's tip, not the pixmap's center.
    return QCursor(pm, 1, 1);
  }();

  return cursor;
}

bool SchViewInteract::beginBuiltInInsert(QChar key) {
  // A symbol holds no components.
  if (symbolDoc) return false;

  const SchBuiltIns::Group *group = SchBuiltIns::groupForHotkey(key);
  if (group == nullptr || group->entries.isEmpty()) return false;

  // Same key again while one is in flight: show the NEXT symbol in the
  // group, wrapping. A different key starts that group from the top,
  // discarding whatever was being placed.
  const QChar                            upper = key.toUpper();
  const std::shared_ptr<PlacingActivity> placing =
      (controller != nullptr) ? controller->placing() : nullptr;
  const bool sameGroup = placing != nullptr && placing->hotkey() == upper;

  const int nextIndex = sameGroup ? (placing->hotkeyIndex() + 1) %
                                        static_cast<int>(group->entries.size())
                                  : 0;

  return placeBuiltIn(upper, nextIndex);
}

bool SchViewInteract::beginNetLabelInsert() {
  if (view->scene() == nullptr) return false;

  // Built by PARSING, as the hard-coded grounds are: the text below is
  // exactly what QSpice writes, so the parser is the only thing that has
  // to agree with it. Alignment 13 (CENTER_H | NORTH) matches the
  // Alignment 14 is CENTER_H | SOUTH -- the anchor sits at the label's
  // center-bottom, so the text stands above the point it attaches to.
  // Net labels never anchor any other way.
  //
  // Assembled as a std::string THROUGHOUT, never via QString: the
  // guillemets are single bytes 0xAB and 0xBB in Windows-1252, and
  // QString::toStdString() re-encodes them as two bytes of UTF-8 each,
  // which the parser does not recognize -- so the record silently
  // failed to parse and nothing was placed.
  //
  // The next free auto name, so a label placed into a document that
  // already has N01 and N02 arrives as N03 rather than colliding.
  const std::string name = sch::core::encodeQSpiceString(nextFreeNetName());

  // At QSpice's DefaultTextSize, as QSchEdit has it. Plain ASCII digits,
  // so safe in the std::string below.
  const std::string size =
      QString::number(RenderStyle::current().defaultTextSize, 'g', 6)
          .toStdString();

  const std::string text = "\xab"
                           "schematic\n"
                           "  \xab"
                           "net (0,0) " +
                           size + " 14 0 \"" + name +
                           "\"\xbb\n"
                           "\xbb\n";

  ItemTreeIO::ParseResult result = ItemTreeIO::readString(text, false);

  if (!result.ok) return false;

  const NodePtr root = result.tree.root();
  if (root == nullptr || root->children().empty()) return false;

  const QList<QGraphicsItem *> items =
      SchTreeBuilder::buildTopLevelItems(result.tree);

  if (items.isEmpty()) return false;

  // Not a built-in group, so nothing to cycle through.
  beginPlacement(items);
  return true;
}

QString SchViewInteract::nextFreeNetName() const {
  // Every name already in the document, however it got there -- placed
  // labels and wires alike.
  QSet<QString> taken;

  if (view->scene() != nullptr) {
    for (QGraphicsItem *item : view->scene()->items()) {
      // Labels and wires both carry names, and they are different
      // classes with different accessors -- there is no one method on
      // the base to ask.
      if (const SchItemNet *label = dynamic_cast<const SchItemNet *>(item)) {
        const QString name = label->netName().trimmed();
        if (!name.isEmpty()) taken.insert(name.toLower());
        continue;
      }

      if (const SchItemWire *wire = dynamic_cast<const SchItemWire *>(item)) {
        const QString name =
            sch::core::decodeQSpiceString(wire->netNameRaw()).trimmed();
        if (!name.isEmpty()) taken.insert(name.toLower());
      }
    }
  }

  // N01, N02... two digits at least, matching the auto names
  // nameNets() generates, and the lowest free one rather than one past
  // the highest.
  for (int n = 1;; ++n) {
    const QString candidate =
        QStringLiteral("N%1").arg(n, 2, 10, QLatin1Char('0'));

    if (!taken.contains(candidate.toLower())) return candidate;
  }
}

bool SchViewInteract::placeComponent(const NodePtr &component) {
  if (component == nullptr || view->scene() == nullptr) return false;

  // A symbol holds no components.
  if (symbolDoc) return false;

  // CLONED, always -- the library's own tree serves every insertion.
  const NodePtr copy = SchClpbrd::cloneSubtree(component);
  if (copy == nullptr) return false;

  ItemTree tree;

  // A whole schematic (a .sch from a symbol folder) is placed as
  // everything in it, the way a paste is.
  if (copy->getEnumID() == QPI::SCH) {
    tree.setRoot(copy);
  } else {
    tree.setRoot(ItemBase::makeItem(QPI::SCH));

    const NodePtr root = tree.root();
    if (root == nullptr) return false;

    root->addLast(copy);
  }

  // A LOOKUP symbol arrives merged with its default selections, as QSpice
  // places one (SchLookup.h). Its pin count is not reported: a symbol
  // whose pins all come from its LOOKUP files gains them here by design.
  const SchLookup::Report lookups = SchLookup::rebuildAll(tree.root());

  const QList<QGraphicsItem *> items = SchTreeBuilder::buildTopLevelItems(tree);
  if (items.isEmpty()) return false;

  SchLookup::showWarnings(items, lookups);
  reportLookups(lookups);

  // A snippet keeps its free designators; a symbol is renumbered. No
  // hotkey behind this one, so nothing to cycle: a second activation in
  // the browser replaces the placement rather than advancing it.
  beginPlacement(items, copy->getEnumID() == QPI::SCH);
  return true;
}

void SchViewInteract::reportLookups(const SchLookup::Report &report) const {
  for (const QString &line : report.problems) qWarning().noquote() << line;
  if (!report.problems.isEmpty()) statusMsg(report.problems.constFirst());
}

bool SchViewInteract::placeImage(const QByteArray &fileBytes, QSize pixels) {
  return placeImages({{fileBytes, pixels}});
}

bool SchViewInteract::placeImages(
    const QList<QPair<QByteArray, QSize>> &pictures) {
  if (pictures.isEmpty() || view->scene() == nullptr) return false;

  ItemTree tree;
  tree.setRoot(ItemBase::makeItem(QPI::SCH));

  const NodePtr root = tree.root();
  if (root == nullptr) return false;

  // One grid square between pictures.
  constexpr int kGap = 100;

  int left = 0;
  for (const QPair<QByteArray, QSize> &picture : pictures) {
    if (picture.first.isEmpty()) continue;

    ItemRectPtr rec =
        SchItemRect::makeImageRecord(picture.first, picture.second);
    const Point far = rec->pt2.getValue();
    rec->pt1.setValue(Point(left, 0));
    rec->pt2.setValue(Point(left + far.x, far.y));

    // A PNG of QSchEdit's carrying an SVG, made before its PNG followed
    // the picture's size: Redrawn for the size it is placed at.
    SchItemRect::refreshSvgPng(*rec);
    root->addLast(ItemBasePtr(rec));
    left += far.x + kGap;
  }

  const QList<QGraphicsItem *> items = SchTreeBuilder::buildTopLevelItems(tree);
  if (items.isEmpty()) return false;

  beginPlacement(items);
  return true;
}

bool SchViewInteract::placeBuiltIn(QChar key, int entryIndex) {
  const SchBuiltIns::Group *group = SchBuiltIns::groupForHotkey(key);
  if (group == nullptr || entryIndex < 0 || entryIndex >= group->entries.size())
    return false;

  if (view->scene() == nullptr) return false;

  // CLONED, always: the library's tree serves every insertion for the
  // rest of the session, so handing out the original would consume it
  // on first use.
  const NodePtr copy =
      SchClpbrd::cloneSubtree(group->entries[entryIndex].element);
  if (copy == nullptr) return false;

  // Wrapped in a tree of its own, because that is what the builder
  // takes -- the same shape the clipboard uses, and it makes the
  // payload a well-formed document rather than a loose record.
  ItemTree tree;
  tree.setRoot(ItemBase::makeItem(QPI::SCH));

  const NodePtr root = tree.root();
  if (root == nullptr) return false;

  root->addLast(copy);

  const SchLookup::Report lookups = SchLookup::rebuildAll(tree.root());

  const QList<QGraphicsItem *> items = SchTreeBuilder::buildTopLevelItems(tree);
  if (items.isEmpty()) return false;

  SchLookup::showWarnings(items, lookups);
  reportLookups(lookups);

  // The library file's own anchor is wherever the symbol happened to
  // sit in that file, which is meaningless here -- the placement
  // gesture positions it from the cursor.
  beginPlacement(items);

  // Recorded on the NEW placement, so the same key again advances: the
  // one before it -- and what it knew -- is gone by now.
  if (controller != nullptr)
    if (const std::shared_ptr<PlacingActivity> placing = controller->placing())
      placing->setHotkey(key, entryIndex);

  return true;
}

void SchViewInteract::beginPlacement(const QList<QGraphicsItem *> &items,
                                     bool           keepFreeRefDes,
                                     const QString &undoText) {
  if (items.isEmpty() || view->scene() == nullptr || controller == nullptr)
    return;

  // The selection is set aside FIRST, before starting() lets an active
  // label go. A placement replacing another keeps the first one's: what
  // is selected now is only that placement's floating content.
  const bool replacing = (controller->placing() != nullptr);
  if (!replacing) saveSelection();

  // What was going on ends first -- an earlier placement included: two at
  // once has no sensible meaning, and the newer one is what the user
  // asked for.
  replacingPlacement = replacing;
  controller->starting(InteractController::Activity::Placing);
  replacingPlacement = false;
  exitLiveEdit(/*commitText=*/true);

  // Whatever was selected before is deselected -- set aside above, and
  // back if this placement ends without a drop: the incoming content is
  // what the user is working with now, and leaving the old selection
  // highlighted would make the next click ambiguous -- the drop selects
  // the placed items, so two sets would appear selected at once. Selected
  // PARTS and an active label go now too, not when the content first
  // shows. Also takes any selection handles down with it.
  releaseFocus();
  view->scene()->clearSelection();

  const std::shared_ptr<PlacingActivity> placing =
      std::make_shared<PlacingActivity>(*this, items, keepFreeRefDes);
  if (!undoText.isEmpty()) placing->setUndoText(undoText);
  controller->enter(placing);
}

void SchViewInteract::saveSelection() {
  if (savedSelValid || view->scene() == nullptr) return;

  savedSelValid = true;
  savedItems    = view->scene()->selectedItems();
  savedPartItems.clear();
  savedPartKinds.clear();
  savedLabel = activeLabel();

  if (const std::shared_ptr<PartsFocus> parts = partsFocus()) {
    for (const SelPart &part : parts->parts()) {
      savedPartItems.append(part.item);
      savedPartKinds.append(static_cast<int>(part.kind));
    }
  }
}

void SchViewInteract::restoreSelection() {
  if (!savedSelValid) return;

  const QList<QGraphicsItem *> items     = savedItems;
  const QList<QGraphicsItem *> partItems = savedPartItems;
  const QList<int>             partKinds = savedPartKinds;
  QGraphicsItem               *label     = savedLabel;
  forgetSelection();

  QGraphicsScene *scene = view->scene();
  if (scene == nullptr) return;

  // Only what is still in the scene -- tested by pointer, WITHOUT
  // touching the item, which may be gone.
  const QList<QGraphicsItem *> inScene = scene->items();
  const QSet<QGraphicsItem *>  live(inScene.begin(), inScene.end());

  for (QGraphicsItem *item : items)
    if (live.contains(item)) item->setSelected(true);

  QList<SelPart> parts;
  for (qsizetype i = 0; i < partItems.size(); ++i) {
    if (!live.contains(partItems[i])) continue;

    SchItemBase *item = dynamic_cast<SchItemBase *>(partItems[i]);
    if (item != nullptr)
      parts.append(SelPart{static_cast<SelPart::Kind>(partKinds[i]), item});
  }

  if (!parts.isEmpty()) {
    selectParts(parts);
    return;
  }

  if (label == nullptr || !live.contains(label)) return;
  if (SchItemText *text = dynamic_cast<SchItemText *>(label))
    selectAttrText(text);
}

void SchViewInteract::forgetSelection() {
  savedSelValid = false;
  savedItems.clear();
  savedPartItems.clear();
  savedPartKinds.clear();
  savedLabel = nullptr;
}

bool SchViewInteract::isPlacing() const {
  if (controller == nullptr) return false;
  const std::shared_ptr<PlacingActivity> placing = controller->placing();
  return placing != nullptr && placing->floating();
}

void SchViewInteract::updtPlacement(const QPointF &cursorScene) {
  if (controller == nullptr) return;
  if (const std::shared_ptr<PlacingActivity> placing = controller->placing())
    placing->follow(cursorScene);
}

void SchViewInteract::finishPlacement() {
  if (controller == nullptr) return;
  if (const std::shared_ptr<PlacingActivity> placing = controller->placing())
    placing->drop();
}

void SchViewInteract::cancelPlacement() {
  if (controller != nullptr && controller->placing() != nullptr)
    controller->stop();
}

void SchViewInteract::beginPan(QMouseEvent *event) {
  isPanning          = true;
  lastPanViewportPos = event->pos();
  view->viewport()->setCursor(Qt::ClosedHandCursor);
}

void SchViewInteract::panMove(QMouseEvent *event) {
  const QPoint delta = event->pos() - lastPanViewportPos;
  view->horizontalScrollBar()->setValue(view->horizontalScrollBar()->value() -
                                        delta.x());
  view->verticalScrollBar()->setValue(view->verticalScrollBar()->value() -
                                      delta.y());
  lastPanViewportPos = event->pos();
}

void SchViewInteract::endPan() {
  // The pan borrowed the viewport cursor; the activity puts its own back
  // (InteractActivity::restoreCursor()).
  isPanning = false;
}

void SchViewInteract::updtPointDrag(const QPointF        &scenePos,
                                    Qt::KeyboardModifiers mods) {
  if (const std::shared_ptr<PointFocus> point = pointFocus())
    point->follow(scenePos, mods);
}

void SchViewInteract::finishPointDrag() {
  if (const std::shared_ptr<PointFocus> point = pointFocus()) point->finish();
}

void SchViewInteract::cancelPointDrag() {
  if (const std::shared_ptr<PointFocus> point = pointFocus()) point->cancel();
}

void SchViewInteract::beginAttrTextEdit() {
  const std::shared_ptr<LabelFocus> label = labelFocus();
  if (label == nullptr || view->scene() == nullptr || controller == nullptr)
    return;

  SchItemText *text = label->text();

  // A Multiple Choice attribute is picked in Symbol Properties, not typed
  // here: the click or double-click does nothing, as in QSpice, and the
  // label stays selected.
  if (!text->editsInline()) return;
  if (schEditTextCtxFor(text->textKind()) == nullptr) return;

  controller->starting(InteractController::Activity::TextEdit);

  // The highlight and tether go; the editor replaces them. The label
  // stays the focus.
  label->hideDecor();

  controller->enter(TextEditActivity::openOnLabel(*this, text));
  notifyEditStateChanged();
}

SchItemText *SchViewInteract::attrTextAt(const QPointF &scenePos) const {
  if (view->scene() == nullptr) return nullptr;

  for (QGraphicsItem *item :
       view->scene()->items(scenePos, Qt::IntersectsItemShape,
                            Qt::DescendingOrder, view->transform())) {
    SchItemText *text = dynamic_cast<SchItemText *>(item);
    if (text == nullptr) continue;

    // Children of components only. A top-level text element is a SPICE
    // directive or comment and behaves like any other element.
    if (dynamic_cast<SchItemComp *>(item->parentItem()) == nullptr) continue;

    // Hidden text is not drawn, so it cannot be clicked. It stays
    // reachable through the properties pane (and, eventually, a raw
    // edit mode that shows hidden items as if visible).
    if (!text->isDisplayed()) continue;

    return text;
  }

  return nullptr;
}

void SchViewInteract::selectAttrText(SchItemText *text) {
  // Whatever had the focus is let go -- a picked point included, which
  // could once stay picked beside an active label.
  releaseFocus();

  if (text == nullptr) return;

  if (view->scene() != nullptr) view->scene()->clearSelection();
  exitLiveEdit(/*commitText=*/true);

  focus = std::make_shared<LabelFocus>(*this, text);

  // Clearing the scene selection above told listeners BEFORE this label
  // became active; tell them again now it is, so the Symbol Properties
  // pane shows the label's symbol.
  notifyEditStateChanged();
}

QGraphicsItem *SchViewInteract::activeAttrSymbol() const {
  // Selected PARTS stand for their component too.
  if (const std::shared_ptr<PartsFocus> parts = partsFocus())
    return parts->owner();

  SchItemText *text = activeLabel();
  return (text != nullptr) ? text->parentItem() : nullptr;
}

NodePtr SchViewInteract::activePartNode() const {
  // Being edited: a part of a component, or a symbol's own element -- a
  // top-level element of a schematic has no row.
  if (const SchItemBase *edited = editedElement())
    if (edited->node() != nullptr &&
        (edited->parentItem() != nullptr || symbolDoc))
      return edited->node();

  // ONE part, and nothing else: several select no row.
  if (const std::shared_ptr<PartsFocus> parts = partsFocus()) {
    if (parts->parts().size() != 1) return nullptr;
    const SelPart &part = parts->parts().first();
    return (part.item != nullptr) ? part.item->node() : nullptr;
  }

  if (const SchItemText *label = activeLabel()) return label->node();

  // A symbol document's own element, selected alone.
  if (!symbolDoc || view->scene() == nullptr) return nullptr;
  const QList<QGraphicsItem *> sel  = view->scene()->selectedItems();
  const SchItemBase           *item = (sel.size() == 1)
                                          ? dynamic_cast<const SchItemBase *>(sel.first())
                                          : nullptr;
  return (item != nullptr) ? item->node() : nullptr;
}

bool SchViewInteract::choosePart(const NodePtr        &partNode,
                                 Qt::KeyboardModifiers mods) {
  QGraphicsScene *scene = view->scene();
  if (partNode == nullptr || scene == nullptr || isBusy()) return false;

  // The item drawing that record: a pin or an attribute of a component
  // -- or, in a symbol document, the symbol's own pin or text.
  SchItemBase *item = nullptr;
  for (QGraphicsItem *candidate : scene->items()) {
    SchItemBase *base = dynamic_cast<SchItemBase *>(candidate);
    if (base == nullptr || base->node() != partNode) continue;
    if (base->parentItem() == nullptr && !symbolDoc) continue;

    item = base;
    break;
  }
  if (item == nullptr) return false;

  // A symbol's own: an ELEMENT, selected as a click selects one. Hidden
  // or not -- a symbol document draws its hidden parts, faded.
  if (item->parentItem() == nullptr) {
    exitLiveEdit(/*commitText=*/true);
    releaseFocus();

    const SelOperation operation = currSelOperation(mods);
    if (operation == SelOperation::Replace) scene->clearSelection();
    item->setSelected(operation != SelOperation::Remove);

    view->ensureVisible(item->sceneBoundingRect());
    view->setFocus();
    return true;
  }

  // Only what can be seen: an internal pin draws nothing, and hidden text
  // is not drawn -- neither can be clicked, so neither is chosen here.
  SelPart part;
  if (SchItemPin *pin = dynamic_cast<SchItemPin *>(item)) {
    if (pin->isInternal()) return false;
    part = SelPart{SelPart::Kind::Pin, pin};
  } else if (SchItemText *text = dynamic_cast<SchItemText *>(item)) {
    if (!text->isDisplayed()) return false;
    part = SelPart{SelPart::Kind::Attr, text};
  } else {
    return false;
  }

  exitLiveEdit(/*commitText=*/true);

  const SelOperation operation = currSelOperation(mods);
  if (operation != SelOperation::Replace) {
    modifyParts({part}, operation);
  } else if (part.kind == SelPart::Kind::Attr) {
    // A lone attribute is the ACTIVE LABEL, as a click makes it.
    releaseFocus();
    scene->clearSelection();
    selectAttrText(static_cast<SchItemText *>(part.item));
  } else {
    scene->clearSelection();
    selectParts({part});
  }

  view->ensureVisible(item->sceneBoundingRect());
  view->setFocus();
  return true;
}

// ---------------------------------------------------------------------------
// Highlight Net
// ---------------------------------------------------------------------------

namespace {

// A wire or net label still on the sheet the model was built from.
bool onSheet(const sch::core::NetModel &model, const TreeNode *node) {
  for (const sch::core::NetModel::Wire &wire : model.wires())
    if (wire.node.get() == node) return true;
  for (const sch::core::NetModel::Label &label : model.labels())
    if (label.node.get() == node) return true;
  return false;
}

} // namespace

bool SchViewInteract::isNetHighlighted(const SchItemBase *item) const {
  if (!hiliteOn || item == nullptr || !item->isNetHighlighted()) return false;
  if (hiliteName.isEmpty() || treeRoot == nullptr) return true;

  // Lit is not enough: a bus lit by a member net's tap is not the bus
  // highlighted.
  const sch::core::NetModel model(treeRoot);
  const QString name = nethighlight::netNameOf(model, item->node().get());
  return name.isEmpty() || name.compare(hiliteName, Qt::CaseInsensitive) == 0;
}

void SchViewInteract::highlightNet(SchItemBase *item, bool on) {
  if (!on || item == nullptr || item->node() == nullptr ||
      treeRoot == nullptr) {
    clearNetHighlight();
    return;
  }

  const sch::core::NetModel model(treeRoot);
  hiliteOn     = true;
  hiliteAnchor = item->node();
  hiliteName   = nethighlight::netNameOf(model, item->node().get());

  markNetHighlight(
      nethighlight::members(model, hiliteName, item->node().get()));
}

void SchViewInteract::clearNetHighlight() {
  if (!hiliteOn) return;

  hiliteOn = false;
  hiliteAnchor.reset();
  hiliteName.clear();
  markNetHighlight({});
}

void SchViewInteract::updtNetHighlight() {
  if (!hiliteOn) return;

  if (treeRoot == nullptr) {
    clearNetHighlight();
    return;
  }

  const sch::core::NetModel model(treeRoot);
  const NodePtr             anchor = hiliteAnchor.lock();
  const TreeNode           *onSheetAnchor =
      (anchor != nullptr && onSheet(model, anchor.get())) ? anchor.get()
                                                                    : nullptr;

  // The NAME first: an anchor wire dragged off onto another net leaves
  // the highlight where it was. Only when nothing carries the name any
  // more -- the net renamed, say -- does it follow the anchor.
  nethighlight::NodeSet nodes =
      nethighlight::members(model, hiliteName, onSheetAnchor);
  if (nodes.isEmpty() && onSheetAnchor != nullptr) {
    hiliteName = nethighlight::netNameOf(model, onSheetAnchor);
    nodes      = nethighlight::members(model, hiliteName, onSheetAnchor);
  }

  if (nodes.isEmpty()) {
    clearNetHighlight();
    return;
  }

  markNetHighlight(nodes);
}

void SchViewInteract::markNetHighlight(const QSet<const TreeNode *> &nodes) {
  if (view->scene() == nullptr) return;

  for (QGraphicsItem *each : view->scene()->items()) {
    SchItemBase *item = dynamic_cast<SchItemBase *>(each);
    if (item == nullptr) continue;

    item->setNetHighlighted(item->node() != nullptr &&
                            nodes.contains(item->node().get()));
  }
}

void SchViewInteract::selectBlockPin(SchItemPin *pin) {
  if (pin == nullptr) {
    releaseFocus();
    return;
  }
  selectParts({SelPart{SelPart::Kind::Pin, pin}});
}

bool SchViewInteract::isPartSelected(const SchItemBase *part) const {
  if (part == nullptr) return false;
  if (part->isSelected()) return true;
  if (activeLabel() == part) return true;

  const std::shared_ptr<PartsFocus> parts = partsFocus();
  if (parts == nullptr) return false;

  for (const SelPart &selected : parts->parts())
    if (selected.item == part) return true;
  return false;
}

void SchViewInteract::flashSelectedPart(const NodePtr &partNode) {
  if (view->scene() != nullptr)
    for (QGraphicsItem *item : view->scene()->items()) {
      SelFlashTarget *target = dynamic_cast<SelFlashTarget *>(item);
      if (target == nullptr) continue;

      const SchItemBase *element = dynamic_cast<const SchItemBase *>(item);
      target->setSelFlash(partNode != nullptr && element != nullptr &&
                          element->node() == partNode && item->isSelected());
    }

  if (const std::shared_ptr<LabelFocus> label = labelFocus())
    label->setFlash(partNode != nullptr && label->text() != nullptr &&
                    label->text()->node() == partNode);

  if (const std::shared_ptr<PartsFocus> parts = partsFocus()) {
    const QGraphicsItem *flashed = nullptr;
    for (const SelPart &part : parts->parts())
      if (partNode != nullptr && part.item != nullptr &&
          part.item->node() == partNode)
        flashed = part.item;
    parts->setFlash(flashed);
  }
}

std::shared_ptr<PartsFocus> SchViewInteract::partsFocus() const {
  if (focus == nullptr || focus->kind() != InteractFocus::Kind::Parts)
    return nullptr;
  return std::static_pointer_cast<PartsFocus>(focus);
}

void SchViewInteract::updtPartsDecor() {
  if (const std::shared_ptr<PartsFocus> parts = partsFocus())
    parts->updtDecor();
}

void SchViewInteract::updtAttrTextDecor() {
  if (const std::shared_ptr<LabelFocus> label = labelFocus())
    label->updtDecor();
}

void SchViewInteract::clearAttrText() {
  if (labelFocus() != nullptr) releaseFocus();
}

// ---------------------------------------------------------------------------
// The focus
// ---------------------------------------------------------------------------

void SchViewInteract::releaseFocus() {
  if (focus == nullptr) return;

  // Forgotten FIRST, then let go: a held vertex's commit pushes to the
  // undo stack, and nothing that reacts may still see it held.
  const std::shared_ptr<InteractFocus> ending = focus;
  focus.reset();
  ending->release();

  // The pane loses the label's symbol, or the pin's block.
  if (ending->kind() == InteractFocus::Kind::Label ||
      ending->kind() == InteractFocus::Kind::Parts)
    notifyEditStateChanged();
}

void SchViewInteract::escapeFocus() {
  if (focus == nullptr) return;

  const std::shared_ptr<InteractFocus> ending = focus;
  focus.reset();
  ending->escape();

  if (ending->kind() == InteractFocus::Kind::Label ||
      ending->kind() == InteractFocus::Kind::Parts)
    notifyEditStateChanged();
}

void SchViewInteract::setFocusTo(const std::shared_ptr<InteractFocus> &next) {
  releaseFocus();
  focus = next;
}

std::shared_ptr<LabelFocus> SchViewInteract::labelFocus() const {
  if (focus == nullptr || focus->kind() != InteractFocus::Kind::Label)
    return nullptr;
  return std::static_pointer_cast<LabelFocus>(focus);
}

std::shared_ptr<PointFocus> SchViewInteract::pointFocus() const {
  if (focus == nullptr || focus->kind() != InteractFocus::Kind::Point)
    return nullptr;
  return std::static_pointer_cast<PointFocus>(focus);
}

std::shared_ptr<VertexFocus> SchViewInteract::vertexFocus() const {
  if (focus == nullptr || focus->kind() != InteractFocus::Kind::Vertex)
    return nullptr;
  return std::static_pointer_cast<VertexFocus>(focus);
}

SchItemText *SchViewInteract::activeLabel() const {
  const std::shared_ptr<LabelFocus> label = labelFocus();
  return (label != nullptr) ? label->text() : nullptr;
}

SchViewInteract::Target SchViewInteract::activeTarget() const {
  if (labelFocus() != nullptr) return Target::AttrText;
  if (pointFocus() != nullptr) return Target::Point;
  return Target::Elements;
}

bool SchViewInteract::pointPicked() const { return pointFocus() != nullptr; }

bool SchViewInteract::vertexHeld() const { return vertexFocus() != nullptr; }

double SchViewInteract::pickRadiusScene() const {
  const qreal pixels = (prefs != nullptr) ? prefs->pickRadiusPixels()
                                          : Prefs::kDefaultPickRadiusPixels;

  // hypot of the transform's first row, NOT m11: m11 is scale*cos of
  // any rotation and goes negative under a mirror. The view is never
  // rotated today, but this is the form that stays correct if it ever
  // is -- and the m11 shortcut has already caused one real bug here.
  const QTransform xform = view->transform();
  const double     scale = std::hypot(xform.m11(), xform.m12());

  return (scale > 0.0) ? pixels / scale : pixels;
}

bool SchViewInteract::pickPointAt(const QPointF &scenePos) {
  clearPickedPoint();

  const std::shared_ptr<PointFocus> picked =
      PointFocus::pickAt(*this, scenePos);
  if (picked == nullptr) return false;

  // Whatever else had the focus is let go -- an active label included,
  // which once stayed active beside the picked point.
  releaseFocus();

  // Selection is cleared: a picked point and a selected element are
  // different things, and showing both would make the next drag
  // ambiguous.
  view->scene()->clearSelection();
  exitLiveEdit(/*commitText=*/true);

  focus = picked;
  return true;
}

void SchViewInteract::setPickedDescHidden(bool hidden) {
  if (const std::shared_ptr<PointFocus> point = pointFocus())
    point->setDescHidden(hidden);
}

void SchViewInteract::clearPickedPoint() {
  if (pointFocus() != nullptr) releaseFocus();
}

bool SchViewInteract::beginInsertVertex(const QPointF &scenePos) {
  if (view->scene() == nullptr) return false;

  // Any focus is let go first -- a held vertex resolves, before the scene
  // is searched for the wire to split.
  releaseFocus();

  const std::shared_ptr<VertexFocus> held =
      VertexFocus::insertAt(*this, scenePos);
  if (held == nullptr) return false;

  exitLiveEdit(/*commitText=*/true);
  view->scene()->clearSelection();

  focus = held;
  return true;
}

void SchViewInteract::updtInsertVertex(const QPointF        &scenePos,
                                       Qt::KeyboardModifiers mods) {
  if (const std::shared_ptr<VertexFocus> held = vertexFocus())
    held->follow(scenePos, mods);
}

bool SchViewInteract::hitsVertexBox(const QPointF &scenePos) const {
  const std::shared_ptr<VertexFocus> held = vertexFocus();
  return held != nullptr && held->hitsBox(scenePos);
}

void SchViewInteract::releaseVertex() {
  if (vertexFocus() != nullptr) releaseFocus();
}

void SchViewInteract::unwindVertex() {
  const std::shared_ptr<VertexFocus> held = vertexFocus();
  if (held == nullptr) return;

  focus.reset();
  held->unwind();
}

QCursor SchViewInteract::textCursor() {
  static const QCursor cursor = []() {
    constexpr int kSize = 32;

    QPixmap pm(kSize, kSize);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPolygonF arrow;
    arrow << QPointF(1, 1) << QPointF(1, 17) << QPointF(5, 13) << QPointF(8, 20)
          << QPointF(11, 19) << QPointF(8, 12) << QPointF(13, 12);

    p.setPen(QPen(Qt::white, 2));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);
    p.setPen(QPen(Qt::black, 1));
    p.setBrush(Qt::black);
    p.drawPolygon(arrow);

    // A page with a few lines of text on it.
    const QRectF page(18.5, 16.5, 11, 14);

    p.setPen(QPen(Qt::black, 1));
    p.setBrush(QColor(250, 250, 250));
    p.drawRect(page);

    p.setPen(QPen(QColor(80, 80, 80), 1));
    for (int i = 0; i < 4; ++i) {
      const double y     = page.top() + 3 + i * 3;
      const double right = (i == 3) ? page.right() - 4 : page.right() - 2;
      p.drawLine(QPointF(page.left() + 2, y), QPointF(right, y));
    }

    p.end();

    return QCursor(pm, 1, 1);
  }();

  return cursor;
}

SchItemText *SchViewInteract::selectedTextElement() const {
  if (view->scene() == nullptr) return nullptr;

  if (labelFocus() != nullptr) return activeLabel();

  const QList<QGraphicsItem *> sel = view->scene()->selectedItems();
  if (sel.size() != 1) return nullptr;

  return dynamic_cast<SchItemText *>(sel.first());
}

bool SchViewInteract::toggleSelectedComment() {
  // Floating text is selected but not in the document -- an undo
  // command against it would outlive a canceled placement.
  if (isPlacing()) return false;

  SchItemText *text = selectedTextElement();
  if (text == nullptr || undoStack == nullptr) return false;

  undoStack->push(
      new SetCommentCmd(text, text->isComment(), !text->isComment()));
  return true;
}

int SchViewInteract::selectedComponentCount() const {
  if (view->scene() == nullptr || isPlacing()) return 0;

  int count = 0;
  for (QGraphicsItem *item : view->scene()->selectedItems())
    if (dynamic_cast<SchItemComp *>(item) != nullptr) ++count;
  return count;
}

bool SchViewInteract::arrangeSelection(arrange::Op op) {
  QGraphicsScene *scene = view->scene();
  if (scene == nullptr || isPlacing() || isBusy()) return false;

  // The components, and each one's box: Its symbol's drawing and pins,
  // in scene coordinates -- not its attribute texts.
  QList<SchItemComp *> comps;
  QList<QRectF>        boxes;
  for (QGraphicsItem *item : scene->selectedItems()) {
    SchItemComp *comp = dynamic_cast<SchItemComp *>(item);
    if (comp == nullptr) continue;
    comps.append(comp);
    boxes.append(comp->mapRectToScene(comp->elementRect()));
  }

  const QList<QPointF> moves =
      arrange::deltas(op, boxes, sch::core::kElectricalGrid);
  if (moves.size() != comps.size()) return false;

  // Only those that move, and where each of their pins goes.
  QList<QGraphicsItem *>              moved;
  QList<QPointF>                      oldPos;
  QList<QPointF>                      newPos;
  QHash<sch::core::PointKey, QPointF> pinMoves;
  for (int i = 0; i < comps.size(); ++i) {
    if (moves[i].isNull()) continue;
    moved.append(comps[i]);
    oldPos.append(schItemPosition(comps[i]));
    newPos.append(oldPos.last() + moves[i]);
    for (const QPointF &pin : SchConnect::scenePoints(comps[i]))
      pinMoves.insert(sch::core::keyFor(pin), moves[i]);
  }
  if (moved.isEmpty()) return false;

  // Every wire end on a moved pin, selected wire or not: Each follows
  // its own pin, so a wire between two moved components keeps both ends
  // and may turn diagonal.
  struct WireEnd {
    SchItemWire *wire  = nullptr;
    int          index = 0;
    Point        from;
    Point        to;
  };
  QList<WireEnd> ends;
  for (QGraphicsItem *item : scene->items()) {
    SchItemWire *wire = dynamic_cast<SchItemWire *>(item);
    if (wire == nullptr) continue;

    const QList<QPointF> points = SchConnect::scenePoints(wire);
    const QList<Point>   ctrl   = wire->controlPoints();
    for (int i = 0; i < points.size() && i < ctrl.size(); ++i) {
      const auto found = pinMoves.constFind(sch::core::keyFor(points[i]));
      if (found == pinMoves.constEnd()) continue;
      const Point by(static_cast<int>(std::lround(found->x())),
                     static_cast<int>(std::lround(found->y())));
      ends.append(
          WireEnd{wire, i, ctrl[i], Point(ctrl[i].x + by.x, ctrl[i].y + by.y)});
    }
  }

  // The final positions first, so the connectivity passes below see them
  // -- as a drag leaves them before its release (MoveGesture::commit()).
  for (int i = 0; i < moved.size(); ++i)
    setSchItemPosition(moved[i], newPos[i]);
  for (const WireEnd &end : ends) end.wire->setControlPoint(end.index, end.to);

  // One undo step, as a drag is.
  QUndoCommand *step = new QUndoCommand(arrange::undoText(op));
  new MoveItemsCmd(moved, oldPos, newPos, step);

  QList<QGraphicsItem *> zeroLength;
  for (const WireEnd &end : ends) {
    new EditControlPointCmd(end.wire, end.index, end.from, end.to, step);

    // A wire whose two ends now meet has no length, which QSpice does
    // not allow: Removed, as a drag removes one.
    const QList<Point> ctrl = end.wire->controlPoints();
    if (ctrl.size() >= 2 && ctrl[0].x == ctrl[1].x && ctrl[0].y == ctrl[1].y &&
        !zeroLength.contains(end.wire))
      zeroLength.append(end.wire);
  }
  if (!zeroLength.isEmpty())
    new AddRemElemsCmd(scene, zeroLength, AddRemElemsCmd::Mode::Remove, nullptr,
                       step);

  SchConnect::normalizeConnectivity(scene, treeRootNode(), step, moved);
  undoStack->push(step);

  // The selection's outline follows its components.
  view->viewport()->update();
  return true;
}

bool SchViewInteract::deleteSelectionOrUnderCursor() {
  if (view->scene() == nullptr || undoStack == nullptr) return false;

  // Not while content is floating: it is selected, and a Remove command
  // would take ownership of items the placement still holds -- the same
  // double ownership that crashed Cut. Escape or a right-click discards
  // floating content.
  if (isPlacing()) return false;

  // Nor while a TOOL is armed. Its previews -- the floating bus tap, a
  // shape still being drawn -- are scene items the tool owns and will
  // delete itself; a Remove command taking one as well deleted it twice.
  // CONFIRMED as an access violation in ~AddRemElemsCmd at exit.
  if (currTool() != SchTool::None) return false;

  // A picked point is a drag handle, not a selection -- Delete has no
  // meaning for a coordinate, so it drops the pick and does nothing
  // else rather than deleting whatever happens to be under the cursor.
  if (pointPicked()) {
    clearPickedPoint();
    return true;
  }

  // An attribute label belongs to its symbol: removing it means hiding
  // it, not deleting a record. Delete drops the selection and does
  // nothing else.
  if (labelFocus() != nullptr) {
    clearAttrText();
    return true;
  }

  QList<QGraphicsItem *> doomed = view->scene()->selectedItems();

  if (doomed.isEmpty()) {
    // Nothing selected: act on whatever is under the pointer. The
    // cursor is read from the widget rather than from a stored
    // position, because a key press carries no coordinates and the
    // pointer may not have moved since the last one.
    const QPoint viewPos = view->viewport()->mapFromGlobal(QCursor::pos());
    if (!view->viewport()->rect().contains(viewPos)) return false;

    // What a click there would pick -- top-level, so a component's pin
    // or label means the component, exactly as selection treats it.
    const QList<QGraphicsItem *> hits = clickHitsAt(view->mapToScene(viewPos));
    QGraphicsItem               *hit  = hits.isEmpty() ? nullptr : hits.first();

    // Only a DOCUMENT element: selectable, and backed by a record. That
    // excludes every UI-only item that can sit under the pointer --
    // handles, anchor markers, previews -- whose owner deletes it.
    const SchItemBase *schHit = dynamic_cast<const SchItemBase *>(hit);
    const bool isElement = (schHit != nullptr) && (schHit->node() != nullptr) &&
                           (hit->flags() & QGraphicsItem::ItemIsSelectable);

    if (isElement) doomed.append(hit);
  }

  // Derived elements are not independently deletable.
  QList<QGraphicsItem *> elems;
  for (QGraphicsItem *item : doomed)
    if (dynamic_cast<SchItemJunction *>(item) == nullptr) elems.append(item);

  if (elems.isEmpty()) return false;

  // An open live-edit session may be editing one of these.
  exitLiveEdit(/*commitText=*/false);

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Delete"));
  new AddRemElemsCmd(view->scene(), elems, AddRemElemsCmd::Mode::Remove,
                     nullptr, gesture);

  // Removing a wire can leave neighbors that should now be one, and
  // can change which wires meet a ground symbol. Junctions re-derive
  // off the undo stack, so they need nothing here.
  SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), gesture);

  undoStack->push(gesture);
  return true;
}

// See the header.
Point SchViewInteract::tapVectorAfter(const Point &v, bool rotate, bool ccw,
                                      bool mirrorX) {
  if (rotate) return SchItemTap::turned45(v, ccw);
  return mirrorX ? Point(-v.x, v.y) : Point(v.x, -v.y);
}

void SchViewInteract::transformTap(SchItemTap *tap, Xform xform) {
  if (tap == nullptr || undoStack == nullptr) return;

  const bool rotate = (xform == Xform::RotateCcw || xform == Xform::RotateCw);

  // The pivot end stays put; the other end moves to pivot + new vector.
  const int   pivot = tap->pivotIndex();
  const int   other = 1 - pivot;
  const Point at    = tap->end(pivot);
  const Point from  = tap->end(other);

  const Point v(from.x - at.x, from.y - at.y);
  const Point w = tapVectorAfter(v, rotate, xform == Xform::RotateCcw,
                                 xform == Xform::MirrorX);
  if (w.x == v.x && w.y == v.y) return; // e.g. mirroring a vertical tap

  QUndoCommand *gesture =
      new QUndoCommand(rotate ? QObject::tr("Rotate") : QObject::tr("Mirror"));
  new EditControlPointCmd(tap, other, from, Point(at.x + w.x, at.y + w.y),
                          gesture);
  undoStack->push(gesture);

  // The moved end may now meet a wire or a bus; same passes as any turn.
  QUndoCommand *after = new QUndoCommand(QObject::tr("Connect"));
  SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), after);

  if (after->childCount() > 0) undoStack->push(after);
  else delete after;
}

void SchViewInteract::invertOverbarsOf(SchItemBase *item) {
  if (item == nullptr || undoStack == nullptr) return;

  const SchTextSession before = captureTextSession(item);
  if (!before.captured) return;

  SchTextSession after = before;
  // Never inside a locked prefix -- a Programmable Attribute's "NAME=".
  after.info.text = invertOverbars(before.info.text, before.info.lockedPrefix,
                                   static_cast<int>(before.info.text.size()))
                        .text;

  if (after.info.text == before.info.text) return; // e.g. only line breaks

  // A NET LABEL's overbars are part of its NAME -- Q and barred Q are
  // different nets -- so the wires are renamed in the same undo step,
  // exactly as for an edit. See TextEditActivity::commit().
  if (dynamic_cast<SchItemNet *>(item) == nullptr) {
    EditTextSessionCmd *cmd = new EditTextSessionCmd(item, before, after);
    cmd->setText(QObject::tr("Invert OverBar"));
    undoStack->push(cmd);
    return;
  }

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Invert OverBar"));

  EditTextSessionCmd *edit =
      new EditTextSessionCmd(item, before, after, gesture);

  // Applied FIRST, so the connectivity passes read the new name.
  edit->redo();

  SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), gesture);
  undoStack->push(gesture);
}

int SchViewInteract::reAnchorAllNets() {
  if (view->scene() == nullptr || undoStack == nullptr) return 0;

  // Floating content is not in the document -- see onCut().
  if (isPlacing()) return 0;

  // Every TOP-LEVEL net. updtNetAnchors() treats what it is given as
  // "touched", so passing all of them is exactly "re-anchor everything",
  // with no second copy of the rules.
  QList<QGraphicsItem *> nets;
  for (QGraphicsItem *item : view->scene()->items()) {
    if (item->parentItem() != nullptr) continue;
    if (dynamic_cast<SchItemNet *>(item) != nullptr) nets.append(item);
  }

  if (nets.isEmpty()) return 0;

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Re-Anchor Nets"));

  const int changes = SchConnect::updtNetAnchors(view->scene(), gesture, nets);

  // Nothing changed: no empty step on the undo stack.
  if (changes == 0) {
    delete gesture;
    return 0;
  }

  // updtNetAnchors() only RECORDS its changes; the push applies them.
  undoStack->push(gesture);
  return changes;
}

bool SchViewInteract::followsPointer() const {
  if (controller == nullptr) return false;

  // Selecting text in the inline editor stays inside the editor.
  if (controller->activity() == InteractController::Activity::TextEdit)
    return false;

  if (dragGesture != nullptr)
    return dragGesture->kind() != InteractGesture::Kind::TextSelect;

  // Pressed, not yet a drag: if it becomes one, it starts where shown.
  if (leftButtonDown) return true;

  return controller->currentActivity()->followsPointer();
}

void SchViewInteract::cancelForFocusLoss() {
  if (isPanning) {
    endPan();
    if (controller != nullptr) controller->currentActivity()->restoreCursor();
  }

  // Put back, selection as it was -- as a right-click during the drag.
  cancelActiveDrag();
  leftButtonDown = false;

  if (controller == nullptr) return;

  endLiveMode(false);
}

void SchViewInteract::endLiveMode(bool commitText) {
  if (controller == nullptr || gestureActive()) return;

  const InteractController::Activity kind = controller->activity();
  if (kind == InteractController::Activity::Tool ||
      kind == InteractController::Activity::Placing ||
      kind == InteractController::Activity::PinPlace ||
      kind == InteractController::Activity::AttrPlace) {
    controller->stop();
    return;
  }

  if (!commitText) return;
  if (const std::shared_ptr<TextEditActivity> edit = textEditing())
    edit->commit();
}

bool SchViewInteract::ownsTurnKeys() const {
  if (controller == nullptr) return false;
  if (controller->placing() != nullptr) return true;

  const std::shared_ptr<ToolActivity> armed = controller->toolActivity();
  return armed != nullptr && armed->armed() == SchTool::BusTap;
}

bool SchViewInteract::cancelActiveDrag() {
  if (dragGesture == nullptr) return false;

  // Canceled while still in flight, as it always was -- updtSelHandles()
  // leaves the handles alone meanwhile -- and forgotten after.
  const std::shared_ptr<InteractGesture> ending = dragGesture;
  ending->cancel();
  if (dragGesture == ending) dragGesture.reset();

  leftButtonDown = false;
  view->viewport()->unsetCursor();

  // The canceled gesture may have moved the element the handles belong
  // to, and canceling changes no selection, so nothing else would put
  // them back where they belong.
  updtSelHandles();

  return true;
}

void SchViewInteract::startGesture(
    const std::shared_ptr<InteractGesture> &next) {
  dragGesture = next;
  if (next != nullptr) next->begin();
}

bool SchViewInteract::textEditHasSel() const {
  return editor() != nullptr && editor()->hasSelectedText();
}

QString SchViewInteract::textEditSelText() const {
  return (editor() != nullptr) ? editor()->selectedText() : QString();
}

bool SchViewInteract::textEditCut() {
  SchEditText *edit = editor();
  if (edit == nullptr) return false;
  edit->cutToClipboard();
  notifyEditStateChanged();
  return true;
}

bool SchViewInteract::textEditCopy() {
  SchEditText *edit = editor();
  if (edit == nullptr) return false;
  edit->copyToClipboard();
  notifyEditStateChanged();
  return true;
}

bool SchViewInteract::textEditPaste() {
  SchEditText *edit = editor();
  if (edit == nullptr) return false;
  edit->pasteFromClipboard();
  notifyEditStateChanged();
  return true;
}

bool SchViewInteract::textEditCanUndo() const {
  return editor() != nullptr && editor()->canUndoEdit();
}

bool SchViewInteract::textEditCanRedo() const {
  return editor() != nullptr && editor()->canRedoEdit();
}

bool SchViewInteract::textEditUndo() {
  SchEditText *edit = editor();
  if (edit == nullptr) return false;
  edit->undoEdit();
  notifyEditStateChanged();
  return true;
}

bool SchViewInteract::textEditRedo() {
  SchEditText *edit = editor();
  if (edit == nullptr) return false;
  edit->redoEdit();
  notifyEditStateChanged();
  return true;
}

SchEditAnchor *SchViewInteract::anchorAt(const QPointF &scenePos) const {
  if (view->scene() == nullptr) return nullptr;

  // itemAt() with the view transform is what makes this work for
  // decorations at all: they're ItemIgnoresTransformations items, so
  // their hit area is device pixels, and only the device transform
  // resolves that to a scene position correctly.
  return dynamic_cast<SchEditAnchor *>(
      view->scene()->itemAt(scenePos, view->transform()));
}

// ---------------------------------------------------------------------------
// Wheel zoom
// ---------------------------------------------------------------------------

// See the header.
Point SchViewInteract::mapAboutCenter2(const Point &p, const Point &center2,
                                       int m11, int m12, int m21, int m22) {
  const int dx2 = 2 * p.x - center2.x;
  const int dy2 = 2 * p.y - center2.y;

  const int x2 = center2.x + m11 * dx2 + m12 * dy2;
  const int y2 = center2.y + m21 * dx2 + m22 * dy2;

  return Point(static_cast<int>(std::lround(x2 / 2.0)),
               static_cast<int>(std::lround(y2 / 2.0)));
}

// MEASURED 2026-11-04 against QSpice (CoilEditTest.qsch, thirteen coils:
// codes 0-3 and 8-11, all four corner orders, wide and tall boxes; Ctrl+R
// and Ctrl+M on each):
//
//   - A TURN is not rigid. The box's center turns about the pivot, but
//     the corners are rewritten: with d = p2 - p1, a wide box gets
//     (-d.y, -d.x) and a tall one (d.y, d.x) -- the two differ only in
//     which end is p1, which does not change the drawing. A rigid turn
//     gives (-d.y, d.x), and with the code change below the coil would
//     draw wound the other way. A square box takes the tall form, as
//     the drawing's own tie-break does. A clockwise turn is taken to
//     write the same corners (unmeasured; the rewrite is its own
//     inverse).
//   - A MIRROR maps both corners, as for anything else.
//   - Either way the rotate code changes too -- boxCodeAfterXform().
//
// Where QSpice turns about is not copied: it varied from coil to coil
// (the cursor, it seems). The editor's own pivot is kept.
void SchViewInteract::coilAfterXform(Xform xform, const Point &center2, int m11,
                                     int m12, int m21, int m22, Point &p1,
                                     Point &p2, int &code) {
  const bool turn = (xform == Xform::RotateCcw || xform == Xform::RotateCw);

  if (!turn) {
    p1   = mapAboutCenter2(p1, center2, m11, m12, m21, m22);
    p2   = mapAboutCenter2(p2, center2, m11, m12, m21, m22);
    code = boxCodeAfterXform(xform, code);
    return;
  }

  // The center, DOUBLED so a box with an odd extent keeps it exactly, and
  // turned about the pivot.
  const int cx2 = p1.x + p2.x - center2.x;
  const int cy2 = p1.y + p2.y - center2.y;
  const int nx2 = center2.x + m11 * cx2 + m12 * cy2;
  const int ny2 = center2.y + m21 * cx2 + m22 * cy2;

  const int  dx   = p2.x - p1.x;
  const int  dy   = p2.y - p1.y;
  const bool tall = std::abs(dy) >= std::abs(dx);
  const int  ndx  = tall ? dy : -dy;
  const int  ndy  = tall ? dx : -dx;

  p1   = Point(static_cast<int>(std::lround((nx2 - ndx) / 2.0)),
               static_cast<int>(std::lround((ny2 - ndy) / 2.0)));
  p2   = Point(p1.x + ndx, p1.y + ndy);
  code = boxCodeAfterXform(xform, code);
}

// See the header. A vertical mirror is taken as a horizontal one plus a
// half turn (unmeasured).
int SchViewInteract::boxCodeAfterXform(Xform xform, int code) {
  if (xform == Xform::RotateCcw) return SchBoxFrame::codeAfterTurn(code, true);
  if (xform == Xform::RotateCw) return SchBoxFrame::codeAfterTurn(code, false);

  const int mirrored = SchBoxFrame::codeAfterMirror(code);
  if (xform == Xform::MirrorX) return mirrored;

  return SchBoxFrame::codeAfterTurn(SchBoxFrame::codeAfterTurn(mirrored, true),
                                    true);
}

// See the header.
QList<Point> SchViewInteract::controlPointsAfterXform(const SchItemBase *item,
                                                      Xform              xform,
                                                      const Point &center2,
                                                      int m11, int m12, int m21,
                                                      int m22) {
  const QList<Point> ctrl = item->controlPoints();
  const bool mirror = (xform == Xform::MirrorX || xform == Xform::MirrorY);

  QList<Point> out;
  for (int i = 0; i < ctrl.size(); ++i) {
    const int from = mirror ? item->controlPointAfterMirror(i) : i;
    out.append(mapAboutCenter2(ctrl[from], center2, m11, m12, m21, m22));
  }

  return out;
}

void SchViewInteract::invertCaseOf(SchItemBase *item) {
  if (item == nullptr || undoStack == nullptr) return;

  const SchTextSession before = captureTextSession(item);
  if (!before.captured) return;

  // Never inside a locked prefix -- a Programmable Attribute's "NAME=".
  SchTextSession after = before;
  after.info.text =
      SchEditText::invertCase(before.info.text, before.info.lockedPrefix,
                              static_cast<int>(before.info.text.size()));

  if (after.info.text == before.info.text) return; // no letters

  EditTextSessionCmd *cmd = new EditTextSessionCmd(item, before, after);
  cmd->setText(QObject::tr("Invert Case"));
  undoStack->push(cmd);
}

void SchViewInteract::deleteParts() {
  const std::shared_ptr<PartsFocus> parts = partsFocus();
  if (parts == nullptr) return;

  QList<SchItemPin *> pins;
  for (const SelPart &part : parts->parts())
    if (part.kind == SelPart::Kind::Pin)
      if (SchItemPin *pin = dynamic_cast<SchItemPin *>(part.item))
        pins.append(pin);

  if (pins.isEmpty() || undoStack == nullptr) {
    QApplication::beep();
    return;
  }

  releaseFocus();

  QUndoCommand *gesture =
      new QUndoCommand((pins.size() == 1) ? QObject::tr("Delete Port")
                                          : QObject::tr("Delete Ports"));
  for (SchItemPin *pin : pins) new RemovePinCmd(pin, gesture);
  undoStack->push(gesture);
}

void SchViewInteract::showPartsMenu(const QPoint &globalPos) {
  const std::shared_ptr<PartsFocus> parts = partsFocus();
  if (parts == nullptr) return;

  // The elements behind the parts, each once: a pin and its label are
  // one pin.
  QList<SchItemBase *> items;
  int                  pinCount = 0;
  for (const SelPart &part : parts->parts()) {
    if (part.item == nullptr) continue;
    if (part.kind == SelPart::Kind::Pin) ++pinCount;
    if (!items.contains(part.item)) items.append(part.item);
  }

  QMenu    menu(view);
  PropMenu props(items, propTarget(nullptr, false));
  props.addFontSize(menu, toolicons::fontSizeIcon());
  props.addTextColor(menu, toolicons::textColorIcon());

  // The DLL block ports among them: direction and data type for all at
  // once. Acts as it is chosen.
  QList<SchItemPin *> pins;
  for (SchItemBase *item : items)
    if (SchItemPin *pin = dynamic_cast<SchItemPin *>(item)) pins.append(pin);
  PortTypeMenu::add(menu, pins, undoStack);

  // Cut and Copy are left out: parts make sense only inside their
  // component. Delete removes the PINS among them.
  QAction *deleteAct = nullptr;
  if (pinCount > 0) {
    menu.addSeparator();
    deleteAct = menu.addAction(QIcon::fromTheme(QStringLiteral("edit-delete")),
                               (pinCount == 1) ? QObject::tr("&Delete Port")
                                               : QObject::tr("&Delete Ports"));
  }

  QAction *chosen = menu.exec(globalPos);
  if (chosen == nullptr || props.owns(chosen)) return;

  if (chosen == deleteAct) deleteParts();
}

PropMenu::Target SchViewInteract::propTarget(SchItemBase *item, bool editing) {
  PropMenu::Target target;
  target.parent    = view;
  target.undoStack = undoStack;
  if (!editing || item == nullptr) return target;

  // While EDITING the change goes straight onto the element (the whole
  // session commits as one undo step, so a command would split it), and
  // the open editor -- which keeps its own font and color -- is told, or
  // the element behind would change while the text being typed did not.
  target.liveFontSize = [this](double size) {
    SchEditText *edit = editor();
    if (edit != nullptr) edit->setFontPixelSize(fontPixelSize(size));
  };
  target.liveColor = [this, item]() {
    SchEditText *edit = editor();
    if (edit != nullptr) edit->setColor(item->textEditInfo().color);
  };
  return target;
}

// ---------------------------------------------------------------------------
// Net labels by name
// ---------------------------------------------------------------------------
//
// Net names are compared IGNORING CASE -- the netlist lowercases them, so
// "Out" and "OUT" are one net -- but never rewritten to a case of our
// choosing: a name keeps the spelling the user gave it. What these keep
// is SAMENESS: labels that are one net by name are given one spelling,
// so they read alike on the schematic and in the file. Overbar markers
// are part of the name and are not letters, so Q and barred Q stay
// different nets.

bool SchViewInteract::sameNetName(const QString &a, const QString &b) {
  return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0;
}

void SchViewInteract::renameNetLabels(const QString &oldName,
                                      const QString &newName, SchItemNet *skip,
                                      QUndoCommand *gesture) {
  if (view->scene() == nullptr) return;

  for (QGraphicsItem *item : view->scene()->items()) {
    SchItemNet *net = dynamic_cast<SchItemNet *>(item);
    if (net == nullptr || net == skip || net->isGroundSymbol()) continue;

    const SchTextSession before = captureTextSession(net);
    if (!before.captured || !sameNetName(before.info.text, oldName)) continue;
    if (before.info.text == newName) continue;

    SchTextSession after = before;
    after.info.text      = newName;

    // Applied at once, as every net rename is, so the connectivity pass
    // the caller runs next reads the new names.
    EditTextSessionCmd *cmd =
        new EditTextSessionCmd(net, before, after, gesture);
    cmd->redo();
  }
}

void SchViewInteract::invertNetCase(SchItemNet *net) {
  if (net == nullptr || undoStack == nullptr || net->isGroundSymbol()) return;

  const QString oldName = net->textEditInfo().text;
  const QString newName =
      SchEditText::invertCase(oldName, 0, static_cast<int>(oldName.size()));
  if (newName == oldName) return; // no letters

  // EVERY label of the name, the clicked one included, takes the clicked
  // one's new spelling -- so labels that differed in case come out alike
  // rather than each flipped on its own.
  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Invert Case"));
  renameNetLabels(oldName, newName, nullptr, gesture);

  if (gesture->childCount() == 0) {
    delete gesture;
    return;
  }

  // The wires follow their labels, in the same step.
  SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), gesture);
  undoStack->push(gesture);
}

void SchViewInteract::updtAllWithSameName(SchItemNet *net) {
  const std::shared_ptr<TextEditActivity> edit = textEditing();
  if (net == nullptr || edit == nullptr || edit->element() != net ||
      edit->editor() == nullptr || undoStack == nullptr) {
    return;
  }

  // The label's name BEFORE the edit: the record is untouched until the
  // edit commits.
  const QString oldName = net->textEditInfo().text;

  // ...and after it, as commit() will store it -- empty text becomes
  // "???" there.
  QString newName = edit->editor()->editedInfo().text;
  if (newName.trimmed().isEmpty()) newName = QStringLiteral("???");

  // Nothing renamed: an ordinary commit, which records whatever else the
  // session changed.
  if (newName == oldName) {
    edit->commit();
    return;
  }

  // ONE undo step: this label's edit, as Enter commits it, then every
  // other label that had its old name -- ignoring case -- and the wires.
  undoStack->beginMacro(QObject::tr("Update All with Same Name"));

  edit->commit();

  QUndoCommand *gesture =
      new QUndoCommand(QObject::tr("Update All with Same Name"));
  renameNetLabels(oldName, newName, net, gesture);

  if (gesture->childCount() > 0) {
    SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), gesture);
    undoStack->push(gesture);
  } else {
    delete gesture;
  }

  undoStack->endMacro();
}

// ---------------------------------------------------------------------------
// Hierarchical block pins
// ---------------------------------------------------------------------------

SchItemPin *SchViewInteract::blockPinAt(const QPointF &scenePos,
                                        bool          *onLabel) const {
  if (onLabel != nullptr) *onLabel = false;

  QGraphicsScene *scene = view->scene();
  if (scene == nullptr) return nullptr;

  const double radius = pickRadiusScene();
  const QRectF probe(scenePos.x() - radius, scenePos.y() - radius, radius * 2.0,
                     radius * 2.0);

  // The nearest pin POINT within the pick radius wins; failing that, a
  // pin whose LABEL is under the cursor.
  SchItemPin *best    = nullptr;
  double      bestSq  = radius * radius;
  SchItemPin *byLabel = nullptr;

  for (QGraphicsItem *item : scene->items(probe)) {
    SchItemPin *pin = dynamic_cast<SchItemPin *>(item);
    if (pin == nullptr || pin->isInternal()) continue;

    // A BLOCK's pins only. An ordinary symbol's pins are fixed.
    const SchItemComp *comp = dynamic_cast<SchItemComp *>(pin->parentItem());
    if (comp == nullptr || !blockpin::isPortBlock(comp->node())) continue;

    const Point   pt  = pin->getPosition();
    const QPointF at  = pin->mapToScene(QPointF(pt.x, pt.y));
    const double  dx  = at.x() - scenePos.x();
    const double  dy  = at.y() - scenePos.y();
    const double  dSq = dx * dx + dy * dy;

    if (dSq <= bestSq) {
      bestSq = dSq;
      best   = pin;
      continue;
    }

    if (byLabel != nullptr) continue;

    const QRectF label = pin->labelRect();
    if (!label.isNull() && pin->mapRectToScene(label).contains(scenePos))
      byLabel = pin;
  }

  if (best != nullptr) return best;
  if (onLabel != nullptr) *onLabel = (byLabel != nullptr);
  return byLabel;
}

bool SchViewInteract::partAt(const QPointF &scenePos, SelPart &part) const {
  bool onLabel = false;
  if (SchItemPin *pin = blockPinAt(scenePos, &onLabel)) {
    part.kind = onLabel ? SelPart::Kind::PinLabel : SelPart::Kind::Pin;
    part.item = pin;
    return true;
  }

  if (SchItemText *text = attrTextAt(scenePos)) {
    part.kind = SelPart::Kind::Attr;
    part.item = text;
    return true;
  }

  return false;
}

QList<SelPart> SchViewInteract::currentParts() const {
  if (const std::shared_ptr<PartsFocus> parts = partsFocus())
    return parts->parts();

  // A lone active label is a selected part too.
  if (SchItemText *text = activeLabel())
    return {SelPart{SelPart::Kind::Attr, text}};

  return {};
}

void SchViewInteract::selectParts(const QList<SelPart> &parts) {
  // Whatever had the focus is let go, and the element selection cleared:
  // parts are selected on their own.
  releaseFocus();
  if (parts.isEmpty()) return;

  exitLiveEdit(/*commitText=*/true);
  if (view->scene() != nullptr) view->scene()->clearSelection();

  focus = std::make_shared<PartsFocus>(*this, parts);

  // The clear above told listeners BEFORE the parts were selected; tell
  // them again, so the Symbol Properties pane shows their component.
  notifyEditStateChanged();
}

void SchViewInteract::modifyParts(const QList<SelPart> &changes,
                                  SelOperation          operation) {
  if (changes.isEmpty()) return;

  // Parts are never selected WITH whole elements...
  if (view->scene() != nullptr && !view->scene()->selectedItems().isEmpty()) {
    QApplication::beep();
    return;
  }

  // ...nor with another component's.
  QList<SelPart> parts = currentParts();
  if (!parts.isEmpty() &&
      parts.first().item->parentItem() != changes.first().item->parentItem()) {
    QApplication::beep();
    return;
  }

  // The same rules as the focus applies -- a pin takes its label in.
  for (const SelPart &part : changes) {
    if (operation == SelOperation::Remove) {
      parts.removeAll(part);
      continue;
    }

    if (parts.contains(part)) continue;

    const bool pinIn = parts.contains(SelPart{SelPart::Kind::Pin, part.item});
    if (part.kind == SelPart::Kind::Pin)
      parts.removeAll(SelPart{SelPart::Kind::PinLabel, part.item});
    if (!(part.kind == SelPart::Kind::PinLabel && pinIn)) parts.append(part);
  }

  if (parts.isEmpty()) {
    releaseFocus();
    return;
  }

  selectParts(parts);
}

void SchViewInteract::beginPinLabelEdit(SchItemPin *pin) {
  if (pin == nullptr || view->scene() == nullptr || controller == nullptr)
    return;

  // Whatever had the focus goes, as for any other editor.
  releaseFocus();
  exitLiveEdit(/*commitText=*/true);

  controller->starting(InteractController::Activity::TextEdit);
  controller->enter(TextEditActivity::openOnLabel(*this, pin));
  notifyEditStateChanged();
}

void SchViewInteract::showPinOrder(SchItemPin *pin) {
  if (pin == nullptr || pin->node() == nullptr || undoStack == nullptr) return;

  const NodePtr symNode = pin->node()->parent();
  if (symNode == nullptr) return;

  // The pins in record order -- the port order -- and which is this one.
  QList<NodePtr> pins;
  QStringList    labels;
  int            current = -1;

  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::PIN) continue;

    const ItemPinPtr rec = std::static_pointer_cast<ItemPin>(child->item());
    QString label = sch::core::decodeQSpiceString(rec->pinLabel.getValue());

    // The overbar markers would read as stray characters here.
    label = sch::render::stripOverbarMarkers(label);
    if (label.trimmed().isEmpty()) label = QObject::tr("(unnamed)");

    if (child == pin->node()) current = static_cast<int>(pins.size());
    labels.append(label);
    pins.append(child);
  }

  QList<int> order;
  if (!PinOrderDlg::edit(view, QObject::tr("Pin Order"),
                         QObject::tr("The block's ports, first to last. Drag "
                                     "a port, or use Move Up and Move Down."),
                         labels, QStringList(), current, order))
    return;

  QList<NodePtr> reordered;
  for (const int index : order) reordered.append(pins.value(index));

  undoStack->push(new ReorderPinsCmd(symNode, reordered));
}

bool SchViewInteract::beginAddPort(SchItemBase *block) {
  if (view->scene() == nullptr || controller == nullptr) return false;
  if (dynamic_cast<SchItemComp *>(block) == nullptr) return false;
  if (!blockpin::isPortBlock(block->node())) return false;
  if (blockpin::blockBox(block).isNull()) return false;

  exitLiveEdit();
  releaseFocus();

  controller->starting(InteractController::Activity::PinPlace);
  controller->enter(std::make_shared<PinPlaceActivity>(*this, block));
  return true;
}

bool SchViewInteract::beginAddAttribute(SchItemBase *comp) {
  if (view->scene() == nullptr || controller == nullptr) return false;
  if (dynamic_cast<SchItemComp *>(comp) == nullptr) return false;
  if (comp->node() == nullptr || comp->node()->findFirstOf(QPI::SYM) == nullptr)
    return false;

  exitLiveEdit();
  releaseFocus();

  controller->starting(InteractController::Activity::AttrPlace);
  controller->enter(std::make_shared<AttrPlaceActivity>(*this, comp));
  return true;
}

Point SchViewInteract::newPortPoint(const QGraphicsItem *block,
                                    const QPointF       &scenePos) const {
  if (block == nullptr) return Point(0, 0);

  const QRectF  box   = blockpin::blockBox(block);
  const QPointF local = block->mapFromScene(scenePos);

  // Snapped to the pin grid, then held to the box: a new port starts on
  // its block (a drag may then take it out).
  constexpr double kPinGrid = 100.0;
  const double     x =
      qBound(box.left(), qRound(local.x() / kPinGrid) * kPinGrid, box.right());
  const double y =
      qBound(box.top(), qRound(local.y() / kPinGrid) * kPinGrid, box.bottom());

  return Point(static_cast<int>(std::lround(x)),
               static_cast<int>(std::lround(y)));
}

bool SchViewInteract::addPortAt(QGraphicsItem *block, const Point &at) {
  SchItemBase *owner = dynamic_cast<SchItemBase *>(block);
  if (owner == nullptr || owner->node() == nullptr || undoStack == nullptr)
    return false;

  const NodePtr symNode = owner->node()->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return false;

  // Not on a pin already there: two ports on one point would short them.
  // (Add Port's own marker has no record: it is not one of them.)
  for (QGraphicsItem *child : block->childItems()) {
    const SchItemPin *other = dynamic_cast<const SchItemPin *>(child);
    if (other == nullptr || other->node() == nullptr) continue;

    const Point p = other->getPosition();
    if (p.x == at.x && p.y == at.y) return false;
  }

  // Pin# -- the 0-based record number it gets: it goes last. A name
  // another pin already has is allowed (Robert): renaming is the user's.
  int pinCount = 0;
  for (const NodePtr &child : symNode->children())
    if (child->getEnumID() == QPI::PIN) ++pinCount;
  const QString name = QStringLiteral("Pin%1").arg(pinCount);

  // QSpice's own form for a block's port: the point, the label's offset
  // and alignment from the edge, font 0.681, no data type, black, no
  // lookup. A DLL block's port starts as Input, float(64 bit double)
  // (Robert) -- QSpice leaves both unset.
  const QRectF box    = blockpin::blockBox(block);
  const int    align  = blockpin::newPinAlign(box, at);
  const Point  offset = blockpin::newPinOffset(box, at);
  const int    info   = DllBlock::isDllBlock(owner->node())
                            ? PortTypeMenu::withPortType(0, ArgPinInfo::TYPE_INPORT,
                                                         ArgPinInfo::DATA_FLOAT)
                            : 0;

  ItemPinPtr        rec = ItemPin::makePtr();
  const std::string args =
      QStringLiteral("(%1,%2) (%3,%4) 0.681 %5 %6 0x0 -1 \"%7\"")
          .arg(at.x)
          .arg(at.y)
          .arg(offset.x)
          .arg(offset.y)
          .arg(align)
          .arg(info)
          .arg(name)
          .toStdString();
  if (!rec->parseItem(args)) return false;

  SchItemPin *pin = new SchItemPin(rec, block);
  pin->setNode(TreeNode::make(rec));

  // ONE step: the block's bounds told before and after, so a stale
  // bounds entry never outlives the change in either direction.
  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Add Port"));
  new BlockGeometryCmd(owner, gesture);
  new AddPinCmd(pin, symNode, gesture);
  new BlockGeometryCmd(owner, gesture);

  // It may have landed on a wire's end.
  SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), gesture);
  undoStack->push(gesture);
  return true;
}

bool SchViewInteract::addAttributeAt(QGraphicsItem *comp, const Point &at) {
  SchItemBase *owner = dynamic_cast<SchItemBase *>(comp);
  if (owner == nullptr || owner->node() == nullptr || undoStack == nullptr)
    return false;

  const NodePtr symNode = owner->node()->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return false;

  // Size and alignment from the LAST VISIBLE attribute record -- a hidden
  // one may sit anywhere -- and Attr#, the 0-based record number it gets:
  // it goes after the others.
  double fontSize  = 0.681; // QSpice's, for a symbol with none to copy
  int    alignH    = sch::core::kAlignHWest;
  int    alignV    = sch::core::kAlignVCenter;
  int    textCount = 0;

  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;
    ++textCount;

    const ItemTextPtr rec = std::static_pointer_cast<ItemText>(child->item());
    if (rec->textFlags.isHidden()) continue;
    const int h = rec->rotateAlign.getAlignH();
    const int v = rec->rotateAlign.getAlignV();

    fontSize = rec->fontSize.getValue();
    alignH   = h;
    alignV   = v;
  }

  ItemTextPtr rec = ItemText::makePtr();
  rec->fontSize.setValue(static_cast<float>(fontSize));
  rec->rotateAlign.setAlignH(static_cast<unsigned char>(alignH));
  rec->rotateAlign.setAlignV(static_cast<unsigned char>(alignV));
  rec->textColor.setValue(0x01000000); // the element type's default
  rec->text.setValue(QStringLiteral("\"Attr%1\"").arg(textCount).toStdString());

  // A Directive (the comment flag clear), upright, black.
  SchItemText *item = new SchItemText(rec, comp);
  item->setNode(TreeNode::make(rec));

  // The component's box takes in its texts: told before one moves.
  owner->displayChanged();
  item->moveTo(at);

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Add Attribute"));
  new AddChildCmd(item, symNode, QObject::tr("Add Attribute"), gesture);
  undoStack->push(gesture);
  return true;
}

void SchViewInteract::confirmHidePinLabel() {
  // Asked AFTER the click that chose the center has been handled: a
  // modal dialog inside the mouse press would take the release, and the
  // view would be left thinking the button is still down.
  QTimer::singleShot(0, view, [this]() {
    // Still that editor, on a pin? (The view could have moved on.)
    if (editor() == nullptr ||
        dynamic_cast<SchItemPin *>(editedElement()) == nullptr)
      return;

    if (askHidePinLabel) {
      QMessageBox box(QMessageBox::Question, QObject::tr("Hide Pin Label"),
                      QObject::tr("Centering the anchor hides this pin's "
                                  "label.\n\nContinue?"),
                      QMessageBox::Yes | QMessageBox::No, view);
      box.setDefaultButton(QMessageBox::No);

      QCheckBox *dontAsk = new QCheckBox(QObject::tr("Don't ask again"));
      box.setCheckBox(dontAsk);

      if (box.exec() != QMessageBox::Yes) return;
      if (dontAsk->isChecked()) askHidePinLabel = false;
    }

    // The dialog's own event loop could have ended the edit.
    SchEditText *edit = editor();
    if (edit == nullptr) return;

    edit->acceptCenterAnchor();
    notifyEditStateChanged();
  });
}

void SchViewInteract::showPinMenu(SchItemPin *pin, const QPoint &globalPos) {
  if (pin == nullptr || undoStack == nullptr) return;

  // While its label is being EDITED, the menu acts on the text; the
  // entries that act on the pin itself are left out, as in QSpice.
  SchEditText *edit    = editor();
  const bool   editing = (edit != nullptr) && (editedElement() == pin);

  // A symbol's own pin is an ELEMENT, already selected by the click that
  // brought this menu.
  const bool symPin = (pin->parentItem() == nullptr);

  // Otherwise the PIN is selected first, as a click would select it, so
  // the Symbol Properties pane shows it.
  if (!editing && !symPin) {
    const std::shared_ptr<PartsFocus> parts = partsFocus();
    if (parts == nullptr ||
        !parts->contains(SelPart{SelPart::Kind::PinLabel, pin}))
      selectBlockPin(pin);
  }

  QMenu menu(view);

  QAction *orderAct   = nullptr;
  QAction *editAct    = nullptr;
  QAction *deleteAct  = nullptr;
  QAction *overbarAct = nullptr;
  QAction *caseAct    = nullptr;

  QAction *cutAct   = nullptr;
  QAction *copyAct  = nullptr;
  QAction *pasteAct = nullptr;
  QAction *undoAct  = nullptr;
  QAction *redoAct  = nullptr;

  QList<QAction *> orientActs;

  if (!editing) {
    // The block's whole pin order, in a dialog.
    orderAct = menu.addAction(QObject::tr("Pin &Order..."));

    editAct = menu.addAction(QObject::tr("&Edit Pin Label"));
  }

  overbarAct =
      menu.addAction(toolicons::overbarIcon(), QObject::tr("Invert &OverBar"));

  // While editing in Raw mode, shown but disabled -- see
  // showTextElementMenu().
  if (editing) overbarAct->setEnabled(edit->editsOverbars());

  // The selected characters while editing, else the whole label.
  caseAct =
      menu.addAction(toolicons::invertCaseIcon(), QObject::tr("Invert &Case"));

  // The label's Font Size (the label list, as for attributes and net
  // labels) and Text Color -- selected or while EDITING.
  PropMenu props({pin}, propTarget(pin, editing));
  props.addFontSize(menu, toolicons::fontSizeIcon());
  props.addTextColor(menu, toolicons::textColorIcon());

  // A DLL block's port: its direction and data type, in one choice. Acts
  // as it is chosen.
  if (!editing) PortTypeMenu::add(menu, {pin}, undoStack);

  // The LABEL's orientation: its rotation turns it about its anchor, and
  // the pin's point stays where it is.
  {
    const int current = (pin->orientCode() >> 4) & 0xF;

    QMenu        *orientMenu = menu.addMenu(QObject::tr("O&rientation"));
    QActionGroup *group      = new QActionGroup(orientMenu);
    group->setExclusive(true);

    const QList<QPair<QString, int>> choices = {
        {QObject::tr("&Normal"), 0},
        {QObject::tr("Rotated -&90°"), 6},
        {QObject::tr("Rotated &90°"), 2},
        {QObject::tr("&Upside Down"), 4},
    };

    for (const QPair<QString, int> &choice : choices) {
      QAction *act = orientMenu->addAction(choice.first);
      act->setCheckable(true);
      act->setChecked(current == choice.second);
      act->setData(choice.second);
      group->addAction(act);
      orientActs.append(act);
    }
  }

  if (!editing) {
    menu.addSeparator();
    deleteAct = menu.addAction(symPin ? QObject::tr("&Delete Pin")
                                      : QObject::tr("&Delete Port"));
  }

  // The editor's own clipboard and undo, as on any text being edited.
  if (editing) {
    menu.addSeparator();

    const bool hasSel   = textEditHasSel();
    const bool canPaste = (QGuiApplication::clipboard() != nullptr) &&
                          !QGuiApplication::clipboard()->text().isEmpty();

    cutAct = menu.addAction(QObject::tr("Cu&t"));
    cutAct->setShortcut(QKeySequence::Cut);
    cutAct->setEnabled(hasSel);

    copyAct = menu.addAction(QObject::tr("&Copy"));
    copyAct->setShortcut(QKeySequence::Copy);
    copyAct->setEnabled(hasSel);

    pasteAct = menu.addAction(QObject::tr("&Paste"));
    pasteAct->setShortcut(QKeySequence::Paste);
    pasteAct->setEnabled(canPaste);

    undoAct = menu.addAction(QObject::tr("&Undo"));
    undoAct->setShortcut(QKeySequence::Undo);
    undoAct->setEnabled(textEditCanUndo());

    redoAct = menu.addAction(QObject::tr("&Redo"));
    redoAct->setShortcut(QKeySequence::Redo);
    redoAct->setEnabled(textEditCanRedo());
  }

  QAction *chosen = menu.exec(globalPos);
  if (chosen == nullptr) return;

  if (chosen == editAct) {
    beginPinLabelEdit(pin);
    return;
  }

  if (chosen == orderAct) {
    showPinOrder(pin);
    return;
  }

  if (chosen == overbarAct) {
    if (!editing) {
      invertOverbarsOf(pin);
      return;
    }

    if (edit->invertOverbarsInSel()) notifyEditStateChanged();
    return;
  }

  if (chosen == caseAct) {
    if (!editing) {
      invertCaseOf(pin);
      return;
    }

    if (edit->invertCaseInSel()) notifyEditStateChanged();
    return;
  }

  // Font Size and Text Color acted as they were chosen.
  if (props.owns(chosen)) return;

  if (orientActs.contains(chosen)) {
    const int rot     = chosen->data().toInt();
    const int oldCode = pin->orientCode();
    if (rot == ((oldCode >> 4) & 0xF)) return;

    // The rotation only; the alignment stays.
    const int newCode = (rot << 4) | (oldCode & 0xF);

    // While editing, straight onto the pin: the session commits it with
    // the text as one step, and Escape puts it back.
    if (editing) {
      pin->setOrientCode(newCode);
      return;
    }

    undoStack->push(new SetOrientCmd(pin, oldCode, newCode));
    return;
  }

  if (chosen == deleteAct) {
    releaseFocus(); // the pin's highlight goes with it
    if (symPin && view->scene() != nullptr) view->scene()->clearSelection();

    RemovePinCmd *cmd = new RemovePinCmd(pin);
    if (symPin) cmd->setText(QObject::tr("Delete Pin"));
    undoStack->push(cmd);
    return;
  }

  if (chosen == cutAct) textEditCut();
  else if (chosen == copyAct) textEditCopy();
  else if (chosen == pasteAct) textEditPaste();
  else if (chosen == undoAct) textEditUndo();
  else if (chosen == redoAct) textEditRedo();
}

bool SchViewInteract::showTextElementMenu(const QPoint &globalPos) {
  if (view->scene() == nullptr || undoStack == nullptr) return false;

  // --- Subject and kind -------------------------------------------------
  //
  // Three kinds of editable text, each with its own menu in QSpice, and
  // each with a different menu again while being EDITED:
  //
  //   DIRECTIVE  a top-level text element (or comment)
  //   ATTRIBUTE  a text element belonging to a symbol
  //   NET LABEL  a net name
  //
  // The editing variants drop the "Edit ..." entry -- you are
  // already in it -- and gain the clipboard and undo block, because
  // while editing those act on the TEXT rather than on the schematic.
  SchEditText *edit    = editor();
  const bool   editing = (edit != nullptr);

  SchItemBase *subject = nullptr;

  if (editing) subject = editedElement();
  else if (labelFocus() != nullptr) subject = activeLabel();
  else {
    const QList<QGraphicsItem *> sel = view->scene()->selectedItems();
    if (sel.size() == 1) subject = dynamic_cast<SchItemBase *>(sel.first());
  }

  if (subject == nullptr) return false;

  // A block pin's label, being edited: the pin menu, in its editing
  // form.
  if (SchItemPin *pin = dynamic_cast<SchItemPin *>(subject)) {
    showPinMenu(pin, globalPos);
    return true;
  }

  SchItemText *text = dynamic_cast<SchItemText *>(subject);
  SchItemNet  *net  = dynamic_cast<SchItemNet *>(subject);

  if (text == nullptr && net == nullptr) return false;

  const bool isAttribute = (text != nullptr) && (text->parentItem() != nullptr);
  const bool isNet       = (net != nullptr);

  QMenu menu(view);

  // --- Entries ----------------------------------------------------------
  //
  // Declared up front and compared by pointer after exec(), which keeps
  // the menu's SHAPE readable in one place instead of scattering the
  // handling through lambdas.
  QAction *editAct    = nullptr;
  QAction *overbarAct = nullptr;
  QAction *caseAct    = nullptr;
  QAction *commentAct = nullptr;
  QAction *stdValAct  = nullptr;
  QAction *hiliteAct  = nullptr;
  QAction *portAct    = nullptr;
  QAction *descAct    = nullptr;
  QAction *updtAllAct = nullptr;
  QAction *helpAct    = nullptr;

  QAction *cutAct   = nullptr;
  QAction *copyAct  = nullptr;
  QAction *pasteAct = nullptr;
  QAction *undoAct  = nullptr;
  QAction *redoAct  = nullptr;

  QList<QAction *> orientActs;

  const auto addIcon = [](const char *name) {
    return QIcon::fromTheme(QString::fromLatin1(name));
  };

  // A net label leads with its own net-wide operations.
  if (isNet && !editing) {
    hiliteAct = menu.addAction(addIcon("edit-select-all"),
                               QObject::tr("&Highlight Net"));
    hiliteAct->setCheckable(true);
    hiliteAct->setChecked(isNetHighlighted(net));
    editAct =
        menu.addAction(addIcon("edit-rename"), QObject::tr("&Edit Net Name"));
  } else if (!editing) {
    editAct = menu.addAction(addIcon("edit-rename"),
                             isAttribute ? QObject::tr("&Edit Attribute")
                                         : QObject::tr("&Edit Text"));
  }

  // A GROUND: its name is never drawn -- the symbol is -- so neither
  // overbar nor case has anything visible to change.
  const SchItemNet *asNet    = dynamic_cast<const SchItemNet *>(subject);
  const bool        isGround = (asNet != nullptr) && asNet->isGroundSymbol();

  // Overbar and case, on every kind, editing or not. Not editing, the
  // whole text is inverted as one undo step.
  //
  // Both go further than QSpice: it offers Invert OverBar on an
  // ATTRIBUTE only while editing, and gives NET LABELS no case entry at
  // all -- here a net label's case changes every label of that name.
  // See invertNetCase().
  overbarAct =
      menu.addAction(toolicons::overbarIcon(), QObject::tr("Invert &OverBar"));

  // While editing in Raw mode the markers are ordinary characters, typed
  // and deleted as such: the entry is shown but disabled, so it is plain
  // that it exists but does not apply. Not editing, it always applies.
  if (overbarAct != nullptr && editing)
    overbarAct->setEnabled(edit != nullptr && edit->editsOverbars());

  if (!isGround)
    caseAct = menu.addAction(toolicons::invertCaseIcon(),
                             QObject::tr("Invert &Case"));

  // A net label's port flag sits here, between the overbar and the font.
  // Not on a GROUND: a ground is already global, and a ground drawn as
  // a boxed label would be neither one thing nor the other.
  //
  // Disabled rather than hidden, so the entry does not appear and vanish
  // as the selection moves between a label and a ground.
  if (isNet) {
    const SchItemNet *net    = dynamic_cast<const SchItemNet *>(subject);
    const bool        ground = (net != nullptr) && net->isGroundSymbol();

    portAct = menu.addAction(QObject::tr("&Port"));
    portAct->setCheckable(true);
    portAct->setEnabled(!ground);

    if (net != nullptr) portAct->setChecked(net->isPort() && !ground);
  }

  // --- Font size --------------------------------------------------------
  //
  // QSpice's lists, by kind: the label list for attributes and net
  // labels, the text list for directives and comments. Disabled on a
  // GROUND: its name is never drawn. See PropMenu and FontSizeMenu.
  PropMenu props({subject}, propTarget(subject, editing));
  props.addFontSize(menu, toolicons::fontSizeIcon());

  // --- Orientation ------------------------------------------------------
  //
  // Not offered for a NET LABEL: its alignment is derived from what it
  // connects to rather than chosen, which is why QSpice leaves it out
  // too.
  if (!isNet && text != nullptr) {
    const int current = (text->orientCode() >> 4) & 0xF;

    QMenu *orientMenu = menu.addMenu(addIcon("object-rotate-left"),
                                     QObject::tr("&Orientation"));

    struct Option {
      const char *label;
      int         rot;
    };

    static const Option kOrthogonal[] = {
        {"&Normal", 0}, {"+&90", 2}, {"-9&0", 6}, {"&Upside Down", 4}};

    QActionGroup *group = new QActionGroup(orientMenu);
    group->setExclusive(true);

    for (const Option &opt : kOrthogonal) {
      QAction *act = orientMenu->addAction(QObject::tr(opt.label));
      act->setCheckable(true);
      act->setChecked(current == opt.rot);
      act->setData(opt.rot);
      group->addAction(act);
      orientActs.append(act);
    }

    // The diagonals appear only while EDITING, as in QSpice. When one of
    // them is active none of the four above is checked, which is why the
    // checks come from the stored code rather than a remembered choice.
    if (editing) {
      QMenu *sub = orientMenu->addMenu(QObject::tr("45-degree Increments"));

      static const Option kDiagonal[] = {
          {"+&45", 1}, {"-4&5", 7}, {"+&135", 3}, {"-1&35", 5}};

      QActionGroup *subGroup = new QActionGroup(sub);
      subGroup->setExclusive(true);

      for (const Option &opt : kDiagonal) {
        QAction *act = sub->addAction(QObject::tr(opt.label));
        act->setCheckable(true);
        act->setChecked(current == opt.rot);
        act->setData(opt.rot);
        subGroup->addAction(act);
        orientActs.append(act);
      }
    }
  }

  // A SYMBOL's text, or a component's attribute on a schematic: its
  // place in the record order -- which makes it the refdes (0), a file
  // name (1, on a DLL or hierarchical symbol) or an attribute -- in the
  // Attribute Order dialog (showTextOrder()).
  QAction *orderAct = nullptr;
  if (!editing && text != nullptr && text->node() != nullptr &&
      text->node()->parent() != nullptr &&
      text->node()->parent()->getEnumID() == QPI::SYM &&
      (isAttribute || (symbolDoc && text->parentItem() == nullptr)))
    orderAct = menu.addAction(QObject::tr("Attribute Or&der..."));

  // Text Color -- not on a net label, which has none.
  props.addTextColor(menu, toolicons::textColorIcon());

  // The comment flag -- checked from the record, so it always shows the
  // element's real state, and clicking it does exactly what ";" does.
  // Offered on an attribute without editing too.
  if (!isNet && text != nullptr) {
    commentAct = menu.addAction(addIcon("draw-donut"),
                                isAttribute ? QObject::tr("Co&mment")
                                            : QObject::tr("Co&mment"));
    commentAct->setCheckable(true);
    commentAct->setChecked(text->isComment());
  }

  // Associated Pin -- on a symbol's own text too, though QSpice offers it
  // on graphics only: for testing, and marked so (Robert, 2026-11-19).
  QAction *assocPinAct = nullptr;
  if (symbolDoc && !editing && text != nullptr &&
      text->parentItem() == nullptr && text->node() != nullptr)
    assocPinAct = menu.addAction(QObject::tr("Associated &Pin (DBG)..."));

  // Kind-specific tail entries.
  //
  // Standard Value: on the VALUE attribute of a resistor, capacitor or
  // inductor, and no other text -- see StdValueDlg.
  SchItemBase *valueOwner = nullptr;
  if (isAttribute && !editing) {
    SchItemBase      *owner = dynamic_cast<SchItemBase *>(text->parentItem());
    StdValueDlg::Kind kind  = StdValueDlg::Kind::Resistor;

    if (owner != nullptr && StdValueDlg::kindOf(owner->node(), kind) &&
        text->node() != nullptr &&
        StdValueDlg::valueNode(owner->node()) == text->node())
      valueOwner = owner;
  }

  if (valueOwner != nullptr)
    stdValAct =
        menu.addAction(addIcon("bookmarks"), QObject::tr("&Standard Value"));

  // Selection Guide: on the VALUE attribute of a component QSpice has a
  // part catalog for -- see SelGuideDlg.
  SchItemBase *guideOwner = nullptr;
  if (isAttribute && !editing) {
    SchItemBase *owner = dynamic_cast<SchItemBase *>(text->parentItem());
    if (owner != nullptr && text->node() != nullptr &&
        StdValueDlg::valueNode(owner->node()) == text->node() &&
        SelGuideDlg::available(owner))
      guideOwner = owner;
  }

  QAction *guideAct = nullptr;
  if (guideOwner != nullptr)
    guideAct = menu.addAction(QObject::tr("Selection &Guide"));

  // Not on a GROUND: its description is never drawn, so offering to
  // type one would be offering to type into a void.
  if (isNet && !editing && !isGround)
    descAct = menu.addAction(QObject::tr("Edit &Description..."));

  if (isNet && editing)
    updtAllAct = menu.addAction(QObject::tr("&Update All with Same Name"));

  // --- Clipboard and undo, while EDITING only ---------------------------
  //
  // These act on the TEXT, not on the schematic, which is why they
  // appear only here -- and why each is enabled from the editor's own
  // state rather than the document's.
  if (editing) {
    menu.addSeparator();

    const bool hasSel   = textEditHasSel();
    const bool canPaste = (QGuiApplication::clipboard() != nullptr) &&
                          !QGuiApplication::clipboard()->text().isEmpty();

    cutAct = menu.addAction(addIcon("edit-cut"), QObject::tr("Cu&t"));
    cutAct->setShortcut(QKeySequence::Cut);
    cutAct->setEnabled(hasSel);

    copyAct = menu.addAction(addIcon("edit-copy"), QObject::tr("&Copy"));
    copyAct->setShortcut(QKeySequence::Copy);
    copyAct->setEnabled(hasSel);

    pasteAct = menu.addAction(addIcon("edit-paste"), QObject::tr("&Paste"));
    pasteAct->setShortcut(QKeySequence::Paste);
    pasteAct->setEnabled(canPaste);

    undoAct = menu.addAction(addIcon("edit-undo"), QObject::tr("&Undo"));
    undoAct->setShortcut(QKeySequence::Undo);
    undoAct->setEnabled(textEditCanUndo());

    redoAct = menu.addAction(addIcon("edit-redo"), QObject::tr("&Redo"));
    redoAct->setShortcut(QKeySequence::Redo);
    redoAct->setEnabled(textEditCanRedo());

    // QSpice's help searched for the selection, as QSpice does: Only
    // with something selected.
    menu.addSeparator();
    helpAct = menu.addAction(addIcon("help-contents"),
                             QObject::tr("Search QSpice &Help"));
    helpAct->setEnabled(hasSel);
  }

  // --- Dispatch ---------------------------------------------------------
  QAction *chosen = menu.exec(globalPos);
  if (chosen == nullptr) return true; // dismissed; the click is still spent

  if (chosen == editAct) {
    if (!editing) {
      selectAttrText(nullptr);
      enterLiveEdit(subject);
    }
    return true;
  }

  if (chosen == overbarAct) {
    // EDITING: the selected characters, in the editor's own history.
    // Nothing selected does nothing.
    if (editing) {
      if (edit != nullptr && edit->invertOverbarsInSel())
        notifyEditStateChanged();
      return true;
    }

    // Not editing: every character, as one undo step.
    invertOverbarsOf(subject);
    return true;
  }

  if (chosen == caseAct) {
    // As Invert OverBar: the selection while editing, else every letter.
    if (editing) {
      if (edit != nullptr && edit->invertCaseInSel()) notifyEditStateChanged();
      return true;
    }

    if (net != nullptr) invertNetCase(net);
    else invertCaseOf(subject);
    return true;
  }

  if (chosen == updtAllAct && net != nullptr) {
    updtAllWithSameName(net);
    return true;
  }

  if (chosen == orderAct && orderAct != nullptr) {
    showTextOrder(text->node()->parent(), text->node());
    return true;
  }

  if (chosen == assocPinAct && assocPinAct != nullptr) {
    int pin = -1;
    if (SymPinAssocDlg::chooseFor(view, text->node(), pin))
      undoStack->push(new SymPinNdxCmd(text->node(), text, pin));
    return true;
  }

  if (chosen == commentAct && text != nullptr) {
    // While EDITING, applied straight to the element: the whole session
    // commits as one undo step, so a command here would split it.
    // The editor's text takes the new color at once -- comment or
    // directive -- rather than when the edit ends (Robert, 2026-11-20).
    if (editing) {
      text->setComment(!text->isComment());
      if (edit != nullptr) edit->setColor(text->textEditInfo().color);
      return true;
    }

    undoStack->push(
        new SetCommentCmd(text, text->isComment(), !text->isComment()));
    return true;
  }

  // Font Size and Text Color acted as they were chosen.
  if (props.owns(chosen)) return true;

  if (orientActs.contains(chosen) && text != nullptr) {
    const int rot     = chosen->data().toInt();
    const int oldCode = text->orientCode();

    if (rot == ((oldCode >> 4) & 0xF)) return true;

    // Rotation changes the rotation ONLY -- alignment and anchor
    // coordinate both stay put.
    const int newCode = (rot << 4) | (oldCode & 0xF);

    if (editing) {
      // Direct, as above -- and unlike before, now genuinely undoable:
      // the session snapshot carries the orientation, so this commits
      // with the edit and Escape puts it back.
      text->setOrientCode(newCode);
      return true;
    }

    undoStack->push(new SetOrientCmd(text, oldCode, newCode));
    return true;
  }

  if (chosen == portAct) {
    if (SchItemNet *net = dynamic_cast<SchItemNet *>(subject))
      undoStack->push(new SetNetPortCmd(net, net->isPort(), !net->isPort()));

    return true;
  }

  if (chosen == descAct) {
    if (SchItemNet *net = dynamic_cast<SchItemNet *>(subject)) {
      // A DIALOG, not an edit on the schematic: the description has no
      // anchor, alignment or font of its own, so there is nothing to
      // place -- only text to type. Offered while not already editing,
      // as QSpice has it.
      const QString before = net->netDesc();

      QString after;
      if (SchNetDescDlg::edit(view, before, after) && after != before)
        undoStack->push(new SetNetDescCmd(net, before, after));
    }

    return true;
  }

  if (chosen != nullptr && chosen == guideAct) {
    // The schematic's folder is searched first; unsaved, it has none.
    const QString path =
        static_cast<sch::render::SchViewBase *>(view)->filePath();
    SelGuideDlg::choosePart(view, undoStack, guideOwner,
                            path.isEmpty() ? QString()
                                           : QFileInfo(path).absolutePath());
    return true;
  }

  if (chosen != nullptr && chosen == stdValAct) {
    StdValueDlg::editValue(view, undoStack, valueOwner);
    return true;
  }

  if (chosen == cutAct) {
    textEditCut();
    return true;
  }
  if (chosen == copyAct) {
    textEditCopy();
    return true;
  }
  if (chosen == pasteAct) {
    textEditPaste();
    return true;
  }
  if (chosen == undoAct) {
    textEditUndo();
    return true;
  }
  if (chosen == redoAct) {
    textEditRedo();
    return true;
  }

  // Everything else is declared but not built yet. Reported rather than
  // ignored, so a dead entry cannot be mistaken for a broken one.
  if (chosen == hiliteAct) {
    highlightNet(net, hiliteAct->isChecked());
    return true;
  }

  if (chosen == helpAct) {
    // A long selection is cut short: A search is for a word or two.
    constexpr qsizetype kMaxQuery = 200;
    SchHelp::search(view, textEditSelText().simplified().left(kMaxQuery));
  }

  return true;
}

void SchViewInteract::rotateSel(bool ccw) {
  transformSel(ccw ? Xform::RotateCcw : Xform::RotateCw);
}

void SchViewInteract::mirrorSel(bool aboutHorizontalAxis) {
  transformSel(aboutHorizontalAxis ? Xform::MirrorY : Xform::MirrorX);
}

namespace {

// The «symbol» name of a placed component, which is what ties it back to
// its library row.
//
// Not the refdes: that is text record 0 and the user renames it freely.
// Not the description: also editable. The symbol name is neither, and
// is unique across the whole built-in library -- 53 components in 21
// files, checked.
QString symbolNameOfComp(const NodePtr &compNode) {
  if (compNode == nullptr) return QString();

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  const ItemSymPtr sym = std::static_pointer_cast<ItemSym>(symNode->item());
  if (sym == nullptr) return QString();

  return sch::core::decodeQSpiceString(sym->text.getValue()).trimmed();
}

// The TEXT records of a component's symbol, in record order.
QList<NodePtr> symbolTexts(const NodePtr &compNode) {
  QList<NodePtr> out;
  if (compNode == nullptr) return out;

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return out;

  for (const NodePtr &child : symNode->children())
    if (child->getEnumID() == QPI::TEXT) out.append(child);

  return out;
}

} // namespace

QGraphicsItem *SchViewInteract::buildVariant(SchItemBase *item, int newCode,
                                             const Point &newPos) {
  if (item == nullptr) return nullptr;

  const NodePtr oldNode = item->node();
  if (oldNode == nullptr || oldNode->getEnumID() != QPI::COMP) return nullptr;

  // The library's own drawing for this rotation, if it has one. QSpice
  // places a rotated symbol's labels from knowledge of its built-ins --
  // there is no rule to derive -- so the rotated forms are AUTHORED in
  // the library file and swapped in whole.
  // Rotation only: the mirror bit belongs to the instance, and the
  // library has no mirrored columns. A mirrored component therefore
  // takes its rotation's drawing and keeps the mirror on top.
  const NodePtr variant =
      SchBuiltIns::variantFor(symbolNameOfComp(oldNode), newCode & 0x7);

  if (variant == nullptr) return nullptr; // rotate the ordinary way

  const NodePtr clone = SchClpbrd::cloneSubtree(variant);
  if (clone == nullptr) return nullptr;

  const ItemCmpPtr comp = std::static_pointer_cast<ItemCmp>(clone->item());
  if (comp == nullptr) return nullptr;

  // Where it was, and what it is becoming. The variant carries its own
  // rotation code, but the MIRROR bit belongs to the instance -- there
  // are no mirrored columns.
  comp->pt1.setValue(newPos);
  comp->rotate.setValue(newCode);

  // The user's own text comes ACROSS, by record order: the refdes they
  // renamed, the value they set. The variant supplies only where those
  // labels sit and which way up they read.
  const QList<NodePtr> oldTexts = symbolTexts(oldNode);
  const QList<NodePtr> newTexts = symbolTexts(clone);

  for (int i = 0; i < oldTexts.size() && i < newTexts.size(); ++i) {
    const ItemTextPtr from =
        std::static_pointer_cast<ItemText>(oldTexts[i]->item());
    const ItemTextPtr to =
        std::static_pointer_cast<ItemText>(newTexts[i]->item());

    if (from == nullptr || to == nullptr) continue;

    to->text.setValue(from->text.getValue());
  }

  if (oldTexts.size() != newTexts.size())
    qWarning("Variant for \"%s\" has %d text records, the placed component "
             "has %d -- some labels were not carried over",
             qPrintable(symbolNameOfComp(oldNode)),
             static_cast<int>(newTexts.size()),
             static_cast<int>(oldTexts.size()));

  ItemTree wrapper;
  wrapper.setRoot(ItemBase::makeItem(QPI::SCH));

  const NodePtr wrapRoot = wrapper.root();
  if (wrapRoot == nullptr) return nullptr;

  wrapRoot->addLast(clone);

  const QList<QGraphicsItem *> built =
      SchTreeBuilder::buildTopLevelItems(wrapper);

  if (built.isEmpty()) return nullptr;

  // Returned once `wrapper` is gone, so the new item's record is
  // PARENTLESS -- whoever adds it decides where it goes. (While the
  // wrapper lived, an Add command made here took the wrapper's root as
  // the record's home, not the document.)
  return built.first();
}

bool SchViewInteract::swapToVariant(SchItemBase *item, int newCode,
                                    const Point  &newPos,
                                    QUndoCommand *gesture) {
  if (item == nullptr || view->scene() == nullptr) return false;

  QGraphicsItem *replacement = buildVariant(item, newCode, newPos);
  if (replacement == nullptr) return false; // rotate the ordinary way

  const QList<QGraphicsItem *> built{replacement};

  // Out with the old, in with the new -- both inside the gesture, so
  // the swap is ONE undo step along with everything else the transform
  // did.
  new AddRemElemsCmd(view->scene(), {item}, AddRemElemsCmd::Mode::Remove,
                     nullptr, gesture);
  view->scene()->removeItem(item);

  new AddRemElemsCmd(view->scene(), built, AddRemElemsCmd::Mode::Add, treeRoot,
                     gesture);

  for (QGraphicsItem *newItem : built) {
    if (newItem->scene() == nullptr) view->scene()->addItem(newItem);

    // The replacement stays selected, so a second rotation acts on it
    // rather than on nothing.
    newItem->setSelected(true);
  }

  return true;
}

void SchViewInteract::setComponentOrient(SchItemBase *item, int newCode) {
  if (item == nullptr || undoStack == nullptr) return;

  const int code = item->orientCode();
  if (code < 0 || code == newCode) return;

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Orientation"));

  // An ABSOLUTE orientation, unlike transformSel()'s relative turns --
  // the menu offers "Rotated 180", not "turn a quarter". The position
  // does not move: setting an orientation from the menu rotates the
  // symbol in place, where a selection turn also carries it round the
  // selection's center.
  if (!swapToVariant(item, newCode, item->getPosition(), gesture))
    new SetOrientCmd(item, code, newCode, gesture);

  undoStack->push(gesture);

  // The pins moved, so connectivity follows -- as its own undo step, as
  // after a turn of the selection. (This ran with NO command, so its
  // splits and merges were neither undoable nor, once the passes began
  // applying to the tree as well as the scene, owned by anything.)
  QUndoCommand *after = new QUndoCommand(QObject::tr("Connect"));
  SchConnect::normalizeConnectivity(view->scene(), treeRoot, after);

  if (after->childCount() > 0) undoStack->push(after);
  else delete after;

  updtSelHandles();
}

// See the header.
bool SchViewInteract::pivot2Of(const QList<QGraphicsItem *> &items,
                               Point                        &center2) {
  // The pivot.
  //
  // A SINGLE element turns about its OWN ANCHOR, so its position does
  // not change at all and the operation is an exact involution --
  // mirror twice and nothing has moved, rotate four times and
  // everything is back.
  //
  // Pivoting a single element about its bounding-box center instead,
  // which is what this did at first, DRIFTS. Mirroring moves the anchor
  // about that center, but the element still hangs off its anchor the
  // same way, so the new box is not the mirror of the old one and its
  // center has moved. The next mirror pivots somewhere else again, and
  // repeated Ctrl+M walks the element across the schematic.
  //
  // Several elements turn about the center of their combined bounds,
  // which is stable for the opposite reason: mirroring the whole group
  // about a point leaves the group's bounds centered on that same point,
  // so the next operation finds the same pivot.
  //
  // Held DOUBLED (center2), so a graphic's pivot can sit on a half unit.
  if (items.size() == 1) {
    const SchItemBase *schItem =
        dynamic_cast<const SchItemBase *>(items.first());
    if (schItem == nullptr) return false;

    // An element defined by control points -- a wire, a line, a box, an
    // arc -- has no anchor, and turns about the TOP-LEFT corner of the
    // box its control points span, as QSpice does.
    //
    // It used to turn about its MIDPOINT, which puts a quarter-turned
    // wire off the electrical grid whenever its length is an odd
    // multiple of 100: a wire from (0,0) to (100,0) pivots on (50,0) and
    // ends at (50,-50)-(50,50). A corner of the box is always one of the
    // control-point coordinates, so it is on whatever grid they are on,
    // and a quarter turn about it keeps them there.
    //
    // "Top" is the LARGER y: the model is Y-up (see Rect), and the view
    // flips it so that this is the visual top, as in QSpice.
    //
    // A GRAPHIC (anything not electrical: line, rect, ellipse, coil,
    // zigzag, arc, triangle) turns about the CENTER of that box instead.
    // REVIEW LATER: the corner pivot moves to a different corner after
    // every turn, so repeated Ctrl+R walked a graphic across the sheet --
    // worst on an odd-rotation-code shape, whose stored corners are not
    // corners of anything drawn. The center is the same box's center
    // after any quarter turn or mirror, so the operation is an exact
    // involution and nothing walks. Graphics need no electrical grid, so
    // a pivot on a half unit (a span of odd extent) is acceptable -- the
    // corners land on the 50 grid for a 100-grid shape. What QSpice does
    // here is not yet measured.
    const QList<Point> ctrl = schItem->controlPoints();
    if (ctrl.size() >= 2) {
      Rect span(ctrl[0], ctrl[0]);
      for (const Point &p : ctrl) span = span.merge(p);

      if (schItem->isElectrical()) center2 = Point(span.left * 2, span.top * 2);
      else center2 = Point(span.left + span.right, span.top + span.bottom);
    } else {
      const Point pos = schItem->getPosition();
      center2         = Point(pos.x * 2, pos.y * 2);
    }
  } else {
    QRectF bounds;
    for (QGraphicsItem *item : items) {
      const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
      if (schItem == nullptr) continue;

      const QRectF r = item->mapRectToScene(schItem->bodyRect());
      bounds         = bounds.isNull() ? r : bounds.united(r);
    }

    if (bounds.isNull()) return false;

    // Snapped to the electrical grid: every rotated position is
    // measured from it, so an off-grid pivot would put every electrical
    // coordinate off-grid and none of them would connect afterwards.
    const int grid = sch::core::kElectricalGrid;
    center2 =
        Point(static_cast<int>(qRound(bounds.center().x() / grid) * grid) * 2,
              static_cast<int>(qRound(bounds.center().y() / grid) * grid) * 2);
  }

  return true;
}

void SchViewInteract::transformSel(Xform xform) {
  if (view->scene() == nullptr || undoStack == nullptr) return;

  // With the tap tool armed, Ctrl+R and Ctrl+M turn the floating tap.
  if (controller != nullptr)
    if (const std::shared_ptr<ToolActivity> armed =
            controller->toolActivity()) {
      armed->turn(xform);
      return;
    }

  // Content still being placed turns by its own path: it is not in the
  // document, so there is nothing to record -- see
  // PlacingActivity::transform().
  if (controller != nullptr)
    if (const std::shared_ptr<PlacingActivity> placing =
            controller->placing()) {
      placing->transform(xform);
      return;
    }

  QList<QGraphicsItem *> sel = view->scene()->selectedItems();

  // An element opened for editing by double-click is not SELECTED, so
  // Ctrl+R did nothing while its handles were on screen -- the thing
  // the user was plainly working on was invisible to this.
  if (sel.isEmpty() && liveEditTarget() != nullptr)
    sel.append(liveEditTarget());

  if (sel.isEmpty()) return;

  // A SINGLE tap turns in 45-degree steps about one of its ends. In a
  // group it turns with the group -- see the loop below.
  if (sel.size() == 1)
    if (SchItemTap *tap = dynamic_cast<SchItemTap *>(sel.first())) {
      transformTap(tap, xform);
      return;
    }

  // A GROUP keeps its pivot from one turn to the next.
  //
  // Its pivot is the center of its bounds, snapped to the grid, and
  // neither half of that survives a turn: the bounds of a turned group
  // need not be the turned bounds (a built-in swapped for its rotated
  // drawing has labels and body placed afresh), and the snap moves the
  // pivot off the true center by up to half a grid step. Each turn then
  // pivoted somewhere slightly different, and repeated Ctrl+R walked the
  // group across the sheet. Turning about ONE point, four quarter turns
  // are exactly the identity.
  //
  // "The same group" is: nothing has been edited since our own turn
  // (the undo index is where we left it) and the selection is what we
  // left selected.
  const QSet<QGraphicsItem *> selSet(sel.begin(), sel.end());
  const bool                  sticky = sel.size() > 1 && lastXformValid &&
                      undoStack->index() == lastXformUndoIndex &&
                      selSet == lastXformSel;

  Point center2 = lastXformPivot2;
  if (!sticky && !pivot2Of(sel, center2)) return;

  // The 2x2 for positions. Quarter turns and mirrors only, so all
  // entries are 0 or +/-1 and every coordinate stays exactly on grid.
  int m11 = 1, m12 = 0, m21 = 0, m22 = 1;
  switch (xform) {
  case Xform::RotateCcw:
    m11 = 0;
    m12 = -1;
    m21 = 1;
    m22 = 0;
    break;
  case Xform::RotateCw:
    m11 = 0;
    m12 = 1;
    m21 = -1;
    m22 = 0;
    break;
  case Xform::MirrorX:
    m11 = -1;
    m12 = 0;
    m21 = 0;
    m22 = 1;
    break;
  case Xform::MirrorY:
    m11 = 1;
    m12 = 0;
    m21 = 0;
    m22 = -1;
    break;
  }

  QUndoCommand *gesture =
      new QUndoCommand((xform == Xform::RotateCcw || xform == Xform::RotateCw)
                           ? QObject::tr("Rotate")
                           : QObject::tr("Mirror"));

  QList<QGraphicsItem *> moved;
  QList<QPointF>         oldPos;
  QList<QPointF>         newPos;

  for (QGraphicsItem *item : sel) {
    SchItemBase *schItem = dynamic_cast<SchItemBase *>(item);
    if (schItem == nullptr) continue;

    // A TAP in a group has both ends mapped, like a wire: a quarter turn
    // or a mirror of a valid tap is a valid tap, still on the grid.
    if (SchItemTap *tap = dynamic_cast<SchItemTap *>(item)) {
      for (int i = 0; i < 2; ++i) {
        const Point from = tap->end(i);
        const Point to   = mapAboutCenter2(from, center2, m11, m12, m21, m22);
        if (to.x == from.x && to.y == from.y) continue;
        new EditControlPointCmd(tap, i, from, to, gesture);
      }
      continue;
    }

    // A COIL turns QSpice's way: corners rewritten and its rotate code
    // changed -- see coilAfterXform().
    if (SchItemCoil *coil = dynamic_cast<SchItemCoil *>(item)) {
      const QList<Point> ctrl = coil->controlPoints();
      if (ctrl.size() != 2) continue;

      Point     p1      = ctrl[0];
      Point     p2      = ctrl[1];
      const int code    = coil->orientCode();
      int       newCode = code;
      coilAfterXform(xform, center2, m11, m12, m21, m22, p1, p2, newCode);

      if (p1.x != ctrl[0].x || p1.y != ctrl[0].y)
        new EditControlPointCmd(coil, 0, ctrl[0], p1, gesture);
      if (p2.x != ctrl[1].x || p2.y != ctrl[1].y)
        new EditControlPointCmd(coil, 1, ctrl[1], p2, gesture);
      if (newCode != code) new SetOrientCmd(coil, code, newCode, gesture);
      continue;
    }

    // A wire has no stored rotation: it turns by having each endpoint
    // mapped, which is also what keeps it attached to whatever sits at
    // those endpoints -- they move to the same places everything else
    // in the selection does.
    //
    // A box shape -- rect, ellipse, zigzag, four-point arc -- turns its
    // corners the same rigid way, and its rotate code changes as well,
    // as QSpice's does (MEASURED 2026-11-04, ShapeEditTest.qsch). An arc
    // mirrored has its ends swapped too.
    const QList<Point> ctrl = schItem->controlPoints();
    if (!ctrl.isEmpty()) {
      const QList<Point> after =
          controlPointsAfterXform(schItem, xform, center2, m11, m12, m21, m22);
      for (int i = 0; i < ctrl.size(); ++i) {
        const Point to = after[i];
        if (to.x == ctrl[i].x && to.y == ctrl[i].y) continue;
        new EditControlPointCmd(schItem, i, ctrl[i], to, gesture);
      }

      const int code = schItem->orientCode();
      if (code < 0) continue;

      const int newCode = boxCodeAfterXform(xform, code);
      if (newCode != code) new SetOrientCmd(schItem, code, newCode, gesture);
      continue;
    }

    // Everything else moves as a whole...
    const Point from = schItem->getPosition();
    const Point to   = mapAboutCenter2(from, center2, m11, m12, m21, m22);

    // A BUILT-IN component with a drawing of its own for the new
    // rotation is REPLACED by it, rather than turned.
    //
    // QSpice's rotated symbols have their labels placed by hand -- a
    // rotated resistor's refdes sits above the body, not beside it --
    // and rotating a symbol QSpice does not know leaves every record
    // untouched, so there is no rule to copy. The library supplies the
    // rotated drawings instead, and this swaps one in whole: position
    // and the user's label text carry over, everything else comes from
    // the library.
    //
    // Handles the move and the orientation itself, so the ordinary
    // paths below are skipped.
    if (schItem->orientCode() >= 0) {
      int variantCode = schItem->orientCode();
      switch (xform) {
      case Xform::RotateCcw:
        variantCode = schItem->orientAfterTurn(true);
        break;
      case Xform::RotateCw:
        variantCode = schItem->orientAfterTurn(false);
        break;
      case Xform::MirrorX:
      case Xform::MirrorY:
        variantCode = schItem->orientAfterMirror();
        break;
      }

      if (swapToVariant(schItem, variantCode, to, gesture)) continue;
    }

    if (to.x != from.x || to.y != from.y) {
      moved.append(item);
      oldPos.append(QPointF(from.x, from.y));
      newPos.append(QPointF(to.x, to.y));
    }

    // ...and, if it has an orientation of its own, turns with the
    // selection.
    //
    // The element decides what its code becomes: a component's rotation
    // and mirror bits compose one way, a text element's rotation and
    // ALIGNMENT another, and a net label has no user-settable
    // orientation at all.
    const int code = schItem->orientCode();
    if (code < 0) continue;

    int newCode = code;
    switch (xform) {
    case Xform::RotateCcw:
      newCode = schItem->orientAfterTurn(true);
      break;
    case Xform::RotateCw:
      newCode = schItem->orientAfterTurn(false);
      break;
    case Xform::MirrorX:
      newCode = schItem->orientAfterMirror();
      break;
    case Xform::MirrorY:
      // A vertical mirror is a horizontal one plus a half turn.
      newCode = schItem->orientAfterMirror();
      break;
    }

    if (newCode != code) new SetOrientCmd(schItem, code, newCode, gesture);
  }

  if (!moved.isEmpty()) new MoveItemsCmd(moved, oldPos, newPos, gesture);

  if (gesture->childCount() == 0) {
    delete gesture;
    return;
  }

  undoStack->push(gesture);

  // Wires WITHIN the selection keep their connections for free, since
  // everything moved together. Wires outside it do not follow, so the
  // usual passes run to sort out whatever the result landed on.
  QUndoCommand *after = new QUndoCommand(QObject::tr("Connect"));
  SchConnect::normalizeConnectivity(view->scene(), treeRootNode(), after);

  if (after->childCount() > 0) undoStack->push(after);
  else delete after;

  // Remembered for the next turn of the same group -- see above.
  // Compared, never dereferenced.
  const QList<QGraphicsItem *> nowSel = view->scene()->selectedItems();
  lastXformValid                      = true;
  lastXformPivot2                     = center2;
  lastXformUndoIndex                  = undoStack->index();
  lastXformSel = QSet<QGraphicsItem *>(nowSel.begin(), nowSel.end());
}

bool SchViewInteract::handleWheel(QWheelEvent *event) {
  // The zoom itself -- step, limits, pan room -- is SchViewBase's, shared
  // with the viewer. The view is always one: SchView constructs this
  // class with itself.
  static_cast<sch::render::SchViewBase *>(view)->wheelNavigate(event);
  return true;
}

void SchViewInteract::applySel(const QRectF &sceneRect, bool inclusive,
                               SelOperation operation) {
  if (view->scene() == nullptr) return;

  // Tested HERE, rather than through QGraphicsScene::items() with
  // ContainsItemShape / IntersectsItemShape.
  //
  // CONFIRMED by logging: Qt returned nothing for a band that entirely
  // enclosed a component. With band (205.9,888.8)-(1160.0,1275.5) and a
  // component whose shape mapped to scene as (496,1020)-(904,1180) --
  // contained on both axes with room to spare -- items() still did not
  // include it, and reported no hits at all. Whatever the cause inside
  // Qt's index, the geometry it was being asked about was correct.
  //
  // So the comparison is explicit: a rectangle against a rectangle,
  // which is what the rule has always been in this editor anyway --
  // exclusive means the element's bounds lie inside the band, inclusive
  // means they touch it. Predictable, debuggable, and it removes a
  // dependency on Qt's interpretation of "shape".
  //
  // AABBs, not exact shapes: for a rotated element this is its
  // axis-aligned bounding box, so an inclusive band can catch a
  // diagonal wire whose line misses the band while its box does not.
  // That is a deliberate trade for a rule the user can predict.
  QList<QGraphicsItem *> hitItems;

  for (QGraphicsItem *item : view->scene()->items()) {
    // Children travel with their parent; only whole elements select.
    if (item->parentItem() != nullptr) continue;
    if (!(item->flags() & QGraphicsItem::ItemIsSelectable)) continue;

    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem == nullptr) continue;

    QRectF rect = item->mapRectToScene(schItem->elementRect());

    // An axis-aligned element -- a horizontal wire, say -- has a rect
    // with no height, and QRectF treats that as empty: intersects()
    // returns false for it however the band is drawn, and contains()
    // likewise. Given a sliver instead, both behave.
    if (rect.width() < SchItemBase::kMinShapeSize)
      rect.adjust(-SchItemBase::kMinShapeSize / 2.0, 0.0,
                  SchItemBase::kMinShapeSize / 2.0, 0.0);
    if (rect.height() < SchItemBase::kMinShapeSize)
      rect.adjust(0.0, -SchItemBase::kMinShapeSize / 2.0, 0.0,
                  SchItemBase::kMinShapeSize / 2.0);

    const bool hit =
        inclusive ? sceneRect.intersects(rect) : sceneRect.contains(rect);

    if (hit) hitItems.append(item);
  }

  // PARTS: an ENCLOSING band that holds parts of one component and
  // nothing else whole selects those parts -- a band drawn inside a block
  // picks its pins and labels. Any other band selects whole elements, as
  // it always has. Parts and elements are never selected together: a
  // modifier band that would mix them beeps and changes nothing.
  const QList<SelPart> enclosed = (!inclusive && hitItems.isEmpty())
                                      ? partsEnclosedBy(sceneRect)
                                      : QList<SelPart>();
  const QList<SelPart> current  = currentParts();

  if (operation == SelOperation::Replace) {
    if (!enclosed.isEmpty()) {
      selectParts(enclosed);
      return;
    }

    if (!current.isEmpty()) releaseFocus();
  } else if (!enclosed.isEmpty()) {
    modifyParts(enclosed, operation);
    return;
  } else if (!current.isEmpty()) {
    if (!hitItems.isEmpty()) QApplication::beep();
    return;
  }

  if (operation == SelOperation::Replace) view->scene()->clearSelection();

  for (QGraphicsItem *item : hitItems)
    item->setSelected(operation != SelOperation::Remove);
}

namespace {
// Whether a band catches `rect`: touching it (inclusive) or enclosing it
// -- the test the band applies to elements too.
bool bandCatches(const QRectF &band, const QRectF &rect, bool inclusive) {
  return inclusive ? band.intersects(rect) : band.contains(rect);
}
} // namespace

QGraphicsItem *SchViewInteract::blockInteriorAt(const QPointF &scenePos) const {
  if (view->scene() == nullptr) return nullptr;

  for (QGraphicsItem *item : view->scene()->items(scenePos)) {
    QGraphicsItem *top = item;
    while (top->parentItem() != nullptr) top = top->parentItem();

    SchItemComp *comp = dynamic_cast<SchItemComp *>(top);
    if (comp == nullptr || comp->isSelected()) continue;
    if (!blockpin::isPortBlock(comp->node())) continue;

    const QRectF box = blockpin::blockBox(comp);
    if (!box.isNull() && box.contains(comp->mapFromScene(scenePos)))
      return comp;
  }

  return nullptr;
}

void SchViewInteract::applyPartsSel(QGraphicsItem *scope,
                                    const QRectF &sceneRect, bool inclusive,
                                    SelOperation operation) {
  if (scope == nullptr || view->scene() == nullptr) return;

  QList<SelPart> parts;
  for (QGraphicsItem *child : scope->childItems()) {
    if (SchItemText *text = dynamic_cast<SchItemText *>(child)) {
      if (text->isDisplayed() &&
          bandCatches(sceneRect, text->mapRectToScene(text->elementRect()),
                      inclusive))
        parts.append(SelPart{SelPart::Kind::Attr, text});
      continue;
    }

    SchItemPin *pin = dynamic_cast<SchItemPin *>(child);
    if (pin == nullptr || pin->isInternal()) continue;

    // A pin by its POINT -- its label comes with it; a label alone when
    // its point is not caught.
    const Point  pt    = pin->getPosition();
    const QRectF label = pin->labelRect();
    if (sceneRect.contains(pin->mapToScene(QPointF(pt.x, pt.y))))
      parts.append(SelPart{SelPart::Kind::Pin, pin});
    else if (!label.isNull() &&
             bandCatches(sceneRect, pin->mapRectToScene(label), inclusive))
      parts.append(SelPart{SelPart::Kind::PinLabel, pin});
  }

  if (operation != SelOperation::Replace) {
    modifyParts(parts, operation);
    return;
  }

  // Replace: these parts, or -- caught nothing -- nothing at all.
  if (!parts.isEmpty()) {
    selectParts(parts);
    return;
  }

  releaseFocus();
  view->scene()->clearSelection();
}

QList<SelPart> SchViewInteract::partsEnclosedBy(const QRectF &sceneRect) const {
  QList<SelPart> parts;
  if (view->scene() == nullptr) return parts;

  QGraphicsItem *owner = nullptr;

  for (QGraphicsItem *item : view->scene()->items(sceneRect)) {
    QGraphicsItem *parent = item->parentItem();
    SchItemComp   *comp   = dynamic_cast<SchItemComp *>(parent);
    if (comp == nullptr) continue;

    SelPart part;

    if (SchItemText *text = dynamic_cast<SchItemText *>(item)) {
      if (!text->isDisplayed()) continue;
      if (!sceneRect.contains(text->mapRectToScene(text->elementRect())))
        continue;
      part = SelPart{SelPart::Kind::Attr, text};
    } else if (SchItemPin *pin = dynamic_cast<SchItemPin *>(item)) {
      if (pin->isInternal() || !blockpin::isPortBlock(comp->node())) continue;

      const Point  pt    = pin->getPosition();
      const QRectF label = pin->labelRect();
      if (sceneRect.contains(pin->mapToScene(QPointF(pt.x, pt.y))))
        part = SelPart{SelPart::Kind::Pin, pin};
      else if (!label.isNull() &&
               sceneRect.contains(pin->mapRectToScene(label)))
        part = SelPart{SelPart::Kind::PinLabel, pin};
      else continue;
    } else {
      continue;
    }

    // ONE component's parts, or none.
    if (owner != nullptr && owner != parent) return {};
    owner = parent;
    parts.append(part);
  }

  return parts;
}

SchViewInteract::SelOperation
SchViewInteract::currSelOperation(Qt::KeyboardModifiers mods) const {
  const Qt::KeyboardModifiers removeMods = prefs->removeFromSelMods();
  const Qt::KeyboardModifiers addMods    = prefs->addToSelMods();

  // Checked in this order because removeMods (Alt+Shift by
  // default) is a superset of addMods (Shift by default) — if
  // both currently held modifiers satisfy addMods by coincidence
  // of bit overlap, the more specific (remove) match must win.
  if (removeMods != Qt::NoModifier && (mods & removeMods) == removeMods)
    return SelOperation::Remove;

  if (addMods != Qt::NoModifier && (mods & addMods) == addMods)
    return SelOperation::Add;

  return SelOperation::Replace;
}

// ---------------------------------------------------------------------------
// Picking
// ---------------------------------------------------------------------------

QList<SchViewInteract::PickHit>
SchViewInteract::hitsAt(const QPointF &scenePos) const {
  QList<PickHit> out;
  if (view->scene() == nullptr) return out;

  // The tolerance is in SCREEN pixels, so it is converted for the zoom
  // -- and again, below, for any element whose own transform scales (a
  // component at an odd rotation carries sqrt(2)).
  const double viewScale = std::sqrt(std::abs(view->transform().determinant()));
  if (viewScale <= 0.0) return out;
  const double tolerance = kPickTolerancePx / viewScale;

  struct Ranked {
    PickHit hit;
    int     kind  = 0;
    double  area  = 0.0;
    int     order = 0; // 0 = painted on top
  };
  QList<Ranked> ranked;

  // Broad phase: anything whose paint bounds come near. Children are
  // listed in their own right, so each is taken to its top-level
  // element, once, at the position of its topmost part.
  const QRectF probe(scenePos.x() - tolerance, scenePos.y() - tolerance,
                     tolerance * 2.0, tolerance * 2.0);
  const QList<QGraphicsItem *> transient = transientItems();
  QSet<QGraphicsItem *>        seen;
  int                          order = 0;

  for (QGraphicsItem *item :
       view->scene()->items(probe, Qt::IntersectsItemBoundingRect,
                            Qt::DescendingOrder, view->transform())) {
    QGraphicsItem *top = item->topLevelItem();
    if (seen.contains(top)) continue;
    seen.insert(top);

    if (transient.contains(top) || !top->isVisible()) continue;
    if (!(top->flags() & QGraphicsItem::ItemIsSelectable)) continue;

    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(top);
    if (schItem == nullptr) continue;

    const double itemScale =
        std::sqrt(std::abs(top->sceneTransform().determinant()));
    const double localTol =
        (itemScale > 0.0) ? tolerance / itemScale : tolerance;

    const SchItemBase::HitLevel level =
        schItem->hitLevel(top->mapFromScene(scenePos), localTol);
    if (level == SchItemBase::HitLevel::None) continue;

    const QRectF box = top->mapRectToScene(schItem->bodyRect());

    Ranked entry;
    entry.hit   = PickHit{top, level};
    entry.kind  = kindRank(top);
    entry.area  = box.width() * box.height();
    entry.order = order++;
    ranked.append(entry);
  }

  std::stable_sort(ranked.begin(), ranked.end(),
                   [](const Ranked &a, const Ranked &b) {
                     if (a.hit.level != b.hit.level)
                       return a.hit.level > b.hit.level;
                     if (a.kind != b.kind) return a.kind > b.kind;
                     if (a.area != b.area) return a.area < b.area;
                     return a.order < b.order;
                   });

  for (const Ranked &entry : ranked) out.append(entry.hit);
  return out;
}

QList<QGraphicsItem *>
SchViewInteract::clickHitsAt(const QPointF &scenePos) const {
  QList<QGraphicsItem *> out;
  for (const PickHit &hit : hitsAt(scenePos))
    if (hit.level >= SchItemBase::HitLevel::Weak) out.append(hit.item);
  return out;
}

QGraphicsItem *SchViewInteract::dragTargetOf(const QList<PickHit> &hits) {
  // Best first, so a firm hit or a symbol body on top of a selected
  // panel still wins the drag.
  for (const PickHit &hit : hits) {
    if (hit.level >= SchItemBase::HitLevel::Body) return hit.item;
    if (hit.item->isSelected()) return hit.item;
  }
  return nullptr;
}

void SchViewInteract::clickSelect(const QList<QGraphicsItem *> &hits) {
  QGraphicsScene *scene = view->scene();
  if (scene == nullptr) return;

  if (hits.isEmpty()) {
    scene->clearSelection();
    cycleItems.clear();
    cycleIndex = -1;
    return;
  }

  // Again only on the same spot, over the same elements, with the last
  // pick still the whole selection -- anything else in between starts
  // over from the best.
  const QList<QGraphicsItem *> selected = scene->selectedItems();
  const bool again = hits.size() > 1 && hits == cycleItems && cycleIndex >= 0 &&
                     cycleIndex < cycleItems.size() &&
                     (pressViewportPos - cycleViewportPos).manhattanLength() <
                         QApplication::startDragDistance() &&
                     selected.size() == 1 &&
                     selected.first() == cycleItems[cycleIndex];

  cycleIndex = again ? (cycleIndex + 1) % static_cast<int>(hits.size()) : 0;
  cycleItems = hits;
  cycleViewportPos = pressViewportPos;

  scene->clearSelection();
  hits[cycleIndex]->setSelected(true);

  if (hits.size() > 1)
    statusMsg(QObject::tr("%1 of %2: %3 -- click again for the next, "
                          "Alt+click for a list")
                  .arg(cycleIndex + 1)
                  .arg(hits.size())
                  .arg(elementLabel(hits[cycleIndex])));
}

bool SchViewInteract::showPickList(const QList<QGraphicsItem *> &hits,
                                   const QPoint                 &globalPos) {
  if (hits.isEmpty() || view->scene() == nullptr) return false;

  QMenu menu(view);
  for (int i = 0; i < hits.size(); ++i) {
    QAction *act = menu.addAction(elementLabel(hits[i]));
    act->setData(i);
    act->setCheckable(true);
    act->setChecked(hits[i]->isSelected());
  }

  QAction *chosen = menu.exec(globalPos);
  if (chosen == nullptr) return true;

  // The menu ran its own event loop: make sure the element survived it.
  // Compared as a pointer, never followed until found.
  QGraphicsItem *item = hits[chosen->data().toInt()];
  if (!view->scene()->items().contains(item)) return true;

  view->scene()->clearSelection();
  item->setSelected(true);

  // A plain click on the same spot goes on from here.
  cycleItems       = hits;
  cycleIndex       = chosen->data().toInt();
  cycleViewportPos = pressViewportPos;
  return true;
}

QString SchViewInteract::elementLabel(const QGraphicsItem *item) {
  if (dynamic_cast<const SchItemComp *>(item) != nullptr) {
    const QString refdes = sch::core::refdes::ofNode(
        static_cast<const SchItemComp *>(item)->node());
    return refdes.isEmpty() ? QObject::tr("Component")
                            : QObject::tr("Component %1").arg(refdes);
  }

  // Text: its first line, shortened.
  if (const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
      schItem != nullptr && schEditTextCtxFor(schItem->textKind()) != nullptr) {
    QString text =
        schItem->textEditInfo().text.section(QLatin1Char('\n'), 0, 0);
    if (text.size() > 24) text = text.left(23) + QChar(0x2026);

    if (dynamic_cast<const SchItemNet *>(item) != nullptr)
      return QObject::tr("Net label %1").arg(text);
    return QObject::tr("Text \"%1\"").arg(text);
  }

  if (dynamic_cast<const SchItemWire *>(item) != nullptr)
    return QObject::tr("Wire");
  if (dynamic_cast<const SchItemJunction *>(item) != nullptr)
    return QObject::tr("Junction");
  if (dynamic_cast<const SchItemTap *>(item) != nullptr)
    return QObject::tr("Bus tap");
  if (dynamic_cast<const SchItemPin *>(item) != nullptr)
    return QObject::tr("Pin");

  if (const SchItemRect *rect = dynamic_cast<const SchItemRect *>(item))
    return rect->hasImage() ? QObject::tr("Image") : QObject::tr("Rectangle");
  if (dynamic_cast<const SchItemEllipse *>(item) != nullptr)
    return QObject::tr("Ellipse");
  if (dynamic_cast<const SchItemTriangle *>(item) != nullptr)
    return QObject::tr("Triangle");
  if (dynamic_cast<const SchItemLine *>(item) != nullptr)
    return QObject::tr("Line");
  if (dynamic_cast<const SchItemArc3P *>(item) != nullptr ||
      dynamic_cast<const SchItemArc4P *>(item) != nullptr)
    return QObject::tr("Arc");
  if (dynamic_cast<const SchItemZigzag *>(item) != nullptr)
    return QObject::tr("Zigzag");
  if (dynamic_cast<const SchItemCoil *>(item) != nullptr)
    return QObject::tr("Coil");

  return QObject::tr("Element");
}

// ---------------------------------------------------------------------------
// Rubber-band cursors
// ---------------------------------------------------------------------------

QCursor SchViewInteract::rubberBandCursorFor(SelOperation operation) {
  // Built once per operation (function-local statics), not per mouse
  // move — only the cheap QCursor handle gets copied on each call.
  static const QCursor replaceCursor(Qt::CrossCursor);
  static const QCursor addCursor    = makeBadgedSelCursor(true);
  static const QCursor removeCursor = makeBadgedSelCursor(false);

  switch (operation) {
  case SelOperation::Add:
    return addCursor;
  case SelOperation::Remove:
    return removeCursor;
  case SelOperation::Replace:
  default:
    return replaceCursor;
  }
}

QCursor SchViewInteract::makeBadgedSelCursor(bool isAddBadge) {
  constexpr int kCursorSize = 24;

  QPixmap pixmap(kCursorSize, kCursorSize);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing, true);

  // Base glyph: a small dashed selection rectangle, echoing the rubber
  // band's own outline so the cursor reads as "selecting".
  QPen basePen(Qt::black, 1.5, Qt::DashLine);
  painter.setPen(basePen);
  painter.setBrush(Qt::NoBrush);
  painter.drawRect(QRectF(1.0, 1.0, 12.0, 12.0));

  // Badge: filled circle with a "+" or "-" glyph in the bottom-right
  // corner, showing whether this drag adds to or removes from the
  // current selection.
  const QColor badgeColor =
      isAddBadge ? QColor(40, 160, 70) : QColor(200, 60, 50);
  const QRectF badgeRect(11.0, 11.0, 12.0, 12.0);

  painter.setPen(QPen(Qt::white, 1.0));
  painter.setBrush(badgeColor);
  painter.drawEllipse(badgeRect);

  painter.setPen(QPen(Qt::white, 2.0));
  const QPointF center = badgeRect.center();
  painter.drawLine(QPointF(center.x() - 3.0, center.y()),
                   QPointF(center.x() + 3.0, center.y()));
  if (isAddBadge) {
    painter.drawLine(QPointF(center.x(), center.y() - 3.0),
                     QPointF(center.x(), center.y() + 3.0));
  }

  painter.end();

  return QCursor(pixmap, 0, 0);
}

QList<QGraphicsItem *> SchViewInteract::transientItems() const {
  QList<QGraphicsItem *> items;
  if (controller != nullptr) items.append(controller->activityItems());
  if (dragGesture != nullptr) items.append(dragGesture->items());
  return items;
}
