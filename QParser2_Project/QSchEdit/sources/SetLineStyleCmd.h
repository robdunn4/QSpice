#pragma once

#include <QList>
#include <QUndoCommand>

namespace sch::render {
class SchItemBase;
}

// Line WIDTH or line TYPE across a selection, as one undo step.
//
// One command rather than one per element: choosing a width from the
// menu is a single act however many elements are selected, and undoing
// it element by element would be tedious and surprising.
//
// Width and type share a command because they share everything else --
// the same records, the same menu, the same selection. Which one is
// being changed is carried by `field`.
class SetLineStyleCmd : public QUndoCommand {
public:
  enum class Field { Width, Type };

  SetLineStyleCmd(const QList<sch::render::SchItemBase *> &items, Field field,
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
