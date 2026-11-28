#include "SetStuffCmd.h"

#include <QObject>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

SetStuffCmd::SetStuffCmd(SchItemBase *item, int oldCode, int newCode,
                         QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Stuffing"), parent), item(item),
      oldCode(oldCode), newCode(newCode) {}

void SetStuffCmd::undo() { item->setStuffCode(oldCode); }
void SetStuffCmd::redo() { item->setStuffCode(newCode); }
