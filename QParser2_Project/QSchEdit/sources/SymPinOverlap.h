#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUndoCommand>
#include <functional>

#include <ArgUtils.h> // Point
#include <ItemTree.h>

class AddRemElemsCmd;
class QGraphicsItem;
class QGraphicsScene;
class QWidget;

// Allow Overlapping Pins, for a symbol (QSpice's Symbol Editor has it on
// the canvas menu). Tested in QSpice 2026-12-03: the option is on for
// every symbol opened and is never saved; while it is off, pins at the
// same connection point are merged into one, the others deleted. In
// QSpice the merge waits for the next change of any kind (an Undo too,
// so a merged pin cannot be got back). Here, by decision (Robert,
// 2026-12-03):
//   - turning the option off merges at once, in the same undo step as
//     the change of the option
//   - while it is off, an edit that brings pins together merges them in
//     that edit's own undo step (see SchViewInteract::commandPushed())
//   - a new pin is not placed on another (SchViewInteract::addSymPinAt())
//   - Undo and Redo restore exactly: while the option is off no recorded
//     state has overlapping pins, so there is nothing to merge
// Of the pins at a point, the one kept is one the edit did not move, else
// the first in record order; it keeps its place in the pin list.
//
// A symbol's pins are always connected wherever they are: in a schematic
// each pin is a port of its own, overlapping or not (QSpice netlists
// both).
namespace SymPinOverlap {

// Where each top-level pin in `scene` is, by record.
using Places = QHash<const TreeNode *, Point>;
Places places(QGraphicsScene *scene);

// What merging the overlapping pins in `scene` takes out. `before` is
// where pins were before the edit: a pin found elsewhere, or not in it at
// all, is one the edit moved or added.
struct Merge {
  QList<QGraphicsItem *> removed;
  QStringList            lines; // "Removed BRAVO (overlapped ALPHA)"
};
Merge plan(QGraphicsScene *scene, const Places &before = Places());

// The notice for a merge of `count` pins: "Pins Merged (2)".
QString mergedNotice(int count);

} // namespace SymPinOverlap

// Changing Allow Overlapping Pins as an undo step. Turning it off takes
// out the overlapping pins in the same step.
class SetPinOverlapCmd : public QUndoCommand {
public:
  // `setFlag` sets the option where it is kept; `noticeHost` shows the
  // timed notice; `report` takes the status-bar line.
  SetPinOverlapCmd(bool allow, QGraphicsScene *scene, QWidget *noticeHost,
                   std::function<void(bool)>            setFlag,
                   std::function<void(const QString &)> report,
                   QUndoCommand                        *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  void show(bool allowNow, bool merging) const;

  bool                                 allow;
  QWidget                             *host;
  std::function<void(bool)>            setFlag;
  std::function<void(const QString &)> report;
  int                                  mergedCount = 0;
  QString                              mergedLines;
};
