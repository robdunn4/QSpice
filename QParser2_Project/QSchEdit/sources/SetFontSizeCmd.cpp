#include "SetFontSizeCmd.h"

#include <QObject>

#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

SetFontSizeCmd::SetFontSizeCmd(SchItemBase *item, double oldSize,
                               double newSize, QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Font Size"), parent), item(item),
      oldSize(oldSize), newSize(newSize) {}

void SetFontSizeCmd::undo() { item->setFontSize(oldSize); }

void SetFontSizeCmd::redo() { item->setFontSize(newSize); }
