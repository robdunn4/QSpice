#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemNet;
}

// Whether a net label is a PORT -- a name whose scope is the whole
// netlist rather than one sheet.
//
// Nothing about the schematic changes but the drawing: same record, same
// connectivity, same naming. Only netType moves between 0 and 1.
class SetNetPortCmd : public QUndoCommand {
public:
  SetNetPortCmd(sch::render::SchItemNet *net, bool wasPort, bool isPort,
                QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemNet *net     = nullptr;
  bool                     wasPort = false;
  bool                     isPort  = false;
};
