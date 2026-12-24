#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemBase;
}

// Undo/redo for a text element's font size multiplier.
class SetFontSizeCmd : public QUndoCommand {
public:
  SetFontSizeCmd(sch::render::SchItemBase *item, double oldSize, double newSize,
                 QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemBase *item;
  double                    oldSize;
  double                    newSize;
};
