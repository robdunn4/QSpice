#include "SetNetAlignCmd.h"

#include <QObject>

#include <SchItemNet.h>

// SchRender names used in this file.
using sch::render::SchItemNet;

SetNetAlignCmd::SetNetAlignCmd(SchItemNet *net, int oldAlign, int newAlign,
                               QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Re-anchor Net"), parent), net(net),
      oldAlign(oldAlign), newAlign(newAlign) {}

void SetNetAlignCmd::undo() { net->setGroundAlign(oldAlign); }

void SetNetAlignCmd::redo() { net->setGroundAlign(newAlign); }
