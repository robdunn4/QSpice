#include "SetNetPortCmd.h"

#include <QObject>

#include <SchItemNet.h>

// SchRender names used in this file.
using sch::render::SchItemNet;

SetNetPortCmd::SetNetPortCmd(SchItemNet *net, bool wasPort, bool isPort,
                             QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Port"), parent), net(net), wasPort(wasPort),
      isPort(isPort) {}

void SetNetPortCmd::undo() {
  if (net != nullptr) net->setPort(wasPort);
}

void SetNetPortCmd::redo() {
  if (net != nullptr) net->setPort(isPort);
}
