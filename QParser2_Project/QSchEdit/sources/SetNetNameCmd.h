#pragma once

#include <QList>
#include <QString>
#include <QUndoCommand>

namespace sch::render {
class SchItemWire;
}

// Undo/redo for the net names assigned by net extraction.
//
// ONE command for the whole pass rather than one per wire: extraction
// renames every wire it touches as a single consequence of one edit, and
// undoing half of that would leave the schematic describing a set of
// nets that never existed.
class SetNetNameCmd : public QUndoCommand {
public:
  SetNetNameCmd(const QList<sch::render::SchItemWire *> &wires,
                const QList<QString> &oldNames, const QList<QString> &newNames,
                QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  void apply(const QList<QString> &names);

  QList<sch::render::SchItemWire *> wires;
  QList<QString>                    oldNames;
  QList<QString>                    newNames;
};
