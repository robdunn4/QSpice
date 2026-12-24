#include "EditTextSessionCmd.h"

#include <QObject>
#include <QtGlobal> // qWarning

#include <SchItemText.h>

// SchRender names used in this file.
using sch::render::SchItemBase;
using sch::render::SchItemText;

EditTextSessionCmd::EditTextSessionCmd(SchItemBase          *item,
                                       const SchTextSession &before,
                                       const SchTextSession &after,
                                       QUndoCommand         *parent)
    : QUndoCommand(QObject::tr("Edit Text"), parent), item(item),
      before(before), after(after) {}

void EditTextSessionCmd::apply(const SchTextSession &state) {
  if (item == nullptr) return;

  // Never apply an uncaptured snapshot: it would blank the text and
  // hide it. Loud, because reaching here means a session was committed
  // without its starting state ever being recorded.
  if (!state.captured) {
    qWarning("EditTextSessionCmd: refusing to apply an uncaptured text "
             "session -- this would have blanked and hidden the element");
    return;
  }

  // Orientation and size FIRST: applyTextEdit() lays the element out,
  // and laying out against the wrong orientation would place the anchor
  // from the wrong frame.
  if (state.orientCode >= 0) item->setOrientCode(state.orientCode);
  if (state.textColor >= 0) item->setTextColorRaw(state.textColor);

  if (state.fontSize > 0.0) item->setFontSize(state.fontSize);

  if (state.hasComment)
    if (SchItemText *text = dynamic_cast<SchItemText *>(item))
      text->setComment(state.comment);

  item->applyTextEdit(state.info);
}

void EditTextSessionCmd::undo() { apply(before); }
void EditTextSessionCmd::redo() { apply(after); }
