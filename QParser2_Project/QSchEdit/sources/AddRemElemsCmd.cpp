#include "AddRemElemsCmd.h"

#include <QtGlobal> // qWarning

#include <QGraphicsItem>
#include <QGraphicsScene>

#include <optional>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

AddRemElemsCmd::AddRemElemsCmd(QGraphicsScene               *scene,
                               const QList<QGraphicsItem *> &items, Mode mode,
                               const NodePtr &defaultParentNode,
                               QUndoCommand  *parent)
    : QUndoCommand(parent), scene(scene), items(items), mode(mode),
      // Add starts with its elements detached (freshly built, not yet
      // in scene or tree); Remove starts with them attached.
      attached(mode == Mode::Remove) {
  setText(mode == Mode::Add ? QObject::tr("Add Elements")
                            : QObject::tr("Remove Elements"));

  // Captured now, while the nodes still have parents -- after a detach
  // there is nothing left to ask.
  for (QGraphicsItem *item : items) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    const NodePtr      node  = (schItem != nullptr) ? schItem->node() : nullptr;
    const NodePtr      owner = node ? node->parent() : nullptr;
    parentNodes.append(owner ? owner : defaultParentNode);
  }
}

AddRemElemsCmd::~AddRemElemsCmd() {
  // Same ownership rule as AddRemItemsCmd: a QGraphicsItem not in a
  // scene has no owner, so this command deletes its items only when
  // they are detached at the point it dies. The tree nodes are
  // shared_ptr-owned and need no explicit cleanup -- a detached node
  // stays alive exactly as long as this command holds it through the
  // scene item's own node() reference.
  if (attached) return;
  for (QGraphicsItem *item : items) delete item;
}

namespace {

// Whether `node` may go just before `siblings[at]`: the records either
// side of that place are of its kind or belong on that side of it.
bool fitsAt(const std::vector<NodePtr> &siblings, size_t at,
            const NodePtr &node) {
  const int kind = static_cast<int>(node->getEnumID());
  if (at > 0 && static_cast<int>(siblings[at - 1]->getEnumID()) > kind)
    return false;
  return static_cast<int>(siblings[at]->getEnumID()) >= kind;
}

} // namespace

void AddRemElemsCmd::attach() {
  if (attached) return;

  // The scene first, in order; the tree below.
  for (int i = 0; i < items.size(); ++i)
    if (scene != nullptr && items[i]->scene() == nullptr)
      scene->addItem(items[i]);

  // Back where they came out, in REVERSE order: each was detached after
  // those before it, so its index assumes they are gone. Never detached
  // (an Add's first time): last in its run, in order.
  const bool reinsert = (detachedAt.size() == items.size());
  for (int n = 0; n < items.size(); ++n) {
    const int i = reinsert ? static_cast<int>(items.size()) - 1 - n : n;

    // Only if it isn't already there. A paste leaves its items in the
    // scene while the user positions them -- they have to be present
    // for the connectivity passes to see them -- so by the time this
    // command runs the scene half is already done and only the tree
    // half is outstanding.
    SchItemBase *schItem = dynamic_cast<SchItemBase *>(items[i]);
    if (schItem == nullptr) continue;

    const NodePtr node   = schItem->node();
    const NodePtr parent = parentNodes.value(i);

    // An element with no node can be DRAWN but never SAVED -- it has
    // nothing to attach to the document. That used to be skipped in
    // silence, which is how every shape tool lost its output on save for
    // as long as it did. Said out loud now, so the next creation path
    // that forgets a node shows up in the log the first time it is used.
    if (!node && parent)
      qWarning("AddRemElemsCmd: element added with no document node -- it "
               "will be drawn but NOT saved");

    if (!node || !parent) continue;

    // At its index only where that keeps the QPI order -- other commands
    // may have changed the siblings since -- else last in its run.
    const int                   at       = reinsert ? detachedAt.at(i) : -1;
    const std::vector<NodePtr> &siblings = parent->children();
    if (at >= 0 && static_cast<size_t>(at) < siblings.size() &&
        fitsAt(siblings, static_cast<size_t>(at), node))
      siblings[static_cast<size_t>(at)]->addBefore(node);
    else parent->addLast(node);
  }

  // The pins are back: so are the references to them.
  for (SymPinRefs &refs : pinRefs) refs.restore();
  pinRefs.clear();

  attached = true;
}

void AddRemElemsCmd::detach() {
  if (!attached) return;

  // Each symbol losing pins: which pin each of its references names,
  // before they go.
  QList<NodePtr> symbols;
  for (QGraphicsItem *item : items) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    const NodePtr      node = (schItem != nullptr) ? schItem->node() : nullptr;
    if (!node || node->getEnumID() != QPI::PIN) continue;

    const NodePtr owner = node->parent();
    if (owner && owner->getEnumID() == QPI::SYM && !symbols.contains(owner))
      symbols.append(owner);
  }

  pinRefs.clear();
  for (const NodePtr &symNode : symbols) {
    SymPinRefs refs;
    refs.capture(symNode);
    pinRefs.append(refs);
  }

  detachedAt.clear();
  for (QGraphicsItem *item : items) {
    // Only if it is still there -- a gesture may have applied the scene
    // change already so that the connectivity passes could see it, and
    // left this command to own the document-tree half. See
    // SchViewInteract::finishInsertVertex().
    if (scene != nullptr && item->scene() == scene) scene->removeItem(item);

    SchItemBase  *schItem = dynamic_cast<SchItemBase *>(item);
    const NodePtr node    = (schItem != nullptr) ? schItem->node() : nullptr;

    // Where it was, NOW: an earlier one in this list may have shifted it.
    const std::optional<size_t> at =
        node ? node->indexInParent() : std::nullopt;
    detachedAt.append(at.has_value() ? static_cast<int>(at.value()) : -1);

    // detach() returns the node, still alive and now parentless. The
    // scene item keeps its own reference, so nothing is freed and the
    // node can be reattached unchanged.
    if (node) node->detach();
  }

  for (SymPinRefs &refs : pinRefs) refs.retarget();

  attached = false;
}

void AddRemElemsCmd::redo() {
  if (mode == Mode::Add) attach();
  else detach();
}

void AddRemElemsCmd::undo() {
  if (mode == Mode::Add) detach();
  else attach();
}
