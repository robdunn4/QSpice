#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemPin;
}

// Undo/redo for a DLL block port's direction and data type: the pin
// record's whole ArgPinInfo value, before and after.
class SetPortTypeCmd : public QUndoCommand {
public:
  SetPortTypeCmd(sch::render::SchItemPin *pin, int oldInfo, int newInfo,
                 QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemPin *pin;
  int                      oldInfo;
  int                      newInfo;
};
