#pragma once

#include <QList>
#include <QPointF>
#include <QString>

#include <ArgUtils.h>

#include "InteractActivity.h"
#include "SchViewInteract.h" // SchViewInteract::Xform

// Content floating under the pointer, waiting to be dropped: a paste, a
// duplicate, a symbol from the browser or a hotkey, a picture, a dragged
// file. Every route in goes through SchViewInteract::beginPlacement().
//
// The items are in the scene while this runs -- so they can be seen and
// positioned -- but NOT yet in the document tree: nothing is committed,
// and nothing reaches the undo stack, until the drop.
//
// INACTIVE until the pointer is in the view. Started from a menu or the
// toolbar, the pointer is elsewhere: the content is held, not in the
// scene -- nothing drawn, nothing selected -- until the pointer first
// enters, when it is named, shown and follows from there (activate()).
// While inactive, Ctrl+R/M do nothing and nothing can drop it; Escape,
// a hotkey or another activity starting ends it as usual.
//
//   left click   drops it (finishes)
//   right click  abandons it, as Escape does
//   hotkey       a built-in group's (MainWin's command): the same group
//                again shows its next symbol, wrapping; another group
//                starts that one (both replace this placement)
//   Ctrl+R/M     turns it (SchViewInteract::transformSel())
//
// Ended from outside -- another activity starting, or anything but the
// view's own input (SchViewInteract::endLiveMode()) -- it is abandoned.
class PlacingActivity : public InteractActivity {
public:
  // `keepFreeRefDes`: a schematic snippet's (a .sch's) designators are
  // kept where free and only colliding ones renamed, as QSpice does --
  // see sch::core::refdes::assignKeeping(). Otherwise every component is
  // renumbered to the lowest free name.
  PlacingActivity(SchViewInteract &owner, const QList<QGraphicsItem *> &items,
                  bool keepFreeRefDes);

  Kind kind() const override { return Kind::Placing; }
  void enter() override;
  void end() override;
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  void restoreCursor() override;

  QList<QGraphicsItem *> items() const override { return content; }
  bool                   busy() const override { return active && floating(); }
  bool followsPointer() const override { return active && floating(); }

  // Whether anything floats -- false once dropped or abandoned. True while
  // inactive too: the content is held, and still this placement's.
  bool floating() const { return !content.isEmpty(); }

  // Whether the content is in the view, following the pointer.
  bool isActive() const { return active; }

  // The content's position for the cursor at `cursorScene`.
  void follow(const QPointF &cursorScene);

  // Drops it into the document, as one undo step, and finishes.
  void drop();

  // A quarter turn or mirror, applied directly -- the content is not in
  // the document, so there is nothing to record.
  void transform(SchViewInteract::Xform xform);

  // The built-in group and entry this placement came from (a hotkey), so
  // the same key again can show the next one. None for anything else.
  void setHotkey(const QString &groupName, int entryIndex);

  // The drop's undo step -- "Paste" unless set.
  void  setUndoText(const QString &text) { undoText = text; }
  const QString &hotkeyGroup() const { return hotkeyName; }
  int            hotkeyIndex() const { return hotkeyEntry; }

protected:
  // The pointer is in the view: the content is named, put in the scene,
  // raised and selected. Positioned by follow().
  void activate();

  // Removes and deletes everything still floating.
  void discard();

  // Into a SYMBOL: an arriving graphic's associated pin index that no pin
  // will answer -- copied from another symbol, say -- is cleared to -1
  // (Robert, 2026-11-19). Pins arriving with it count.
  void clearForeignPinRefs(const QList<QGraphicsItem *> &items) const;

  bool active = false; // see the class comment

  QList<QGraphicsItem *> content;
  bool                   keepFreeRefDes = false;
  QString                undoText;

  // Each item's position as it arrived, so every cursor move recomputes
  // from the original rather than accumulating -- the same reason
  // MoveGesture keeps its starting positions.
  QList<QPointF> origPos;
  QPointF        origCenter;

  // The snapped cursor offset last applied, so a turn can re-base origPos
  // without moving anything.
  QPointF delta;

  // The pivot turns go about, doubled and in the content's pre-cursor
  // coordinates -- fixed at the first turn, see transform().
  Point pivotOrig2;
  bool  pivotValid = false;

  QString hotkeyName;
  int     hotkeyEntry = -1;
};
