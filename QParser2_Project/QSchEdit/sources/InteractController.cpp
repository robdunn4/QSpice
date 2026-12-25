#include "InteractController.h"

#include <QApplication>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QMouseEvent>

#include <utility>

#include "InputPrefs.h"
#include "InteractPlacing.h"
#include "InteractTools.h"
#include "SchTool.h"
#include "SchViewInteract.h"

InteractController::InteractController(QGraphicsView   *owningView,
                                       SchViewInteract &owner)
    : view(owningView), interact(owner),
      select(std::make_shared<SelectActivity>(owner)), current(select) {}

InteractController::Activity InteractController::activity() const {
  return current->kind();
}

bool InteractController::allows(Command command) const {
  // Navigation, and stopping a run, are never refused.
  if (command == Command::Zoom || command == Command::Abort) return true;

  // Mid-gesture: Delete, a rotation, an undo or a paste would act on the
  // items being dragged, and the release would then record a move of
  // things that had changed or gone.
  if (interact.gestureActive()) return false;

  return current->allowsCommands();
}

void InteractController::starting(Activity next) {
  // Ending one activity can pass through another's entry point (ending a
  // tool calls setTool()); only the outermost request decides anything.
  if (inTransition) return;
  inTransition = true;

  // A drag in flight is abandoned -- except for a text edit, which a
  // label's own click opens as its press ends.
  if (next != Activity::TextEdit) interact.cancelActiveDrag();

  // The current activity, by its own rule -- one of the same kind too:
  // the newer placement, tool or edit is what the user asked for.
  if (current != select) {
    const std::shared_ptr<InteractActivity> ending = current;
    ending->end();
    if (current == ending) current = select;
  }

  // Focus: what Select was pointing at. A label's own text edit keeps the
  // label; nothing else does.
  interact.clearPickedPoint();
  if (next != Activity::TextEdit) interact.clearAttrText();
  interact.releaseVertex();

  inTransition = false;
}

void InteractController::enter(const std::shared_ptr<InteractActivity> &next) {
  if (next == nullptr) return;
  current = next;
  next->enter();
}

void InteractController::finished(const InteractActivity *activity) {
  if (current.get() == activity && current != select) current = select;
}

void InteractController::finished(Activity kind) {
  if (current->kind() == kind && current != select) current = select;
}

SchTool InteractController::tool() const {
  const std::shared_ptr<ToolActivity> armed = toolActivity();
  return (armed != nullptr) ? armed->armed() : SchTool::None;
}

std::shared_ptr<ToolActivity> InteractController::toolActivity() const {
  if (current->kind() != Activity::Tool) return nullptr;
  return std::static_pointer_cast<ToolActivity>(current);
}

void InteractController::stop() {
  if (current == select) return;

  // Still current while it ends, so whatever its ending sets off sees it
  // as it was -- removing floating content changes the selection, and
  // the handles must not be rebuilt on it.
  const std::shared_ptr<InteractActivity> ending = current;
  ending->end();
  if (current == ending) current = select;
}

std::shared_ptr<PlacingActivity> InteractController::placing() const {
  if (current->kind() != Activity::Placing) return nullptr;
  return std::static_pointer_cast<PlacingActivity>(current);
}

void InteractController::setColorPick(
    std::function<void(const QPointF &)> pick) {
  if (!pick) {
    if (colorPicking()) stop();
    return;
  }

  starting(Activity::ColorPick);
  enter(std::make_shared<ColorPickActivity>(interact, std::move(pick)));
}

bool InteractController::mousePress(QMouseEvent *event) {
  // The middle button pans, in every activity -- panning is how the user
  // reaches the place they are heading for, so it never ends anything.
  if (event->button() == Qt::MiddleButton) {
    interact.beginPan(event);
    return true;
  }

  // A right press may become a pan -- unless the left button is down,
  // when it cancels the drag in progress at once, as it always has.
  if (event->button() == Qt::RightButton && interact.prefs != nullptr &&
      interact.prefs->rightDragPans() &&
      !event->buttons().testFlag(Qt::LeftButton)) {
    rightPress.reset(event->clone());
    return true;
  }

  const std::shared_ptr<InteractActivity> active = current;
  return active->mousePress(event);
}

bool InteractController::mouseMove(QMouseEvent *event) {
  if (interact.panning()) {
    interact.panMove(event);
    return true;
  }

  if (rightPress) {
    const int moved = (event->pos() - rightPress->pos()).manhattanLength();
    if (moved < QApplication::startDragDistance()) return true;

    interact.beginPan(rightPress.get());
    rightPress.reset();
    rightPanning = true;
    interact.panMove(event);
    return true;
  }

  const std::shared_ptr<InteractActivity> active = current;
  return active->mouseMove(event);
}

bool InteractController::mouseRelease(QMouseEvent *event) {
  // The end of a pan hands the cursor back to whatever owns it.
  if (event->button() == Qt::MiddleButton && interact.panning() &&
      !rightPanning) {
    interact.endPan();
    current->restoreCursor();
    return true;
  }

  if (event->button() == Qt::RightButton && rightPanning) {
    rightPanning = false;
    interact.endPan();
    current->restoreCursor();
    return true;
  }

  // A right click that never moved: Its press now, then the release.
  if (event->button() == Qt::RightButton && rightPress) {
    const std::unique_ptr<QMouseEvent>      press   = std::move(rightPress);
    const std::shared_ptr<InteractActivity> pressed = current;
    pressed->mousePress(press.get());
  }

  const std::shared_ptr<InteractActivity> active = current;
  return active->mouseRelease(event);
}

bool InteractController::mouseDoubleClick(QMouseEvent *event) {
  const std::shared_ptr<InteractActivity> active = current;
  return active->mouseDoubleClick(event);
}

bool InteractController::keyPress(QKeyEvent *event) {
  const std::shared_ptr<InteractActivity> active = current;
  return active->keyPress(event);
}
