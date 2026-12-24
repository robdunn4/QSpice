#pragma once

#include <QPointF>
#include <QString>

#include <memory>

#include <ArgUtils.h>
#include <SchItemBase.h> // SchTextEditInfo (held by value below)

#include "EditTextSessionCmd.h"
#include "InteractActivity.h"

class SchEditText;

namespace sch::render {
class SchItemText;
}

// The inline text editor is open -- on a text element (a directive, a
// comment, a net label) or on a component's attribute label. See
// InteractActivity.
//
//   keys          the editor's: typing, caret movement, selection; Enter
//                 commits, Escape cancels
//   left click    inside the box places the caret or drags a selection;
//                 on an anchor decoration re-anchors the text; anywhere
//                 else commits, and then is an ordinary click
//   double-click  inside the box selects the word
//   right click   outside the box cancels; inside it opens the editing
//                 menu
//
// Ended from outside -- another activity starting -- the edit is
// committed, as a click elsewhere commits it. Either way it ends by
// itself, and the activity with it.
//
// The editor session -- SchEditText and the element's state when it
// opened -- is this activity's. The whole session is ONE undo step when
// it commits (EditTextSessionCmd), and leaves nothing when canceled.
//
// On a NEW text (the Text and Comment tools -- see setCreating()) the
// element is not in the document while it is edited. Committing adds it,
// with its final text, as one step ("Add Text"), empty text becoming
// "???" as for any edit; canceling discards it. Never two steps, and
// never an empty -- invisible -- text left behind.
class TextEditActivity : public InteractActivity {
public:
  // The editor opened on `element`'s own text, or on the attribute label
  // or block pin `label` (positioned over its displayed center, edited
  // horizontally). Null when the element's text is not editable inline.
  static std::shared_ptr<TextEditActivity>
  openOn(SchViewInteract &owner, sch::render::SchItemBase *element);
  static std::shared_ptr<TextEditActivity>
  openOnLabel(SchViewInteract &owner, sch::render::SchItemBase *label);

  explicit TextEditActivity(SchViewInteract &owner) : InteractActivity(owner) {}

  Kind kind() const override { return Kind::TextEdit; }
  void end() override { commit(); }
  bool mousePress(QMouseEvent *event) override;
  bool mouseMove(QMouseEvent *event) override;
  bool mouseRelease(QMouseEvent *event) override;
  bool mouseDoubleClick(QMouseEvent *event) override;
  bool keyPress(QKeyEvent *event) override;
  bool busy() const override { return true; }
  void restoreCursor() override;

  QList<QGraphicsItem *> items() const override;

  SchEditText              *editor() const { return box; }
  sch::render::SchItemBase *element() const { return item; }

  // The element is new, in the scene but not yet in the document: the
  // commit adds it as one undo step named `undoText`.
  void setCreating(const QString &undoText) { createText = undoText; }

  // Ends the session: the change recorded as one undo step, or every
  // change put back. Either way the editor goes and the element shows
  // again.
  void commit();
  void cancel();

protected:
  // Removes the editor, shows the element again, and finishes.
  void destroy();

  sch::render::SchItemBase *item = nullptr; // hidden while edited
  SchEditText              *box  = nullptr;

  // The element's whole editable state when editing began -- text,
  // anchor point and alignment: the comparison that decides whether
  // committing pushes a command at all, and the value it reverts to.
  sch::render::SchTextEditInfo textOrig;

  // ...and its orientation, font size and comment flag as well.
  SchTextSession sessionOrig;

  // On an attribute label or a pin label. The editor is positioned over
  // the label's displayed center in SCENE coordinates, which is not where
  // the label lives, so its reported anchor is never written back -- the
  // label keeps its own; see commit().
  bool onLabel = false;

  // Set for a new element -- see setCreating(). Empty otherwise.
  QString createText;
};
