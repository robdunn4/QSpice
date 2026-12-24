#include "SetPortTypeCmd.h"

#include <QObject>

#include <SchItemPin.h>

// SchRender names used in this file.
using sch::render::SchItemPin;

SetPortTypeCmd::SetPortTypeCmd(SchItemPin *pin, int oldInfo, int newInfo,
                               QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Port Type"), parent), pin(pin),
      oldInfo(oldInfo), newInfo(newInfo) {}

void SetPortTypeCmd::undo() { pin->setPinInfoRaw(oldInfo); }

void SetPortTypeCmd::redo() { pin->setPinInfoRaw(newInfo); }
