#include "SetLineStyleCmd.h"

#include <QObject>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

SetLineStyleCmd::SetLineStyleCmd(const QList<SchItemBase *> &items, Field field,
                                 const QList<int> &oldValues, int newValue,
                                 QUndoCommand *parent)
    : QUndoCommand(field == Field::Width ? QObject::tr("Line Width")
                                         : QObject::tr("Line Style"),
                   parent),
      items(items), field(field), oldValues(oldValues), newValue(newValue) {}

void SetLineStyleCmd::applyOne(SchItemBase *item, int value) {
  if (item == nullptr) return;

  if (field == Field::Width) item->setLineWidth(value);
  else item->setLineType(value);
}

void SetLineStyleCmd::undo() {
  for (int i = 0; i < items.size() && i < oldValues.size(); ++i)
    applyOne(items[i], oldValues[i]);
}

void SetLineStyleCmd::redo() {
  for (SchItemBase *item : items) applyOne(item, newValue);
}
