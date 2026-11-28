#pragma once

#include <QString>
#include <QUndoCommand>

namespace sch::render {
class SchItemNet;
}

// A net's description, as an undo step.
class SetNetDescCmd : public QUndoCommand {
public:
  SetNetDescCmd(sch::render::SchItemNet *net, const QString &before,
                const QString &after, QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemNet *net = nullptr;
  QString                  before;
  QString                  after;
};
