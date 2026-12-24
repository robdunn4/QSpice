#pragma once

#include <QList>
#include <QUndoCommand>

#include <ItemTree.h>

#include "SymPinRefs.h"

class QGraphicsItem;
class QGraphicsScene;

// Adds or removes whole ELEMENTS -- scene item and document-tree node
// together.
//
// Replaces an earlier scene-only command (AddRemItemsCmd), which was
// fine while nothing it handled had to survive a Save. Editing now
// creates and destroys real elements -- splitting a wire replaces one
// with two, a junction appears and disappears with the wires under it,
// cut removes components -- and those must exist in the tree, because
// the tree is what Save writes. A scene-only add would look right on
// screen and vanish on reload.
//
// The two halves must move as one. Removing from the scene but not the
// tree leaves an invisible element in the saved file; the reverse
// leaves a visible element that isn't in it.
//
// ORDERING on undo: a detached node goes back at the index it came out
// of, so a save after undo writes the records in their original order.
// That order MEANS something in a symbol -- its pins' order is its port
// order, its texts' order says which is the refdes -- and a symbol's pin
// references follow its pins (SymPinRefs). A node never detached (an
// Add's first time) goes last in its QPI-sorted run.
class AddRemElemsCmd : public QUndoCommand {
public:
  enum class Mode { Add, Remove };

  // defaultParentNode is the container to attach nodes under when they
  // have no parent of their own -- which is the case for Mode::Add,
  // where the elements are freshly built and detached. For Mode::Remove
  // each node's existing parent is captured instead and this is
  // ignored.
  AddRemElemsCmd(QGraphicsScene *scene, const QList<QGraphicsItem *> &items,
                 Mode mode, const NodePtr &defaultParentNode = nullptr,
                 QUndoCommand *parent = nullptr);
  ~AddRemElemsCmd() override;

  void undo() override;
  void redo() override;

protected:
  void attach();
  void detach();

  QGraphicsScene        *scene;
  QList<QGraphicsItem *> items;

  // Parent node each element hangs from, captured so a detached node
  // can be put back under the same container.
  QList<NodePtr> parentNodes;

  // Where each node was among its parent's children as it was detached,
  // -1 for none -- parallel to `items`. Empty until the first detach.
  QList<int> detachedAt;

  // The pin references of each symbol that lost pins, while detached.
  QList<SymPinRefs> pinRefs;

  Mode mode;
  bool attached;
};
