#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <ItemTree.h>
#include <LookupMerge.h>

class QGraphicsItem;

// LOOKUP symbols in a schematic: where their second-level symbols come
// from, and rebuilding them on records alone (on open, and for a symbol
// about to be placed). The merge itself is SchProgAttr's (LookupMerge.h);
// LookupMergeCmd does it as an undoable step for a component already on
// the sheet.
//
// For now (Robert, 2026-12-03):
//   - second-level symbols come from QSpice's own Repository folder only;
//     user-specified folders may follow
//   - every LOOKUP symbol is rebuilt when a schematic is opened, as
//     QSpice does it -- which means a symbol already merged cannot be
//     passed to someone without the Repository folder; to be reconsidered
namespace SchLookup {

// <QSpice installation>\Repository; empty if QSpice was not found.
QString repositoryPath();

// Where LOOKUPs read their files: the Repository. Nothing else is read --
// a placed symbol never depends on its .qsym (Robert, 2026-12-03).
sch::progattr::LookupSource sourceFor();

// The component's name, as its first text gives it ("SPDT1").
QString instanceName(const NodePtr &compNode);

// What a rebuild of many components did.
struct Report {
  QStringList changed;  // one line per component whose records changed
  QStringList problems; // one line per LOOKUP that could not be resolved
  QStringList notes;    // one line per component whose pin count changed

  // Per component node, the text for its badge (empty: none).
  QHash<const TreeNode *, QString> warnings;

  bool any() const {
    return !changed.isEmpty() || !problems.isEmpty() || !notes.isEmpty();
  }
};

// Rebuilds the LOOKUPs of every component under `root` -- a schematic, or
// one component -- on the records alone, with no undo: for a document
// being opened or a symbol about to be placed.
Report rebuildAll(const NodePtr &root);

// Gives each component among `items` (and their children) the badge
// `report` holds for it.
void showWarnings(const QList<QGraphicsItem *> &items, const Report &report);

// The badge text for a plan: its problems, one per line. Empty if none.
QString warningFor(const sch::progattr::LookupPlan &plan,
                   const QString                   &instance);

} // namespace SchLookup
