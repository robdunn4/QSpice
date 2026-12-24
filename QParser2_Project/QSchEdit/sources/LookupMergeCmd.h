#pragma once

#include <QList>
#include <QString>
#include <QUndoCommand>

#include <ItemTree.h>
#include <LookupMerge.h>

class QGraphicsItem;

namespace sch::render {
class SchItemComp;
}

// Rebuilds a placed component's LOOKUPs (LookupMerge.h) as one undo step,
// records and graphics together: the records a LOOKUP brought in before
// are taken out with their graphics, the new ones added with theirs, and
// pins changed in place.
//
// Usually a CHILD of the command that changed a multiple-choice attribute,
// after it -- so the rebuild is worked out on the FIRST redo, once the new
// selection is in the record, and the same plan is used from then on.
//
// Graphics taken out are kept, not deleted, so undo puts back the very
// items other commands may still refer to; whichever set is out of the
// scene when the command goes is deleted with it.
class LookupMergeCmd : public QUndoCommand {
public:
  explicit LookupMergeCmd(sch::render::SchItemComp *component,
                          QUndoCommand             *parent = nullptr);
  ~LookupMergeCmd() override;

  void undo() override;
  void redo() override;

  // What the rebuild found, once redo() has run.
  const sch::progattr::LookupPlan &plan() const { return plan_; }

protected:
  void apply(bool forward);

  QGraphicsItem *itemFor(const NodePtr &node) const;

  sch::render::SchItemComp *comp = nullptr;
  NodePtr                   compNode;
  NodePtr                   symNode;

  sch::progattr::LookupPlan plan_;
  bool                      planned = false;
  bool                      applied = false;
  bool                      built   = false; // the added items exist

  QList<QGraphicsItem *> removedItems; // for plan_.removed, while applied
  QList<QGraphicsItem *> addedItems;   // for plan_.added

  QString warningBefore;
  QString warningAfter;
};
