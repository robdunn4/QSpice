#pragma once

#include <QUndoCommand>

#include <ArgUtils.h>

namespace sch::render {
class SchItemBase;
}

// Undo/redo command for a single control-point drag during live-edit
// (SchViewInteract). Each drag (press-drag-release on one handle) is
// its own command, pushed when the drag is released -- matching how
// MoveItemsCmd captures one whole move-drag rather than per-frame
// deltas, and keeping each undo/redo step corresponding to one
// user-visible drag gesture.
class EditControlPointCmd : public QUndoCommand {
public:
  EditControlPointCmd(sch::render::SchItemBase *item, int index, Point oldValue,
                      Point newValue, QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemBase *item;
  int                       index;
  Point                     oldValue;
  Point                     newValue;
};
