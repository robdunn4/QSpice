#pragma once

#include <QList>
#include <QMetaObject>
#include <QPointF>
#include <QRect>

#include <functional>
#include <utility>

class QGraphicsItem;
class QKeyEvent;
class QMouseEvent;
class SchViewInteract;

class QGraphicsLineItem;

namespace sch::render {
class SchItemPin;
}

// What the user is doing in the schematic -- an ACTIVITY. Exactly one is
// current at a time, held by InteractController, which gives it every
// mouse and key event after panning (which works the same in all of
// them) and is the only code that changes it.
//
//   Select     the ordinary state: clicks select, drags move or band
//   Tool       a drawing tool is armed (wire, line, shapes, bus tap, text)
//   Placing    content floats under the pointer, waiting to be dropped
//   TextEdit   an inline text editor is open
//   ColorPick  Color Preferences is open: a click names a color
//
// An activity ends one of two ways. It FINISHES by itself (a placement
// dropped) and tells the controller so; or it is ENDED from outside --
// another activity starting, Escape, a right-click -- by end(), which
// applies its own rule: a placement is abandoned, a text edit committed.
//
// Step 5 of the state-machine refactor (QSchEdit_State_Machine_Analysis):
// Select and ColorPick here, Placing in InteractPlacing.h, the tools in
// InteractTools.h, TextEdit in InteractTextEdit.h.
class InteractActivity {
public:
  enum class Kind {
    Select,
    Tool,
    Placing,
    TextEdit,
    ColorPick,
    PinPlace,
    AttrPlace
  };

  explicit InteractActivity(SchViewInteract &owner) : interact(owner) {}
  virtual ~InteractActivity() = default;

  InteractActivity(const InteractActivity &)            = delete;
  InteractActivity &operator=(const InteractActivity &) = delete;

  virtual Kind kind() const = 0;

  // Now the current activity.
  virtual void enter() {}

  // Ended from outside, by its own rule. Still current while this runs.
  virtual void end() {}

  // Events, after panning. Each returns true when it handled the event,
  // false to leave it to QGraphicsView's own handling.
  virtual bool mousePress(QMouseEvent *event)       = 0;
  virtual bool mouseMove(QMouseEvent *event)        = 0;
  virtual bool mouseRelease(QMouseEvent *event)     = 0;
  virtual bool mouseDoubleClick(QMouseEvent *event) = 0;
  virtual bool keyPress(QKeyEvent *event)           = 0;

  // Whether commands may run (zoom and Abort always may).
  virtual bool allowsCommands() const { return true; }

  // In the middle of something a drop must not interrupt -- content
  // floating, text being edited, a wire or shape partly drawn. See
  // SchViewInteract::isBusy().
  virtual bool busy() const { return false; }

  // Something of its own follows the pointer -- floating content, a wire
  // or shape partly drawn, the bus tap. While it does, the view keeps the
  // pointer's effect inside the visible area and pans at its edges: see
  // SchView's pointer guard.
  virtual bool followsPointer() const { return false; }

  // A pan borrows the cursor; this puts the activity's own back.
  virtual void restoreCursor() = 0;

  // Temporary items it has in the scene -- not the document.
  virtual QList<QGraphicsItem *> items() const { return {}; }

protected:
  SchViewInteract &interact;
};

// The ordinary state: clicks select (with cycling and the Alt+click
// list), a press on something starts a gesture, a right-click opens a
// menu; and the focus -- a picked point, an active label, a held vertex.
// SchViewInteract's own handlers.
class SelectActivity : public InteractActivity {
public:
  using InteractActivity::InteractActivity;

  Kind kind() const override { return Kind::Select; }
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  void restoreCursor() override;
};

// Preferences > Color Preferences is open: a left click on the canvas is
// handed to the callback, as a scene position, and does nothing else --
// no selection, no drag, no menu, no edit. Panning, the wheel and the
// scrolling keys still work; nothing else does, and no command runs but
// zoom and Abort.
class ColorPickActivity : public InteractActivity {
public:
  ColorPickActivity(SchViewInteract                     &owner,
                    std::function<void(const QPointF &)> pick)
      : InteractActivity(owner), pickCb(std::move(pick)) {}

  Kind kind() const override { return Kind::ColorPick; }
  void enter() override;
  void end() override;
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  bool allowsCommands() const override { return false; }
  void restoreCursor() override;

protected:
  std::function<void(const QPointF &)> pickCb;
};

// Add Port, from a hierarchical block's menu. The pointer is the arrow
// with a pin square, KEPT ON THE BLOCK -- its box plus half a grid step,
// as shown, cut to the visible view -- so placing never loses it. A
// highlighted PIN MARKER (no label) shows where the port will go:
// snapped to the pin grid in the block's frame, inside its box or on its
// edges. Each click adds a port there (Pin#, one undo step); placing
// goes on until Escape or a right click -- or anything but the view's
// own input (SchViewInteract::endLiveMode()). A click where the block
// already has a pin beeps.
//
// With NO block: a symbol document's Pin tool. The pointer is left free,
// the marker snaps to the pin grid anywhere, and each click adds a pin of
// the symbol's own (SchViewInteract::addSymPinAt()).
class PinPlaceActivity : public InteractActivity {
public:
  // `block`: the hierarchical block the ports are for; null for a
  // symbol's own pins.
  PinPlaceActivity(SchViewInteract &owner, QGraphicsItem *block)
      : InteractActivity(owner), comp(block) {}
  ~PinPlaceActivity() override;

  Kind kind() const override { return Kind::PinPlace; }
  void enter() override;
  void end() override;
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  bool followsPointer() const override { return true; }
  void restoreCursor() override;

  QList<QGraphicsItem *> items() const override;

protected:
  // The marker to where a port would go for the pointer at `scenePos`.
  void follow(const QPointF &scenePos);

  // Where the pointer is kept, in the viewport's coordinates: the block's
  // box plus half a grid step, as shown, cut to the viewport. Empty when
  // the block is out of sight.
  QRect pointerArea() const;

  // The pointer held to pointerArea() again -- after a scroll, a zoom, an
  // edge pan, or the application coming back to the front.
  void confine();

  // The pointer free -- see cursorclip::release() -- and the signals
  // that re-confine it disconnected.
  void freePointer();

  // `pos` (viewport) pulled into pointerArea(): where the pointer must be.
  QPoint keptIn(const QPoint &pos) const;

  QGraphicsItem           *comp   = nullptr;
  sch::render::SchItemPin *marker = nullptr; // never in the document

  QList<QMetaObject::Connection> watches; // see confine()
};

// Add New Attribute, from a block's or component's menu: the pointer is
// the arrow with an "A" box, and a dashed TETHER runs from the symbol's
// body to the snapped point under it, as when an attribute is dragged.
// Each click adds an attribute there (Attr#, one undo step), snapped as
// the Text tool snaps; placing goes on until Escape or a right click --
// or anything but the view's own input (SchViewInteract::endLiveMode()).
class AttrPlaceActivity : public InteractActivity {
public:
  // `component`: the block or component the attribute is for.
  AttrPlaceActivity(SchViewInteract &owner, QGraphicsItem *component)
      : InteractActivity(owner), comp(component) {}

  Kind kind() const override { return Kind::AttrPlace; }
  void enter() override;
  void end() override;
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  bool followsPointer() const override { return true; }
  void restoreCursor() override;

  QList<QGraphicsItem *> items() const override;

protected:
  // The snapped point under `scenePos`, in the scene.
  QPointF snapped(const QPointF &scenePos, Qt::KeyboardModifiers mods) const;

  // The tether to the snapped point under `scenePos`.
  void follow(const QPointF &scenePos, Qt::KeyboardModifiers mods);

  QGraphicsItem     *comp   = nullptr;
  QGraphicsLineItem *tether = nullptr;
};
