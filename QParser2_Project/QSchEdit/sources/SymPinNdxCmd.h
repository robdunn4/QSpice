#pragma once

#include <QUndoCommand>

#include <ItemTree.h>

class QGraphicsItem;

// A symbol graphic's ASSOCIATED PIN -- its record's pin index
// (ArgPinNdx; see SymPinAssocDlg) -- as one undo step.
class SymPinNdxCmd : public QUndoCommand {
public:
  // `record`: the graphic's node; `item`: what draws it, redrawn after.
  SymPinNdxCmd(const NodePtr &record, QGraphicsItem *item, int newIndex,
               QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  void apply(int index);

  NodePtr        node;
  QGraphicsItem *drawn;
  int            oldIndex = -1;
  int            newIndex;
};
