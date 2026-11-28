#include "EditControlPointCmd.h"

#include <QObject>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

EditControlPointCmd::EditControlPointCmd(SchItemBase *item, int index,
                                         Point oldValue, Point newValue,
                                         QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Edit Control Point"), parent), item(item),
      index(index), oldValue(oldValue), newValue(newValue) {}

void EditControlPointCmd::undo() { item->setControlPoint(index, oldValue); }

void EditControlPointCmd::redo() { item->setControlPoint(index, newValue); }
