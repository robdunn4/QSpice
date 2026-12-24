#include "InteractTextEdit.h"

#include <QApplication>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QRectF>
#include <QTransform>
#include <QUndoCommand>
#include <QUndoStack>

#include <cmath>

#include <SchAlign.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemText.h>
#include <SchMicro.h>

#include "AddRemElemsCmd.h"
#include "InteractController.h"
#include "InteractGesture.h"
#include "SchConnect.h"
#include "SchEditAnchor.h"
#include "SchEditText.h"
#include "SchEditTextCtx.h"
#include "SchViewInteract.h"

using sch::render::SchItemBase;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemText;
using sch::render::SchTextEditInfo;

namespace {

// The alignment a label SHOWS: where its anchor sits on it as drawn, by
// thirds of its scene rectangle. The scene is Y-up, so the label's top on
// screen is the rectangle's bottom().
int shownAlignH(const QRectF &shown, const QPointF &anchor) {
  if (shown.width() <= 0.0) return sch::core::kAlignHCenter;
  const double at = (anchor.x() - shown.left()) / shown.width();
  if (at < 1.0 / 3.0) return sch::core::kAlignHWest; // grows right
  if (at > 2.0 / 3.0) return sch::core::kAlignHEast; // grows left
  return sch::core::kAlignHCenter;
}

int shownAlignV(const QRectF &shown, const QPointF &anchor) {
  if (shown.height() <= 0.0) return sch::core::kAlignVCenter;
  const double down = (shown.bottom() - anchor.y()) / shown.height();
  if (down < 1.0 / 3.0) return sch::core::kAlignVNorth; // hangs below
  if (down > 2.0 / 3.0) return sch::core::kAlignVSouth; // stands above
  return sch::core::kAlignVCenter;
}

} // namespace

// ---------------------------------------------------------------------------
// Opening
// ---------------------------------------------------------------------------

std::shared_ptr<TextEditActivity>
TextEditActivity::openOn(SchViewInteract &owner, SchItemBase *element) {
  QGraphicsScene *scene = owner.view->scene();
  if (element == nullptr || scene == nullptr) return nullptr;

  const SchEditTextCtx *ctx = schEditTextCtxFor(element->textKind());
  if (ctx == nullptr) return nullptr;

  std::shared_ptr<TextEditActivity> edit =
      std::make_shared<TextEditActivity>(owner);
  edit->item = element;

  const SchTextEditInfo info = element->textEditInfo();
  edit->textOrig             = info;

  // The WHOLE editable state, not just the text: orientation, size and
  // the comment flag can all change during the session, and Escape has to
  // put every one of them back.
  edit->sessionOrig = owner.captureTextSession(element);

  // The real element is hidden for the duration -- the edit box stands in
  // for it, starting at the same position and size, so nothing renders
  // twice and nothing shifts at the moment editing begins.
  element->setVisible(false);

  edit->box = new SchEditText(ctx, info);
  scene->addItem(edit->box);

  // A SPICE directive's u becomes the micro sign as it is typed -- not a
  // comment's, and not a symbol attribute's, which converts on commit.
  const SchItemText *text = dynamic_cast<const SchItemText *>(element);
  edit->box->setMicroLive(text != nullptr && !text->isComment() &&
                          !sch::core::convertsMicroOnCommit(element->node()) &&
                          element->parentItem() == nullptr &&
                          !owner.isSymbolDocument());

  // Editing starts with everything selected, so typing replaces the old
  // value outright -- what QSpice itself does.
  edit->box->selectAll();
  return edit;
}

std::shared_ptr<TextEditActivity>
TextEditActivity::openOnLabel(SchViewInteract &owner, SchItemBase *label) {
  QGraphicsScene *scene = owner.view->scene();
  if (label == nullptr || scene == nullptr) return nullptr;

  // The item's OWN context, not a hard-coded one: textKind() is both the
  // capability test and the dispatch, so asking the label keeps attribute
  // text behaving like whatever SchItemText declares rather than like a
  // SPICE directive.
  const SchEditTextCtx *ctx = schEditTextCtxFor(label->textKind());
  if (ctx == nullptr) return nullptr;

  std::shared_ptr<TextEditActivity> edit =
      std::make_shared<TextEditActivity>(owner);
  edit->item    = label;
  edit->onLabel = true;

  SchTextEditInfo info = label->textEditInfo();
  edit->textOrig       = info;

  // Edited horizontally regardless of how the symbol is rotated. QSpice
  // rotates its editor to match; this does not, deliberately -- editing
  // sideways or upside-down text is awkward to read and to click in.
  //
  // The box hangs from the label's true anchor, in scene coordinates, by
  // the alignment the label SHOWS: where its anchor sits on it as drawn
  // -- mirroring and the readability turn included, whatever the record
  // says. An upright label is covered exactly, and the box grows as the
  // label will.
  //
  // A block PIN's displayed text is its label, not the whole element --
  // which takes in the pin's marker -- and a pin whose label is not
  // drawn is edited over its marker.
  QRectF local = label->elementRect();
  if (const SchItemPin *pin = dynamic_cast<const SchItemPin *>(label))
    local = pin->labelRect().isNull() ? pin->bodyRect() : pin->labelRect();

  const QRectF  shown    = label->mapRectToScene(local);
  const Point   own      = edit->textOrig.anchor;
  const QPointF ownScene = label->mapToScene(QPointF(own.x, own.y));
  const Point   anchor(static_cast<int>(std::lround(ownScene.x())),
                       static_cast<int>(std::lround(ownScene.y())));
  info.anchor = anchor;

  // The session's STARTING state, exactly as for any element.
  //
  // CONFIRMED bug: this path once never captured it. Undoing an attribute
  // edit (a resistor's value, say) then applied an UNCAPTURED snapshot,
  // which EditTextSessionCmd refuses -- so Undo emptied the stack and
  // changed nothing. Worse, a snapshot left over from an earlier edit of a
  // DIFFERENT element would have been applied to this one, by Undo and by
  // Escape alike.
  edit->sessionOrig = owner.captureTextSession(label);

  label->setVisible(false);

  edit->box = new SchEditText(ctx, info);
  edit->box->setShownAlign(shownAlignH(shown, ownScene),
                           shownAlignV(shown, ownScene));
  edit->box->setLabelAnchor(anchor);

  // A pin label's center hides it: the user is asked first.
  if (dynamic_cast<SchItemPin *>(label) != nullptr)
    edit->box->centerAnchorCb = [&owner]() { owner.confirmHidePinLabel(); };
  scene->addItem(edit->box);
  edit->box->selectAll();
  return edit;
}

QList<QGraphicsItem *> TextEditActivity::items() const {
  if (box == nullptr) return {};
  return {box};
}

// ---------------------------------------------------------------------------
// Ending
// ---------------------------------------------------------------------------

void TextEditActivity::destroy() {
  if (item != nullptr) item->setVisible(true);

  // A symbol document's own text or pin STAYS SELECTED once its edit ends,
  // however it ends, so the Symbol Properties pane keeps its row (Robert,
  // 2026-11-18). One just created and canceled goes right after.
  if (item != nullptr && item->parentItem() == nullptr &&
      item->scene() != nullptr && interact.isSymbolDocument()) {
    item->scene()->clearSelection();
    item->setSelected(true);
  }

  if (box != nullptr) {
    if (box->scene() != nullptr) box->scene()->removeItem(box);
    delete box;
    box = nullptr;
  }

  // The editing activity is over, however it ended.
  if (interact.controller != nullptr) interact.controller->finished(this);

  interact.notifyEditStateChanged();
}

void TextEditActivity::commit() {
  if (item == nullptr || box == nullptr) return;

  SchTextEditInfo newInfo = box->editedInfo();

  // A Programmable Attribute's value is taken by its kind's rules, as
  // QSpice takes it: an Integer's is trimmed, cut to its leading whole
  // number and clamped to its range. A beep says when that changed what
  // was typed. Only the value -- the locked "NAME=" stays as it is.
  if (newInfo.lockedPrefix > 0)
    if (const SchItemText *text = dynamic_cast<SchItemText *>(item)) {
      bool          adjusted = false;
      const QString value =
          text->acceptValue(newInfo.text.mid(newInfo.lockedPrefix), &adjusted);

      if (adjusted) QApplication::beep();
      newInfo.text = newInfo.text.left(newInfo.lockedPrefix) + value;
    }

  // A symbol's attribute other than its name: each u standing for micro
  // becomes the micro sign, as QSpice does on commit (SchMicro.h). The
  // locked "NAME=" stays as it is.
  if (sch::core::convertsMicroOnCommit(item->node()))
    newInfo.text =
        newInfo.text.left(newInfo.lockedPrefix) +
        sch::core::withMicroSigns(newInfo.text.mid(newInfo.lockedPrefix));

  // Empty text becomes "???" rather than being committed as nothing.
  //
  // An empty text element is invisible, unhittable and still saved -- the
  // same trap as a zero-area box, and the user would have no way to find
  // it again. A visible placeholder keeps it reachable, and reads as
  // obviously unfinished in a way an absence does not.
  if (newInfo.text.trimmed().isEmpty()) {
    QApplication::beep();
    newInfo.text = QStringLiteral("???");
  }

  if (onLabel) {
    // The label keeps its ORIGINAL position.
    //
    // CONFIRMED bug: the editor for attribute text is deliberately put
    // over the label's displayed center, in scene coordinates, so it
    // appears horizontally over a possibly-rotated symbol. But a label's
    // pt1 is stored in its SYMBOL's frame, and writing the editor's
    // scene-space anchor into it dropped the label wherever that point
    // happened to land inside the component -- so simply opening and
    // closing the editor moved the text.
    //
    // An ANCHOR change does not move it either, as in QSpice: the anchor
    // point stays and the text hangs from it by the new alignment (see
    // SchEditText::reanchorTo()). Only the text and the alignment are
    // edited here; repositioning a label is a drag.
    newInfo.anchor = textOrig.anchor;
  }

  destroy(); // also makes the element visible again

  // A NEW element: added now, with everything the session gave it, as ONE
  // step. Its state is applied first, so the add's redo has nothing to
  // change.
  if (!createText.isEmpty()) {
    SchTextSession after = interact.captureTextSession(item);
    after.info           = newInfo;
    interact.applyTextSession(item, after);

    QGraphicsScene *scene     = interact.view->scene();
    QUndoStack     *undoStack = interact.undoStack;
    if (scene != nullptr && undoStack != nullptr) {
      // Already in the scene: AddRemElemsCmd attaches it to the tree.
      QUndoCommand *gesture = new QUndoCommand(createText);
      new AddRemElemsCmd(scene, {item}, AddRemElemsCmd::Mode::Add,
                         interact.treeRootNode(), gesture);
      undoStack->push(gesture);
    }

    createText.clear();
    sessionOrig = SchTextSession();
    item        = nullptr;
    return;
  }

  // Only a real change reaches the undo stack: ONE command for the whole
  // session. "Changed" covers more than the text: the anchor and
  // alignment can move without a character being typed, and orientation,
  // font size and the comment flag may have been changed from the menu
  // mid-edit. All of it undoes together, because all of it was one edit as
  // far as the user is concerned.
  //
  // Nothing needs restoring in the unchanged case: the model was never
  // touched by the typing (the editor keeps its own state).
  SchTextSession after = interact.captureTextSession(item);
  after.info           = newInfo;

  const bool textChanged = !sch::render::sameTextEditState(textOrig, newInfo);
  const bool restChanged =
      after.orientCode != sessionOrig.orientCode ||
      !qFuzzyCompare(after.fontSize, sessionOrig.fontSize) ||
      after.comment != sessionOrig.comment;

  QUndoStack *undoStack = interact.undoStack;
  if ((textChanged || restChanged) && undoStack != nullptr) {
    // The element currently holds the session's END state, so redo() is a
    // no-op on push -- which is what we want; pushing runs redo(), and it
    // simply re-applies what is already there.
    //
    // A NET LABEL renames its whole net, so the wires on it have to be
    // renamed with it -- and the rename belongs in the same undo step as
    // the edit, or undoing the text would leave the wires carrying the new
    // name.
    const bool isNetLabel = (dynamic_cast<SchItemNet *>(item) != nullptr);

    if (!isNetLabel) {
      EditTextSessionCmd *cmd =
          new EditTextSessionCmd(item, sessionOrig, after);
      if (dynamic_cast<SchItemPin *>(item) != nullptr)
        cmd->setText(QObject::tr("Edit Pin Label"));
      undoStack->push(cmd);
    } else {
      QUndoCommand *gesture = new QUndoCommand(QObject::tr("Edit Net Name"));

      EditTextSessionCmd *edit =
          new EditTextSessionCmd(item, sessionOrig, after, gesture);

      // APPLIED FIRST, before connectivity is recomputed.
      //
      // Editing leaves the model untouched -- the editor holds its own
      // state and the record is written only when the command runs -- so
      // renaming the net before this point had nameNets() reading the
      // label's OLD name and renaming the wires right back to it.
      //
      // Safe to run twice: push() redoes it, and redo() just re-applies
      // the same end state.
      edit->redo();

      SchConnect::normalizeConnectivity(interact.view->scene(),
                                        interact.treeRootNode(), gesture);

      undoStack->push(gesture);
    }
  }

  // The command holds its own copy. Cleared so nothing can reuse it.
  sessionOrig = SchTextSession();
  item        = nullptr;
}

void TextEditActivity::cancel() {
  if (box == nullptr) return;

  // EVERYTHING the session changed goes back -- orientation, font size and
  // the comment flag as well as the text. Those are applied directly to
  // the element as they are chosen, so that a commit can record them as
  // ONE undo step; the price is that canceling has to restore them here.
  //
  // Nothing is pushed: an abandoned edit leaves no trace on the stack.
  if (item != nullptr) interact.applyTextSession(item, sessionOrig);

  destroy();

  // A NEW element was never in the document: it simply goes.
  if (!createText.isEmpty() && item != nullptr) {
    if (item->scene() != nullptr) item->scene()->removeItem(item);
    delete item;
    createText.clear();
  }

  sessionOrig = SchTextSession();
  item        = nullptr;
}

// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------

bool TextEditActivity::mousePress(QMouseEvent *event) {
  const QPointF scenePos = interact.view->mapToScene(event->pos());

  // A right-click OUTSIDE the edit box CANCELS the session -- the same
  // "right-click aborts" convention that drags and placements follow.
  // Consumed, so canceling does not also open a menu: an abort that then
  // asks a question would be two gestures in one.
  //
  // INSIDE the box it raises the editing menu, with Cut/Copy/Paste and
  // the rest, where a right-click is an ordinary text-editing gesture.
  if (event->button() == Qt::RightButton) {
    if (box != nullptr && !box->sceneBoundingRect().contains(scenePos)) {
      cancel();
      return true;
    }
    return interact.handleMousePress(event);
  }

  if (event->button() == Qt::LeftButton && box != nullptr) {
    // A decoration first: the corner and edge-midpoint anchors sit ON the
    // box boundary, so a containment test would claim those clicks.
    if (SchEditAnchor *anchor = interact.anchorAt(scenePos)) {
      box->handleAnchorClick(anchor);
      return true;
    }

    // Inside the box: the caret goes there, and a drag selects -- it does
    // NOT end the edit. Checked against the box's own geometry rather than
    // by hit-testing the scene, since the editor deliberately isn't
    // selectable and its boundingRect() carries repaint slack the box
    // itself doesn't.
    if (box->containsScenePos(scenePos)) {
      interact.notePress(event);
      box->beginMouseSelect(scenePos);
      interact.startGesture(std::make_shared<TextSelectGesture>(interact));
      return true;
    }

    // Anywhere else: the edit is committed, and the click goes on to be
    // an ordinary one.
    commit();
  }

  return interact.handleMousePress(event);
}

bool TextEditActivity::mouseMove(QMouseEvent *event) {
  return interact.handleMouseMove(event);
}

bool TextEditActivity::mouseRelease(QMouseEvent *event) {
  return interact.handleMouseRelease(event);
}

bool TextEditActivity::mouseDoubleClick(QMouseEvent *event) {
  const QPointF scenePos = interact.view->mapToScene(event->pos());

  if (event->button() == Qt::LeftButton && box != nullptr) {
    // A second click on a decoration is just another re-anchor.
    if (SchEditAnchor *anchor = interact.anchorAt(scenePos)) {
      box->handleAnchorClick(anchor);
      return true;
    }

    // Inside the box: the word under the cursor, rather than restarting
    // (or ending) the edit.
    if (box->containsScenePos(scenePos)) {
      box->selectWordAt(scenePos);
      return true;
    }
  }

  return interact.handleMouseDoubleClick(event);
}

bool TextEditActivity::keyPress(QKeyEvent *event) {
  // Mid-gesture (a selection being dragged out), only Escape, which ends
  // the drag and leaves the editor open.
  if (interact.gestureActive() && event->key() != Qt::Key_Escape) {
    event->accept();
    return true;
  }
  if (event->key() == Qt::Key_Escape && interact.cancelActiveDrag())
    return true;

  // Every key the editor can use -- typing, caret movement, selection --
  // since while the box is open that is unambiguously where the keyboard
  // belongs.
  //
  // NOT routed here: Ctrl+Z/Ctrl+Y and Ctrl+X/C/V. Those are QAction
  // shortcuts owned by MainWin, consumed before the view sees a key
  // event; MainWin hands them to the editor itself (SchView::textEdit*).
  if (box == nullptr) return false;

  switch (box->handleKeyPress(event)) {
  case SchEditText::KeyResult::Commit:
    commit();
    return true;
  case SchEditText::KeyResult::Cancel:
    cancel();
    return true;
  case SchEditText::KeyResult::Handled:
    interact.notifyEditStateChanged(); // the selection may have changed
    return true;
  case SchEditText::KeyResult::Ignored:
    break;
  }

  return false;
}

void TextEditActivity::restoreCursor() {
  interact.view->viewport()->unsetCursor();
}
