#include "SetNetNameCmd.h"

#include <QObject>

#include <SchItemWire.h>

// SchRender names used in this file.
using sch::render::SchItemWire;

SetNetNameCmd::SetNetNameCmd(const QList<SchItemWire *> &wires,
                             const QList<QString>       &oldNames,
                             const QList<QString>       &newNames,
                             QUndoCommand               *parent)
    : QUndoCommand(QObject::tr("Net Names"), parent), wires(wires),
      oldNames(oldNames), newNames(newNames) {}

void SetNetNameCmd::apply(const QList<QString> &names) {
  for (int i = 0; i < wires.size() && i < names.size(); ++i)
    wires[i]->setNetName(names[i]);
}

void SetNetNameCmd::undo() { apply(oldNames); }
void SetNetNameCmd::redo() { apply(newNames); }
