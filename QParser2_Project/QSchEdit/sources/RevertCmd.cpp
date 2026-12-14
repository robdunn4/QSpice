#include "RevertCmd.h"

#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QObject>
#include <QSet>

#include <SchItemBase.h>

#include "SchConnect.h"
#include "SchView.h"

// SchRender names used in this file.
using sch::render::SchItemBase;

namespace {

// The view's DOCUMENT items: top-level items built from the records
// directly under its tree's root -- not handles, guides or other
// overlays.
QList<QGraphicsItem *> documentItems(const SchView *view) {
  QList<QGraphicsItem *> found;

  const NodePtr root = view->tree().root();
  if (root == nullptr || view->scene() == nullptr) return found;

  QSet<const TreeNode *> records;
  for (const NodePtr &child : root->children()) records.insert(child.get());

  for (QGraphicsItem *item : view->scene()->items()) {
    if (item->parentItem() != nullptr) continue;

    const SchItemBase *base = dynamic_cast<const SchItemBase *>(item);
    if (base == nullptr || base->node() == nullptr) continue;
    if (records.contains(base->node().get())) found.append(item);
  }
  return found;
}

} // namespace

RevertCmd::RevertCmd(SchView *view, ItemTree fileTree,
                     const QList<QGraphicsItem *> &fileItems,
                     const QString &text, QUndoCommand *parent)
    : QUndoCommand(text.isEmpty() ? QObject::tr("Revert") : text, parent),
      view(view), fileTree(std::move(fileTree)), fileItems(fileItems) {}

RevertCmd::~RevertCmd() {
  // The set out of the scene is ours.
  const QList<QGraphicsItem *> &aside = reverted ? docItems : fileItems;
  for (QGraphicsItem *item : aside) delete item;
}

void RevertCmd::redo() {
  // The document as it stands now -- first time only: after an undo it
  // is already held.
  if (docItems.isEmpty() && docTree.root() == nullptr) {
    docTree  = view->tree();
    docItems = documentItems(view);
  }

  swap(docItems, fileItems, fileTree);
  reverted = true;
}

void RevertCmd::undo() {
  swap(fileItems, docItems, docTree);
  reverted = false;
}

void RevertCmd::swap(const QList<QGraphicsItem *> &out,
                     const QList<QGraphicsItem *> &in, const ItemTree &tree) {
  QGraphicsScene *scene = view->scene();
  if (scene == nullptr) return;

  // Nothing may point into the set going out: no selection (its handles
  // and the property pane follow), no highlighted net.
  scene->clearSelection();
  view->highlightNet(nullptr, false);

  for (QGraphicsItem *item : out)
    if (item->scene() == scene) scene->removeItem(item);
  for (QGraphicsItem *item : in)
    if (item->scene() == nullptr) scene->addItem(item);

  view->setTree(tree);
  view->invalidateNetModel();

  // Junctions are measured from the wiring as it now stands -- as on
  // load.
  SchConnect::setJunctionBaseline(scene, view->tree().root());
  scene->update();
}
