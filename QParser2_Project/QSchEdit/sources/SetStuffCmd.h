#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemBase;
}

// Whether a component is stuffed, as an undo step.
//
// ArgStuff: 0 normal, 1 do not stuff, 2 stuff with a jumper.
class SetStuffCmd : public QUndoCommand {
public:
  SetStuffCmd(sch::render::SchItemBase *item, int oldCode, int newCode,
              QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemBase *item;
  int                       oldCode;
  int                       newCode;
};
