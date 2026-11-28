#pragma once

#include <QList>
#include <QUndoCommand>

namespace sch::render {
class SchItemBase;
}

// A color change across a selection, as one undo step.
//
// Values are RAW ArgColor ints, so a change from "default" to a custom
// color and back is a change of MODE, not just of RGB -- and undo
// restores the mode with it.
class SetColorCmd : public QUndoCommand {
public:
  enum class Field { Line, Fill, Text };

  SetColorCmd(const QList<sch::render::SchItemBase *> &items, Field field,
              const QList<int> &oldValues, int newValue,
              QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  void applyOne(sch::render::SchItemBase *item, int value);

  QList<sch::render::SchItemBase *> items;
  Field                             field;
  QList<int>                        oldValues;
  int                               newValue;
};
