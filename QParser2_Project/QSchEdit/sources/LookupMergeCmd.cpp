#include "LookupMergeCmd.h"

#include <QGraphicsScene>
#include <QObject>

#include <SchItemBase.h>
#include <SchItemComp.h>
#include <SchTreeBuilder.h>

#include "SchLookup.h"

using sch::render::SchItemBase;
using sch::render::SchItemComp;

LookupMergeCmd::LookupMergeCmd(SchItemComp *component, QUndoCommand *parent)
    : QUndoCommand(QObject::tr("LOOKUP Symbol"), parent), comp(component) {
  if (comp == nullptr) return;

  compNode = comp->node();
  if (compNode != nullptr) symNode = compNode->findFirstOf(QPI::SYM);
  warningBefore = comp->lookupWarning();
}

LookupMergeCmd::~LookupMergeCmd() {
  // Whichever set is out of the scene now is this command's alone.
  const QList<QGraphicsItem *> &orphans = applied ? removedItems : addedItems;
  for (QGraphicsItem *item : orphans)
    if (item->scene() == nullptr && item->parentItem() == nullptr) delete item;
}

QGraphicsItem *LookupMergeCmd::itemFor(const NodePtr &node) const {
  for (QGraphicsItem *child : comp->childItems()) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(child);
    if (schItem != nullptr && schItem->node() == node) return child;
  }
  return nullptr;
}

void LookupMergeCmd::redo() {
  if (comp == nullptr || symNode == nullptr) return;

  // Worked out once, with the selection the command before this one has
  // just put in place.
  if (!planned) {
    plan_ = sch::progattr::planLookups(symNode, SchLookup::sourceFor());
    warningAfter =
        SchLookup::warningFor(plan_, SchLookup::instanceName(compNode));
    planned = true;
  }

  apply(true);
}

void LookupMergeCmd::undo() { apply(false); }

void LookupMergeCmd::apply(bool forward) {
  comp->setLookupWarning(forward ? warningAfter : warningBefore);
  if (!plan_.changed || applied == forward) return;

  // Told BEFORE the records change, while each item still reports its old
  // bounds -- see the ordering note in SchItemBase.h.
  comp->displayChanged();
  for (QGraphicsItem *child : comp->childItems())
    if (SchItemBase *schItem = dynamic_cast<SchItemBase *>(child))
      schItem->displayChanged();

  const std::vector<NodePtr> &leaving = forward ? plan_.removed : plan_.added;

  if (forward) removedItems.clear();
  for (const NodePtr &node : leaving) {
    QGraphicsItem *item = itemFor(node);
    if (item == nullptr) continue;

    if (forward) removedItems.append(item);
    if (item->scene() != nullptr) item->scene()->removeItem(item);
    item->setParentItem(nullptr);
  }

  sch::progattr::applyPlan(symNode, plan_, forward);

  // Arriving: built the first time, the same items after that.
  if (forward && !built) {
    for (const NodePtr &node : plan_.added)
      if (QGraphicsItem *item =
              sch::render::SchTreeBuilder::buildSymbolChild(node, comp))
        addedItems.append(item);
    built = true;
  } else {
    const QList<QGraphicsItem *> &arriving =
        forward ? addedItems : removedItems;
    for (QGraphicsItem *item : arriving) item->setParentItem(comp);
  }

  applied = forward;

  for (QGraphicsItem *child : comp->childItems()) child->update();
  comp->update();
}
