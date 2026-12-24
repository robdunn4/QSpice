#include "SetNetDescCmd.h"

#include <QObject>

#include <SchItemNet.h>

// SchRender names used in this file.
using sch::render::SchItemNet;

SetNetDescCmd::SetNetDescCmd(SchItemNet *net, const QString &before,
                             const QString &after, QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Description"), parent), net(net),
      before(before), after(after) {}

void SetNetDescCmd::undo() {
  if (net != nullptr) net->setNetDesc(before);
}

void SetNetDescCmd::redo() {
  if (net != nullptr) net->setNetDesc(after);
}
