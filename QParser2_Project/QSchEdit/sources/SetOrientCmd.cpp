#include "SetOrientCmd.h"

#include <QObject>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

SetOrientCmd::SetOrientCmd(SchItemBase *item, int oldOrient, int newOrient,
                           QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Rotate"), parent), item(item),
      oldOrient(oldOrient), newOrient(newOrient) {}

void SetOrientCmd::undo() { item->setOrientCode(oldOrient); }

void SetOrientCmd::redo() { item->setOrientCode(newOrient); }
