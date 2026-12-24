#include "RemovePinCmd.h"

#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QObject>

#include <optional>

#include <SchItemBase.h>
#include <SchItemPin.h>

using sch::render::SchItemBase;
using sch::render::SchItemPin;

RemovePinCmd::RemovePinCmd(SchItemPin *target, QUndoCommand *parent)
    : QUndoCommand(parent), pin(target) {
  setText(QObject::tr("Delete Port"));

  if (pin == nullptr) return;

  comp  = pin->parentItem();
  scene = pin->scene();
  node  = pin->node();

  if (node == nullptr) return;

  parentNode = node->parent();
}

RemovePinCmd::~RemovePinCmd() {
  // While removed, the pin belongs to this command; otherwise to its
  // component.
  if (removed) delete pin;
}

void RemovePinCmd::redo() {
  if (removed || pin == nullptr) return;

  // The component's box is computed from its children, and is about to
  // lose one.
  if (SchItemBase *owner = dynamic_cast<SchItemBase *>(comp))
    owner->displayChanged();

  // Taken out of the scene and off its component.
  if (pin->scene() != nullptr) pin->scene()->removeItem(pin);
  pin->setParentItem(nullptr);

  // Where it is NOW, not when the command was built: several pins
  // removed in one step are removed one after another, and an earlier
  // one shifts the later ones down. Undone in reverse order, each then
  // goes back where it was when it came out.
  pinRefs.capture(parentNode);

  if (node != nullptr) {
    const std::optional<std::size_t> at = node->indexInParent();
    if (at.has_value()) index = at.value();
    node->detach();
  }

  pinRefs.retarget();

  removed = true;
}

void RemovePinCmd::undo() {
  if (!removed || pin == nullptr) return;

  // Back under its component -- which puts it back in the scene -- or,
  // without one, straight into the scene.
  if (comp != nullptr) pin->setParentItem(comp);
  else if (scene != nullptr) scene->addItem(pin);

  // Back at its own index, so the pin order is what it was. A node
  // before it, if there is one, would now be at that index; otherwise it
  // was the last child.
  if (node != nullptr && parentNode != nullptr) {
    const std::vector<NodePtr> &siblings = parentNode->children();
    if (index < siblings.size()) siblings[index]->addBefore(node);
    else parentNode->addLast(node);
  }

  pinRefs.restore();

  if (SchItemBase *owner = dynamic_cast<SchItemBase *>(comp))
    owner->displayChanged();

  removed = false;
}
