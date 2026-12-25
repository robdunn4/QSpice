#pragma once

#include <QList>
#include <QPointF>
#include <Qt>

#include <memory>

#include <ArgUtils.h>

#include "InteractActivity.h"
#include "SchTool.h"
#include "SchViewInteract.h" // SchViewInteract::Xform

class QGraphicsItem;

namespace sch::render {
class SchItemBase;
}

// The drawing TOOLS, each an activity (see InteractActivity). Arming one
// suspends selection: clicks build geometry until it is disarmed.
//
//   left click   the tool's click: a wire's next end, a shape's next
//                point, a tap, a text
//   double-click the same as a click -- Qt sends the second click of a
//                quick pair as a double-click instead of a press. For a
//                wire or line it also ENDS the chain there, the tool
//                staying armed for the next one, as in QSpice
//   right click  disarms it
//   Escape       disarms it -- a wire or line's run in progress ends
//                instead, the tool staying armed (WireToolActivity)
//   Backspace    one click back; with nothing left to step back, Escape
//                (a wire or line: see WireToolActivity)
//   hotkey       a built-in group's (MainWin's command), which starts a
//                placement and so disarms the tool
//
// Disarmed from outside -- another activity starting, Escape, a
// right-click, any command but the view's own, a click outside the
// drawing, the program losing focus (SchViewInteract::endLiveMode()) --
// the work in progress is dropped: a wire's live segment (finished
// segments stay; each is its own undo step), a shape not yet finished.
//
// Step 5b of the state-machine refactor (QSchEdit_State_Machine_Analysis):
// the tool code and its state moved here from SchViewInteract unchanged.
class ToolActivity : public InteractActivity {
public:
  ToolActivity(SchViewInteract &owner, SchTool armed)
      : InteractActivity(owner), tool(armed) {}

  // The activity for `tool`, or null for SchTool::None.
  static std::shared_ptr<ToolActivity> make(SchViewInteract &owner,
                                            SchTool          tool);

  Kind    kind() const override { return Kind::Tool; }
  SchTool armed() const { return tool; }

  void enter() override;
  void end() override;
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  void restoreCursor() override;

  // Ctrl+R / Ctrl+M with the tool armed. Only the bus tap turns.
  virtual void turn(SchViewInteract::Xform) {}

  // Work in progress follows the pointer.
  bool followsPointer() const override { return busy(); }

protected:
  // A click at `scenePos`.
  virtual void click(const QPointF &scenePos, Qt::KeyboardModifiers mods) = 0;

  // The pointer moved. True if the tool used it.
  virtual bool track(const QPointF &scenePos, Qt::KeyboardModifiers mods) = 0;

  // Backspace: one click back; with nothing to step back through, it
  // disarms the tool, as Escape does (stop()). False to leave the key
  // unhandled.
  virtual bool backspace();

  // Escape: disarms the tool (stop()).
  virtual bool escape();

  // Disarms the tool by its own rule -- Escape, a right-click.
  void stop();

  // Drops whatever is in progress.
  virtual void abandon() {}

  // The tool finished by itself (a shape's last point, a text's drop):
  // disarmed, back to Select.
  void finish();

  SchTool tool;
};

// Wire and Line: each click ends a segment and starts the next, so
// segments chain until the tool is disarmed. A wire's ends snap to the
// 100-unit electrical grid and, after the first, are held to horizontal,
// vertical or 45 degrees (Shift frees them); a line's snap to the
// graphics grid. Each committed segment is its OWN undo step, so a long
// run unwinds one segment at a time.
//
// A RUN is the chain from its first end (Robert, 2026-11-19):
//
//   Backspace  segments placed: the last one undone, the run going on
//              from where it began; only the first end placed: that end
//              dropped. The tool stays armed either way. No run: ignored.
//   Escape     a run: it ends, its segments kept, and the tool stays
//              armed -- the next click starts a new run, tied to nothing.
//              No run: the tool disarmed.
class WireToolActivity : public ToolActivity {
public:
  using ToolActivity::ToolActivity;

  bool busy() const override { return started; }

  // The click, then the chain ends: the segment to the double-clicked
  // point is the last one. The tool stays armed.
  bool mouseDoubleClick(QMouseEvent *event) override;

protected:
  void click(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  bool track(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  bool backspace() override;
  bool escape() override;
  void abandon() override;

  // The point a click at `scenePos` would place.
  Point toolPoint(const QPointF &scenePos, Qt::KeyboardModifiers mods) const;

  // The end nearest the cursor along whichever of the eight directions
  // from `from` the cursor lies closest to, on the electrical grid.
  Point constrainEnd(const Point &from, const QPointF &scenePos) const;

  void updtPreview(const QPointF &scenePos, Qt::KeyboardModifiers mods);
  void clearPreview();
  void commitSegment(const Point &from, const Point &to);

  bool                   started = false;
  Point                  from; // where the live segment starts
  QGraphicsItem         *preview = nullptr;
  QList<QGraphicsItem *> previewHandles;

  // Undo-stack depth when the run started. Backspace refuses to undo
  // below it, so backing out of a run cannot quietly continue into edits
  // made before the tool was armed.
  int chainStartIndex = -1;

  // Every vertex the run has placed, in order. Backspace needs the
  // PREVIOUS one to resume from, and that cannot be recovered from the
  // scene: the undone segment is gone by then, and several wires may
  // meet at the point it started from.
  QList<Point> chainPoints;
};

// The shapes: box, ellipse, coil and zigzag (two points), arc and
// triangle (three), and the four-point arc. A click places a point; the
// element previews live between clicks; the last click commits it, and
// the tool disarms with the new shape left in edit mode, its handles
// shown.
//
// The preview is the REAL element, added to the scene with provisional
// geometry, so there is no separate preview renderer to keep in step
// with the finished article.
class ShapeToolActivity : public ToolActivity {
public:
  using ToolActivity::ToolActivity;

  bool busy() const override {
    return element != nullptr || firstLine != nullptr;
  }

protected:
  void click(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  bool track(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  bool backspace() override;
  void abandon() override;

  QGraphicsItem *makeElement(const Point &at) const;
  void           commit();

  // Stage-by-stage preview for the four-point arc: the whole ellipse
  // while the box is sized and the start ray chosen, then the live arc
  // while the end ray is chosen.
  void updtArc4P(const Point &at);

  // Endpoint markers on the element being placed, so a shape in progress
  // carries the same handles it will have in edit mode.
  void updtHandles();

  // The line shown while an ARC's or a triangle's first two points are
  // placed: until the second click it behaves like placing a wire -- a
  // straight line between handles -- and only then does the real
  // element appear.
  void updtFirstLine(const Point &a, const Point &b);
  void clearFirstLine();

  sch::render::SchItemBase *element = nullptr;
  int                       placed  = 0; // points fixed by a click so far
  QList<QGraphicsItem *>    handles;

  QGraphicsItem         *firstLine = nullptr;
  QList<QGraphicsItem *> firstLineHandles;
  Point                  first;
};

// The bus tap: a tap under the cursor, its FIRST end on the snapped
// cursor point and its second at `dir` from it. Every click drops a copy
// as one undo step and the tool stays armed; Ctrl+R/Ctrl+M turn the
// floating tap. The preview is a real SchItemTap with no document node,
// so it shows valid/invalid live as it hovers.
class TapToolActivity : public ToolActivity {
public:
  using ToolActivity::ToolActivity;

  void enter() override;
  void turn(SchViewInteract::Xform xform) override;

  // The floating tap, once it is in the view.
  bool followsPointer() const override { return preview != nullptr; }

protected:
  void click(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  bool track(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  void abandon() override;

  static constexpr int kTapLen = 100;

  // Default: diagonal, top-left to bottom-right (Y is up).
  Point          dir = Point(kTapLen, -kTapLen);
  Point          at;
  QGraphicsItem *preview = nullptr;
};

// Text and Comment: one click places a text record and opens the inline
// editor on it. They differ ONLY by the record's comment flag.
class TextDropActivity : public ToolActivity {
public:
  using ToolActivity::ToolActivity;

protected:
  void click(const QPointF &scenePos, Qt::KeyboardModifiers mods) override;
  bool track(const QPointF &, Qt::KeyboardModifiers) override { return false; }
};
