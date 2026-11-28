#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemBase;
}

// Undo/redo for one element's stored ORIENTATION code.
//
// Only elements that HAVE one -- a component, or a text element whose
// rotateAlign carries a rotation. A wire is rotated by moving its
// endpoints and needs no such command.
class SetOrientCmd : public QUndoCommand {
public:
  SetOrientCmd(sch::render::SchItemBase *item, int oldOrient, int newOrient,
               QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemBase *item;
  int                       oldOrient;
  int                       newOrient;
};
