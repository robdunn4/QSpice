#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemNet;
}

// Undo/redo for one net item's alignment change.
//
// Serves both roles the alignment plays: a ground symbol's orientation
// and a net label's anchor corner. Both are the same stored field.
//
// This writes to the MODEL -- rotateAlign is a stored field, so a
// reorientation changes the file. It therefore has to be undoable and
// has to travel inside whatever gesture caused it, exactly like a wire
// split or merge.
class SetNetAlignCmd : public QUndoCommand {
public:
  SetNetAlignCmd(sch::render::SchItemNet *net, int oldAlign, int newAlign,
                 QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemNet *net;
  int                      oldAlign;
  int                      newAlign;
};
