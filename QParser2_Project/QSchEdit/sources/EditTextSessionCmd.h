#pragma once

#include <QUndoCommand>

#include <SchItemBase.h>

// Everything one text-editing session changed, as ONE undo step.
//
// A session can alter the text, the anchor, the alignment, the
// orientation, the font size and the comment flag -- and the user thinks
// of all of it as "that edit". Pushing a command per property would make
// them undo one at a time, in an order nobody chose.
//
// Not a QUndoStack MACRO, which would be the obvious way: a macro cannot
// be undone while it is open, so Escape -- which must roll the whole
// session back -- has no way to use one, and closing a macro early
// leaves the abandoned work on the stack as REDOABLE. So changes apply
// directly to the element during the session, and this command carries
// the before and after snapshots. Escape restores the "before" and
// pushes nothing at all.
struct SchTextSession {
  // False on a default-constructed snapshot -- one that was never
  // filled in by captureTextSession().
  //
  // Applying such a snapshot writes EMPTY text with alignment 0/0,
  // which for a symbol's text means blank AND invisible. That is a
  // distinctive enough failure to be worth refusing outright rather
  // than letting it reach the document.
  bool captured = false;

  sch::render::SchTextEditInfo info;

  int    orientCode = -1; // -1 where the element has none
  double fontSize   = 0.0;
  int    textColor  = -1; // raw; -1 where the element has none
  bool   comment    = false;
  bool   hasComment = false; // only text elements have the flag
};

class EditTextSessionCmd : public QUndoCommand {
public:
  EditTextSessionCmd(sch::render::SchItemBase *item,
                     const SchTextSession &before, const SchTextSession &after,
                     QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  void apply(const SchTextSession &state);

  sch::render::SchItemBase *item;
  SchTextSession            before;
  SchTextSession            after;
};
