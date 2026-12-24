#include "SetCommentCmd.h"

#include <QObject>

#include <SchItemText.h>

// SchRender names used in this file.
using sch::render::SchItemText;

SetCommentCmd::SetCommentCmd(SchItemText *item, bool oldComment,
                             bool newComment, QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Toggle Comment"), parent), item(item),
      oldComment(oldComment), newComment(newComment) {}

void SetCommentCmd::undo() { item->setComment(oldComment); }

void SetCommentCmd::redo() { item->setComment(newComment); }
