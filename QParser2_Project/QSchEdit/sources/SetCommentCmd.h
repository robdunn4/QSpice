#pragma once

#include <QUndoCommand>

namespace sch::render {
class SchItemText;
}

// Undo/redo for the comment flag on a text element -- the single bit
// that separates a SPICE directive from a comment.
class SetCommentCmd : public QUndoCommand {
public:
  SetCommentCmd(sch::render::SchItemText *item, bool oldComment,
                bool newComment, QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  sch::render::SchItemText *item;
  bool                      oldComment;
  bool                      newComment;
};
