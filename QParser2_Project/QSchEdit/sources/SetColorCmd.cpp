#include "SetColorCmd.h"

#include <QObject>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

SetColorCmd::SetColorCmd(const QList<SchItemBase *> &items, Field field,
                         const QList<int> &oldValues, int newValue,
                         QUndoCommand *parent)
    : QUndoCommand(field == Field::Fill   ? QObject::tr("Fill Color")
                   : field == Field::Text ? QObject::tr("Text Color")
                                          : QObject::tr("Line Color"),
                   parent),
      items(items), field(field), oldValues(oldValues), newValue(newValue) {}

void SetColorCmd::applyOne(SchItemBase *item, int value) {
  if (item == nullptr) return;

  switch (field) {
  case Field::Line:
    item->setLineColorRaw(value);
    return;
  case Field::Fill:
    item->setFillColorRaw(value);
    return;
  case Field::Text:
    item->setTextColorRaw(value);
    return;
  }
}

void SetColorCmd::undo() {
  for (int i = 0; i < items.size() && i < oldValues.size(); ++i)
    applyOne(items[i], oldValues[i]);
}

void SetColorCmd::redo() {
  for (SchItemBase *item : items) applyOne(item, newValue);
}
