#pragma once

#include <functional>

#include <QColor>
#include <QFont>
#include <QGraphicsItem>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QStringList>

#include <SchItemBase.h> // SchTextEditInfo

class QKeyEvent;
class SchEditAnchor;
class SchEditTextCtx;

// Inline text editor drawn directly on the canvas during live-edit: the
// real element is hidden and this stands in for it, overlaying the same
// position at the same initial size, then growing/shrinking with the
// text while staying bound to the alignment (anchor) point.
//
// Replaces the previous QLineEdit-in-a-QGraphicsProxyWidget approach,
// which couldn't do any of what the spec actually asks for: a proxied
// widget lays out in widget pixels, not scene units, so it can't size
// itself to the text as QSpice renders it, can't host scene-coordinate
// anchor decorations, and gives no control over caret/selection
// rendering. Doing the text layout, caret, and selection by hand is the
// price of matching the rest of the canvas.
//
// NOT a QObject, deliberately: no signals means no moc, avoiding the
// per-file moc configuration SchEditLineEdit needed (and the LNK2019
// that came with forgetting it). Events are driven explicitly by
// SchViewInteract instead -- the same pattern SchEditHandle already
// uses for control-point drags, and for the same reason: explicit
// driving is what makes Escape-to-cancel and commit-on-click-elsewhere
// possible.
//
// COORDINATE FRAME: pos() is the element's anchor point in model
// coordinates, and the item carries a (1,-1) scale to counteract
// SchView's view-level Y-flip -- exactly as SchItemText/SchItemNet's
// own paint() does locally. So inside this item, Y is DOWN (Qt's native
// sense) and the origin is the anchor point, which is precisely the
// frame alignedTextRect() already returns rects in. That's what lets
// the edit box reuse the shared layout code and land exactly on top of
// the text it's replacing.
class SchEditText : public QGraphicsItem {
public:
  // What a key press did, reported back to SchViewInteract (which owns
  // the live-edit session and is the only thing that can end it).
  enum class KeyResult {
    Ignored, // not a key this editor cares about; pass it along
    Handled, // consumed, editing continues
    Commit,  // Enter: apply changes and end editing
    Cancel   // Escape: discard changes and end editing
  };

  SchEditText(const SchEditTextCtx               *ctx,
              const sch::render::SchTextEditInfo &info,
              QGraphicsItem                      *parent = nullptr);
  ~SchEditText() override;

  // Current buffer contents. The model is NOT touched while editing --
  // SchViewInteract reads this once, on commit, and pushes a single
  // EditTextSessionCmd if it differs from what editing started with.
  //
  // As DISPLAYED: with Raw Attributes off, without overbar markers --
  // see `bars`. editedInfo() gives the raw form.
  const QString &text() const noexcept { return text_; }

  // Whether overbars are edited as bars -- Raw Attributes was off when
  // the editor opened. Invert OverBar is offered only then: in Raw mode
  // the markers are ordinary characters, typed and deleted as such.
  bool editsOverbars() const noexcept { return barMode; }

  QRectF boundingRect() const override;

  // True if the given scene position falls inside the edit box itself
  // (used to tell "click inside, move the caret" from "click outside,
  // commit and exit").
  bool containsScenePos(const QPointF &scenePos) const;

  // The edited state as it now stands -- text plus anchor/alignment, so
  // an anchor move made during the session is committed along with the
  // text. color/fontPixelSize come straight back out unchanged.
  // For editing a component's attribute text, or a pin's label.
  //
  // Such a label may be rotated or mirrored with its symbol, and editing
  // it in that orientation is awkward to read and to click in. Instead
  // the label is hidden and the editor appears HORIZONTAL, hanging from
  // the label's anchor by the alignment the label SHOWS -- where the
  // anchor sits on it as drawn: at its left end the box grows to the
  // right, at its right end to the left, in its middle both ways. An
  // upright label is covered exactly, and grows as it will.
  //
  // The anchor grid still shows the STORED alignment, and clicking a
  // different one changes the alignment WITHOUT moving pt1: only the way
  // the label hangs off its point is edited. From then on the box hangs
  // by the alignment chosen; the label takes it when the editor closes
  // and it is redrawn in the symbol's orientation.
  void setShownAlign(int shownAlignH, int shownAlignV);

  // The edited label's TRUE anchor, in scene coordinates -- where the box
  // hangs from once the anchor is changed.
  void setLabelAnchor(const Point &sceneAnchor);

  // Called when the CENTER anchor is picked where it hides the text (a
  // pin label): the owner asks the user, and calls acceptCenterAnchor()
  // if they agree.
  std::function<void()> centerAnchorCb;

  // Re-sizes the editor's font in place, keeping the text, the caret
  // and the selection. Used when the font size is changed from the
  // context menu WHILE editing -- otherwise the element behind would
  // change size and the text being typed would not.
  void setFontPixelSize(double pixelSize);

  // Re-colors the editor's text in place: the text color changed from the
  // context menu WHILE editing, shown at once.
  void setColor(const QColor &textColor) {
    color = textColor;
    update();
  }

  sch::render::SchTextEditInfo editedInfo() const;

  KeyResult handleKeyPress(QKeyEvent *event);

  // True for a key the editor takes for itself while it is open, ahead
  // of any command's shortcut.  Every plain key (Shift too) is typing.
  // Of the Ctrl keys: Ctrl+A, Ctrl+M, Ctrl+X, Ctrl+C, and Ctrl+V, and
  // Ctrl with Left, Right, Home, or End, Shift or not.  Undo and Redo
  // are not among them: Their commands reach the editor themselves.
  static bool ownsKey(int key, Qt::KeyboardModifiers mods);

  // Click on one of the anchor decorations. Returns true if the click
  // landed on one (whether or not it changed anything), so the caller
  // knows not to treat it as a click outside the editor -- clicking a
  // decoration must never end the edit.
  bool handleAnchorClick(SchEditAnchor *anchor);

  // The CENTER anchor, once the user has agreed to it -- see
  // centerAnchorCb.
  void acceptCenterAnchor();

  // Mouse-driven caret placement and drag-selection, driven by
  // SchViewInteract's own press/move/release handling.
  void beginMouseSelect(const QPointF &scenePos);
  void updtMouseSelect(const QPointF &scenePos);
  void endMouseSelect();
  void selectWordAt(const QPointF &scenePos);

  void selectAll();

  bool hasSelectedText() const noexcept { return hasSel(); }

  // The selected characters, without overbar markers; empty if none.
  QString selectedText() const {
    return hasSel() ? text_.mid(selStart(), selEnd() - selStart()) : QString();
  }

  // Invert OverBar on the SELECTED characters: each one's bar toggled,
  // line breaks excepted. The selection stays on the same characters
  // afterwards, and the change is one step of this editor's own undo
  // history. With nothing selected, or in Raw mode (editsOverbars()),
  // it does nothing and returns false.
  bool invertOverbarsInSel();

  // Invert Case on the SELECTED characters: each letter's case swapped,
  // everything else left alone. Same selection and undo rules as
  // invertOverbarsInSel().
  bool invertCaseInSel();

  // `text` with the case of every letter in [start, end) swapped.
  static QString invertCase(const QString &text, int start, int end);

  // --- Undo/redo WITHIN the edit session ---
  //
  // Kept here rather than on the document's QUndoStack. The model isn't
  // touched while editing -- this editor holds the only live copy of
  // the element's state -- so main-stack commands would have to write
  // through to the element on every step and fight this buffer for
  // ownership of it. Escape has to be able to throw the whole session
  // away, which is trivial with a private history and fiddly with a
  // shared stack. The document stack still sees exactly one
  // EditTextSessionCmd, pushed on commit.
  //
  // A step is a CHANGE TO THE CONTENT; a run of consecutive typed
  // characters collapses into one. Caret movement is not itself a step,
  // but it closes the current run so the next character starts a fresh
  // one. Undo restores caret and selection along with the text, so a
  // restored state is editable from where it was.
  bool canUndoEdit() const { return historyNdx > 0; }
  bool canRedoEdit() const { return historyNdx + 1 < history.size(); }
  void undoEdit();
  void redoEdit();

  // Clipboard, operating on this editor's own buffer. These are reached
  // both from the Edit menu (MainWin routes its clipboard actions here
  // while an edit session is open -- its QAction shortcuts consume
  // Ctrl+X/C/V before any key event reaches the view) and from
  // handleKeyPress(), so the editor still behaves correctly if those
  // actions are ever disabled or rebound.
  void copyToClipboard() const;
  void cutToClipboard();
  void pasteFromClipboard();

  // A SPICE directive's u, typed after a number, becomes the micro sign as
  // it is typed -- as QSpice does it; see SchMicro.h. Off by default: set
  // for a directive, not for a comment or a name.
  void setMicroLive(bool on) { microLive = on; }

  // Whether there is anything on the clipboard worth pasting as text.
  static bool clipboardHasText();

protected:
  // `text` with every space made "_", where the context asks for it (a
  // net or pin label); else unchanged.
  QString noSpaces(const QString &text) const;

  // What is typed, with the micro sign where a directive's rules make one
  // of a u: the u typed after a number -- or a u already AFTER the caret,
  // when a digit typed in front of it makes it one; that one is changed
  // in the buffer here, before the typing goes in.
  QString microTyped(const QString &typed);

  // Whether the line `pos` is on is a SPICE directive: it starts with ".".
  bool onDirectiveLine(const QString &text, qsizetype pos) const;

  void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
             QWidget *widget) override;

  // One laid-out line of the buffer. rect is in this item's local
  // (anchor-relative, Y-down) frame. Recomputed on demand rather than
  // cached: these strings are short, this runs on paint and caret moves
  // only, and a cache would be one more thing to invalidate correctly.
  struct LineLayout {
    QString text;
    QRectF  rect;     // ink band: caret height, selection, bounds
    double  baseline; // where the text is actually drawn from
  };

  // Everything geometric about the current buffer, computed in one
  // pass: the box is sized from the text and placed against the anchor
  // per alignH/alignV, which is what "the box resizes to contain the
  // text, position stays bound to the alignment point" means in
  // practice.
  struct Layout {
    QRectF            box; // tight to the text: what alignment acts on
    QList<LineLayout> lines;
    double            lineHeight = 0.0;
    double            padding    = 0.0;

    // The visible edit box: the text box plus breathing room. Only the
    // drawn frame, hit-testing and bounds use this -- see the note on
    // rebuildAnchors() for why the anchor points stay on the tight box.
    QRectF outerBox() const {
      return box.adjusted(-padding, -padding, padding, padding);
    }
  };

  Layout      layout() const;
  QRectF      boxRect() const { return layout().outerBox(); }
  QStringList textLines() const;

  // Caret index <-> geometry. Indices are offsets into text_ counting
  // the newline characters, so a single int locates the caret anywhere
  // in a multi-line buffer.
  int     indexAt(const QPointF &scenePos) const;
  QPointF caretTopFor(int index) const;
  int     lineStartIndex(int line) const;
  int     lineOfIndex(int index) const;

  bool hasSel() const noexcept { return selAnchor != caret; }
  int  selStart() const noexcept { return qMin(selAnchor, caret); }
  int  selEnd() const noexcept { return qMax(selAnchor, caret); }

  // What produced a change -- consecutive changes of the same kind
  // coalesce into one undo step, a different kind starts a new one.
  enum class ChangeKind { Typing, Deleting, Clipboard, Reanchor };

  // A complete, restorable snapshot of the edit session.
  struct EditState {
    QString     text;
    QList<bool> bars;
    int     caret     = 0;
    int     selAnchor = 0;
    Point   anchor;
    int     alignH = 0;
    int     alignV = 0;
    bool        shown  = false; // hung by the label's shown alignment
  };

  EditState captureState() const;
  void      applyState(const EditState &state);

  // Records a change that has ALREADY been applied. discrete forces the
  // change to stand alone -- a paste or an anchor move is one operation
  // however much it altered, and shouldn't absorb whatever is typed
  // next.
  void recordChange(ChangeKind kind, bool discrete);

  // Ends the current coalescing run without recording anything. Called
  // wherever the caret or selection moves by something other than the
  // typing itself.
  void endChangeGroup() { groupOpen = false; }

  // Deletes the current selection (if any) and inserts inserted in its
  // place, leaving the caret after the inserted text, and records the
  // result as an undo step.
  //
  // `inserted` is RAW: outside Raw mode its overbar markers become bars
  // -- a paste of text copied with them -- and everything else goes in
  // unbarred, so typed text starts without a bar.
  void replaceSel(const QString &inserted, ChangeKind kind,
                  bool discrete = false);

  // Caret movement. extendSel keeps the selection anchor where it is
  // (Shift held) rather than collapsing the selection.
  void moveCaret(int index, bool extendSel);
  int  prevWordBoundary(int index) const;
  int  nextWordBoundary(int index) const;

  // Called AFTER anything that changes the box geometry, to move the
  // anchor decorations onto the new box and repaint. The matching
  // prepareGeometryChange() belongs at the TOP of each mutator, before
  // the change -- see the ordering note in SchItemBase.h; it is
  // deliberately not folded in here, because by the time this runs the
  // geometry has already moved.
  void afterGeometryChange();

  void rebuildAnchors();

  // The nine anchor positions, indexed 0-8 in row-major order: index%3
  // picks WEST/CENTER_H/EAST, index/3 picks NORTH/CENTER_V/SOUTH. A
  // single-anchor context uses only the one index that matches the
  // element's current alignment.
  static int anchorAlignH(int index);
  static int anchorAlignV(int index);
  QPointF    anchorLocalPos(int index, const QRectF &box) const;

  // Index whose alignment matches the element's current alignH/alignV,
  // i.e. the point that currently sits at the anchor. Always resolves
  // to one of the nine: any value that isn't WEST/EAST or NORTH/SOUTH
  // is treated as centered, matching alignedRectForSize().
  int activeAnchorIndex() const;

  // Switches the active anchor to the given index: rewrites alignH/
  // alignV and moves the anchor point so the text does NOT move on
  // screen (per spec). Local to the edit session -- the model isn't
  // touched until commit.
  // `confirmed`: the user has agreed to a pin label's hiding center --
  // see centerAnchorCb.
  void reanchorTo(int index, bool confirmed = false);

  // The caret position nearest `index` that lies in the editable part:
  // never inside the locked prefix.
  int editable(int index) const;

  const SchEditTextCtx *ctx = nullptr;

  bool microLive = false; // see setMicroLive()

  QString text_;

  // With Raw Attributes off when the editor opened (barMode), text_ is
  // the DISPLAY text and bars[i] says whether text_[i] carries an
  // overbar: a barred character is ONE character here, edited and
  // drawn as QSpice does, and the markers come back only in
  // editedInfo() and on the clipboard. In Raw mode text_ is the raw
  // text, markers and all, and bars is all false.
  //
  // Fixed for the session: View > Raw Attributes is disabled while an
  // editor is open.
  QList<bool> bars;
  bool        barMode = false;

  // How many leading characters cannot be changed: a Programmable
  // Attribute's "NAME=", edited as "NAME=VALUE" with only VALUE the
  // user's (SchTextEditInfo::lockedPrefix). 0 for ordinary text. The
  // caret and selection never enter it, so nothing that edits through
  // them -- typing, deleting, pasting, cutting, overbars -- can reach it.
  // Drawn dimmed.
  int    lockLen = 0;
  QFont  font;
  QColor color;
  Point  anchor;
  double fontPixelSize = 0.0;
  int    alignH        = 0;
  int    alignV        = 0;

  int  caret          = 0;
  int  selAnchor      = 0;
  bool mouseSelecting = false;
  // See setShownAlign(): the alignment the box hangs by while `shownBox`.
  bool shownBox    = false;
  int  shownAlignH = 0;
  int  shownAlignV = 0;

  // See setLabelAnchor().
  Point labelAnchor;
  bool  hasLabelAnchor = false;

  QList<SchEditAnchor *> anchors;

  // history[historyNdx] is always the current state; history[0] is the
  // state editing began in. Capped so a very long session can't grow
  // without bound -- each entry holds a whole copy of the text, which
  // is cheap for the short strings these elements hold but not free.
  QList<EditState> history;
  int              historyNdx = 0;
  ChangeKind       groupKind  = ChangeKind::Typing;
  bool             groupOpen  = false;

  static constexpr int kMaxHistory = 256;
};
