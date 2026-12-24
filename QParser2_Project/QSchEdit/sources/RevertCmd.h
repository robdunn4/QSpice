#pragma once

#include <QList>
#include <QUndoCommand>

#include <ItemTree.h>

class QGraphicsItem;
class SchView;

// Revert, as one UNDOABLE step (Robert, 2026-11-16): the document is
// swapped for the file as it is on disk -- read fresh, its scene built
// anew -- and one Undo brings back exactly what was there before, after
// which the earlier steps undo as if the revert had not happened.
//
// That is why the document's items are SET ASIDE, never rebuilt: the
// steps below this one hold pointers to those very items (and their
// tree nodes), so only the same objects can be put back. Whichever set is
// out of the scene is this command's to delete.
//
// The view's zoom and position are left alone either way.
class RevertCmd : public QUndoCommand {
public:
  // `fileTree` and `fileItems`: the file as read, and the top-level items
  // built from it (not yet in any scene). The document's current tree
  // and items are taken from `view` on the first redo().
  //
  // `text` is the undo text: "Revert" if empty.  Paste uses the same swap
  // to fill a new, empty symbol with a whole pasted one ("Paste Symbol").
  RevertCmd(SchView *view, ItemTree fileTree,
            const QList<QGraphicsItem *> &fileItems,
            const QString &text = QString(), QUndoCommand *parent = nullptr);
  ~RevertCmd() override;

  void redo() override;
  void undo() override;

protected:
  SchView *view;

  ItemTree               fileTree;
  QList<QGraphicsItem *> fileItems;
  ItemTree               docTree;  // the document before the revert
  QList<QGraphicsItem *> docItems; // its top-level items
  bool                   reverted = false;

  // Takes `out` out of the scene, puts `in` into it, and makes `tree` the
  // view's: selection, highlight and junction baseline follow.
  void swap(const QList<QGraphicsItem *> &out, const QList<QGraphicsItem *> &in,
            const ItemTree &tree);
};
