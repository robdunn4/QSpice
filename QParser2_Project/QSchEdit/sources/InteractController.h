#pragma once

#include <QMouseEvent>
#include <QPointF>

#include <functional>
#include <memory>

#include "InteractActivity.h"
#include "SchTool.h"

class PlacingActivity;
class ToolActivity;
class QGraphicsView;
class QKeyEvent;
class QMouseEvent;
class SchViewInteract;

// The interaction's one controller: the current ACTIVITY (see
// InteractActivity) and every change from one activity to another.
//
// - EVENTS. Panning -- the middle button -- is handled here, the same in
//   every activity; everything else goes to the current activity.
//
// - TRANSITIONS. Every start of an activity -- arming a tool, beginning a
//   placement, opening a text editor, starting color picking -- asks
//   starting() first, and what was going on ends by the rules there, in
//   one place:
//
//     Tool       ended: the wire, line or shape point in progress is
//                dropped (finished segments stay) and the tool disarmed
//     Placing    abandoned: the floating content is discarded
//     TextEdit   committed, as a click elsewhere commits it
//     ColorPick  ended
//
//   Arming a tool while another is armed ends the first the same way.
//
//   and a picked point, an active label (except for the label's own text
//   edit), and a held vertex are let go.
//
// - The COMMAND POLICY: allows() answers whether a command may run now.
//
class InteractController {
public:
  using Activity = InteractActivity::Kind;

  // What a command is, as far as the policy cares.
  enum class Command {
    Zoom,  // zoom in, out or to fit: navigation, never refused
    Abort, // stopping a simulation run
    Other  // everything else -- edits, files, tools
  };

  InteractController(QGraphicsView *owningView, SchViewInteract &owner);

  // What the user is doing now.
  Activity activity() const;

  // Whether a command may run now. Mid-gesture (the left button down)
  // and while picking colors: only zoom and Abort.
  bool allows(Command command) const;

  // Called by each entry point BEFORE it starts `next`: ends what was
  // going on -- the current activity, an earlier one of the same kind
  // included -- and lets go of any focus, by the rules above.
  void starting(Activity next);

  // `next` becomes the current activity (after starting()).
  void enter(const std::shared_ptr<InteractActivity> &next);

  // `activity` finished by itself (a placement dropped): back to Select.
  void finished(const InteractActivity *activity);

  // The current activity, if it is a `kind`, finished by itself (the text
  // editor closed): back to Select.
  void finished(Activity kind);

  // The current activity ended by its own rule (Escape, a right-click):
  // back to Select.
  void stop();

  // The current activity.
  std::shared_ptr<InteractActivity> currentActivity() const { return current; }

  // In the middle of something -- see InteractActivity::busy().
  bool busy() const { return current->busy(); }

  // The armed tool, or SchTool::None; and its activity, or null.
  SchTool                       tool() const;
  std::shared_ptr<ToolActivity> toolActivity() const;

  // The placement floating now, or null.
  std::shared_ptr<PlacingActivity> placing() const;

  // Temporary items the current activity has in the scene.
  QList<QGraphicsItem *> activityItems() const { return current->items(); }

  // --- Color picking ---
  //
  // While `pick` is set, a left click on the canvas is handed to it, as a
  // scene position, and does nothing else. Starting it ends whatever was
  // in progress; an empty function ends it.
  void setColorPick(std::function<void(const QPointF &)> pick);
  bool colorPicking() const { return current->kind() == Activity::ColorPick; }

  // --- Events, from the view ---
  //
  // Each returns true when the event was handled and must not also go to
  // QGraphicsView's own handling.
  bool mousePress(QMouseEvent *event);
  bool mouseMove(QMouseEvent *event);
  bool mouseRelease(QMouseEvent *event);
  bool mouseDoubleClick(QMouseEvent *event);
  bool keyPress(QKeyEvent *event);

protected:
  QGraphicsView   *view;
  SchViewInteract &interact;

  // Select is always there to go back to. Shared pointers: an event
  // handler holds a copy of the activity it calls, which may finish --
  // and be forgotten here -- while it runs.
  std::shared_ptr<InteractActivity> select;
  std::shared_ptr<InteractActivity> current;

  bool inTransition = false; // starting() is ending what was going on

  // Right-drag panning (Prefs::rightDragPans(); Robert, 2026-12-22): The
  // right press waits here until the pointer moves past the drag
  // threshold -- then it pans -- or the button comes up -- then the
  // press goes where it always went, followed by the release.
  std::unique_ptr<QMouseEvent> rightPress;
  bool                         rightPanning = false;
};
