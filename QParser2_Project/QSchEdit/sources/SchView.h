#pragma once

#include <cmath>

#include <QElapsedTimer>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <utility>

#include <ItemTree.h>

#include "InputPrefs.h"
#include "InteractController.h"
#include <functional>

#include <SchRecordRules.h>
#include <SchViewBase.h>

#include "SchTool.h"
#include "SchViewInteract.h"

namespace sch::render {
class SchItemBase;
}

class QImage;
class QLabel;
class QTimer;
class QFocusEvent;
class QKeyEvent;
class QMimeData;
class QUndoStack;
class QWheelEvent;

// The canvas widget hosted inside each document tab. Schematics and symbols
// are edited on an identical QGraphicsView/QGraphicsScene surface — only the
// available menu/toolbar actions and the set of placeable element types
// differ by docType(). A symbol is edited with its own tools and menus
// (Pin, its origin axes, the Symbol Properties pane as its own).
//
// The read-only part -- the canvas, the grid, zoom, fit, pan room, the
// document's tree and file path, printing as a SchRenderSource -- is
// SchRender's SchViewBase, shared with the viewer. This class adds the
// editing.
//
// Mouse/wheel interaction (pan, zoom, click/rubber-band selection) is
// delegated to SchViewInteract, kept in its own compilation unit since
// that interaction model is expected to keep evolving. Its zooming calls
// back into SchViewBase, so both programs zoom by the same rules.
class SchView : public sch::render::SchViewBase {
  Q_OBJECT

public:
  enum class DocType { Sch, Sym };

  // True for a window that has never held anything: untitled, nothing
  // ever done to it. Such a window may be reused for a file.
  bool isUntitledUnused() const;

  ~SchView() override;

  explicit SchView(DocType docType, const Prefs *prefs,
                   QWidget *parent = nullptr);

  DocType docType() const noexcept { return docType_; }

  // Scales/pans the view so all scene content is visible.
  // Arms or disarms a modal construction tool. See SchTool.
  void setContextMenuCb(std::function<void(const QPoint &)> cb) {
    interact.setContextMenuCb(std::move(cb));
  }

  void setElementMenuCb(std::function<void(const QPoint &)> cb) {
    interact.setElementMenuCb(std::move(cb));
  }

  // Short status-bar messages from picking (click cycling).
  void setStatusMsgCb(std::function<void(const QString &)> cb) {
    interact.setStatusMsgCb(std::move(cb));
  }

  // --- Cross-probing (SchProbe) ----------------------------------------
  //
  // When the cursor rests over something -- Prefs::probeTipDelayMs() --
  // `hover` is asked for its tooltip, given the expressions SchProbe
  // gives for it, best first; an empty answer shows nothing. The
  // tooltip stays where it appeared until the cursor drifts more than
  // Prefs::probeTipMovePixels() from that spot, a button is pressed, the
  // wheel turns or the cursor leaves -- never on a timer. Its text is
  // the system tooltip font scaled by Prefs::probeTipFontScale(). A
  // plain click (left button, no modifier, no drag, no tool
  // armed) also hands them to `click`, after the click has done its
  // usual work. Neither is called while something is in progress: a
  // drag, a placement, a text edit, a wire being drawn.
  void setProbeCbs(std::function<QString(const QStringList &)> hover,
                   std::function<void(const QStringList &)>    click) {
    probeHoverCb = std::move(hover);
    probeClickCb = std::move(click);
  }

  // Hides the tooltip -- after a run has written new values, so the
  // next rest asks again.
  void resetProbeTip();

  // COLOR PICKING (Preferences > Color Preferences): while `pick` is set,
  // a left click on the canvas is handed to it, as a scene position, and
  // does nothing else -- no selection, no drag, no menu, no edit. The
  // wheel and a middle-button drag still zoom and pan, and the arrow and
  // page keys still scroll; every other key and mouse button is ignored,
  // and nothing can be dropped. An empty function ends it.
  // Starting it ends whatever was in progress (InteractController).
  void setColorPickCb(std::function<void(const QPointF &)> pick);
  bool colorPicking() const { return controller.colorPicking(); }

  // What the user is doing in the schematic -- see InteractController.
  InteractController::Activity activity() const {
    return controller.activity();
  }

  // Whether a command may run now: refused mid-gesture and while picking
  // colors, zoom and Abort aside. MainWin asks before every command.
  bool allows(InteractController::Command command) const {
    return controller.allows(command);
  }

  // What a click at `scenePos` would pick, best first (top-level
  // elements) -- for asking what is there without picking it.
  QList<QGraphicsItem *> elementsAt(const QPointF &scenePos) const {
    return interact.elementsAt(scenePos);
  }

  void deleteSel() { interact.deleteSelectionOrUnderCursor(); }

  // True while pasted or inserted content is floating under the cursor.
  // That content is SELECTED but not in the document, so anything that
  // acts on the selection must check this first.
  bool isPlacing() const { return interact.isPlacing(); }

  // Edit > Align and Distribute -- see SchViewInteract::arrangeSelection().
  bool arrangeSelection(arrange::Op op) {
    return interact.arrangeSelection(op);
  }
  int selectedComponentCount() const {
    return interact.selectedComponentCount();
  }

  // The interaction state, read-only -- for the test harness
  // (QSchEdit_Tests) and diagnostics.
  const SchViewInteract &interaction() const { return interact; }

  // Something is in progress: a placement, a text edit, a drag, a wire
  // or shape being drawn.
  bool isBusy() const { return interact.isBusy(); }

  // See SchViewInteract::endLiveMode() and ownsTurnKeys().
  void endLiveMode(bool commitText) { interact.endLiveMode(commitText); }
  bool ownsTurnKeys() const { return interact.ownsTurnKeys(); }

  // The left button is down, pressing or dragging -- see
  // SchViewInteract::gestureActive().
  bool gestureActive() const { return interact.gestureActive(); }

  // --- Printing and export ---------------------------------------------
  //
  // The document as shown, minus everything that is not the document:
  // transient items (placement, rubber band, editor) and edit
  // decorations, and anything hanging from them. The rest of the
  // SchRenderSource is SchViewBase's.
  bool isPrintExcluded(const QGraphicsItem *item) const override;

  // A SYMBOL's origin axes, in every kind of output -- see SymOriginAxes.
  // Nothing for a schematic.
  void   renderUnderlay(QPainter     *painter,
                        const QRectF &sceneRect) const override;
  QRectF underlayExtent() const override;

  // The grid, zoom limits and new-view width, read live from Prefs --
  // so View > Show Grid needs only a repaint.
  sch::render::ViewOptions viewOptions() const override;

  // TEMPORARY -- see SchViewInteract::reAnchorAllNets().
  int reAnchorAllNets() { return interact.reAnchorAllNets(); }

  void setTool(SchTool tool) {
    interact.setTool(tool);
    setFocus(); // so Escape reaches the view, not the menu
  }

  void rotateSel(bool ccw) { interact.rotateSel(ccw); }
  void mirrorSel(bool aboutHorizontalAxis) {
    interact.mirrorSel(aboutHorizontalAxis);
  }

  // Per-document undo/redo history. Owned by this view; MainWin reads
  // it to keep the shared Undo/Redo actions in sync with the active tab.
  QUndoStack *undoStack() const noexcept { return undoStack_; }

  // The tree (SchViewBase::tree()): the parsed model for this document,
  // if one was loaded from a file -- empty for a blank New Schematic/
  // Symbol tab. Wrapper items built by SchTreeBuilder hold shared_ptr
  // references into the SAME ItemXxx objects the tree owns, so edits
  // made through SchItemBase::moveTo() are already reflected there with
  // no separate sync step -- retaining the tree for the life of the
  // document is all Save needs to do.
  //
  // The connectivity model (SchViewBase::invalidateNetModel()): SchView
  // marks it out of date itself for input events, undo-stack changes and
  // setTree(); anything else that changes records directly must call it.
  //
  // The file path (SchViewBase::filePath()): where this document was
  // loaded from / should be saved to. Empty for a document with no
  // associated file yet.

  // --- Inline text editing, for MainWin's Edit menu ---
  //
  // While an inline text edit is open, the Edit menu's clipboard
  // actions have to act on the text in the box rather than on the
  // schematic selection -- their shortcuts consume Ctrl+X/C/V before
  // any key event can reach this widget. Each returns true if the text
  // editor handled it; false means there's no edit session and the
  // caller should do the ordinary schematic operation.
  // Starts a provisional placement of a component from the symbol
  // library -- what the browser calls when a symbol is activated.
  void placeComponent(const NodePtr &component) {
    interact.placeComponent(component);
  }

  // Starts placing the built-in symbol `index` of the group named
  // `groupName`, as pressing its key and cycling to it would: the same
  // key then moves on from it. The Components toolbar's route in. False
  // if there is no such symbol, or this is a symbol.
  bool placeBuiltIn(const QString &groupName, int index) {
    if (docType() == DocType::Sym) return false;
    return interact.placeBuiltIn(groupName, index);
  }

  // Places a picture as an image rect: an image file's bytes, one unit
  // per pixel of `pixels` -- as QSpice places one, whatever the zoom.
  bool placeImage(const QByteArray &fileBytes, QSize pixels) {
    return placeImages({{fileBytes, pixels}});
  }

  // Several, side by side -- see SchViewInteract::placeImages().
  bool placeImages(const QList<QPair<QByteArray, QSize>> &pictures) {
    const bool placed = interact.placeImages(pictures);
    if (placed) setFocus(); // so Escape reaches the view
    return placed;
  }

  // Starts (or cycles) insertion from the built-in group named
  // `groupName` -- its hotkey.  Returns false when no such group is
  // loaded.
  bool insertBuiltIn(const QString &groupName) {
    return interact.beginBuiltInInsert(groupName);
  }

  // A pin or attribute selected from the properties pane -- see
  // SchViewInteract::choosePart().
  bool choosePart(const NodePtr &partNode, Qt::KeyboardModifiers mods) {
    return interact.choosePart(partNode, mods);
  }
  bool isPartSelected(const sch::render::SchItemBase *part) const {
    return interact.isPartSelected(part);
  }
  void flashSelectedPart(const NodePtr &partNode) {
    interact.flashSelectedPart(partNode);
  }

  // Attribute Order -- see SchViewInteract::showTextOrder().
  void showTextOrder(const NodePtr &symNode, const NodePtr &current) {
    interact.showTextOrder(symNode, current);
  }

  // Highlight Net on a wire, bus or net label -- see
  // SchViewInteract::highlightNet().
  bool isNetHighlighted(const sch::render::SchItemBase *item) const {
    return interact.isNetHighlighted(item);
  }
  void highlightNet(sch::render::SchItemBase *item, bool on) {
    interact.highlightNet(item, on);
  }

  // Add Port on a hierarchical block -- see
  // SchViewInteract::beginAddPort().
  bool beginAddPort(sch::render::SchItemBase *block) {
    return interact.beginAddPort(block);
  }

  // A symbol's Pin tool -- see SchViewInteract::beginSymPinPlace().
  bool beginSymPinPlace() {
    const bool started = interact.beginSymPinPlace();
    if (started) setFocus(); // so Escape reaches the view
    return started;
  }

  // Allow Overlapping Pins, for a symbol -- see SchViewInteract.
  void setAllowOverlappingPins(bool on) {
    interact.setAllowOverlappingPins(on);
  }
  void changeAllowOverlappingPins(bool on) {
    interact.changeAllowOverlappingPins(on);
  }
  bool allowOverlappingPins() const { return interact.allowOverlappingPins(); }

  // The window's Undo -- see SchViewInteract::undoStep().
  void undoStep() { interact.undoStep(); }

  // Add Attribute on a block or component -- see
  // SchViewInteract::beginAddAttribute().
  bool beginAddAttribute(sch::render::SchItemBase *comp) {
    return interact.beginAddAttribute(comp);
  }

  // Ctrl+N -- places a net name label carrying the next free auto name.
  bool beginNetLabelInsert() { return interact.beginNetLabelInsert(); }

  // Absolute orientation from the symbol context menu.
  void setComponentOrient(sch::render::SchItemBase *item, int code) {
    interact.setComponentOrient(item, code);
  }

  bool           isTextEditing() const { return interact.isTextEditing(); }
  NodePtr        activePartNode() const { return interact.activePartNode(); }

  QGraphicsItem *activeAttrSymbol() const {
    return interact.activeAttrSymbol();
  }
  bool textEditHasSel() const { return interact.textEditHasSel(); }
  bool textEditCut() { return interact.textEditCut(); }
  bool textEditCopy() { return interact.textEditCopy(); }
  bool textEditPaste() { return interact.textEditPaste(); }
  // Starts a paste placement: the items follow the cursor until the
  // user clicks to drop them. See SchViewInteract::beginPlacement().
  void beginPlacement(const QList<QGraphicsItem *> &items,
                      bool                          keepFreeRefDes = false,
                      const QString                &undoText = QString()) {
    interact.beginPlacement(items, keepFreeRefDes, undoText);
    setFocus(); // so Escape reaches the view rather than the menu
  }

  bool textEditCanUndo() const { return interact.textEditCanUndo(); }
  bool textEditCanRedo() const { return interact.textEditCanRedo(); }
  bool textEditUndo() { return interact.textEditUndo(); }
  bool textEditRedo() { return interact.textEditRedo(); }

signals:
  // Emitted when an inline text edit opens, closes, or changes its
  // selection -- MainWin re-syncs the Edit menu's enabled states from
  // this. Enabled state matters functionally, not just visually: a
  // disabled QAction never fires its shortcut.
  void editStateChanged();

  // Schematic or symbol FILES dropped from Explorer, to be opened as
  // File > Open would -- see FileDrop for which drops get this far. The
  // receiver must not replace this view from inside the signal -- it is
  // emitted from this view's dropEvent().
  void filesDropped(const QStringList &paths);

  // Other files dropped from Explorer -- pictures or SPICE model text, by
  // their contents -- to be placed (MainWin::dropContent()).  The same
  // caution as filesDropped(): Emitted from dropEvent().
  void contentDropped(const QStringList &paths);

  // The LOOKUP warning of the component under the pointer
  // (SchItemComp::lookupWarning()), or empty when the pointer leaves it:
  // for the status bar, as QSpice shows it. Sent only when it changes.
  void hoverWarningChanged(const QString &warning);

  // What is under the pointer (SchProbe::describeAt()), for the status
  // bar after the coordinates; empty over nothing, while a tool, a drag
  // or a placement is under way, and when the pointer leaves the view.
  // Sent only when it changes.
  void hoverInfoChanged(const QString &info);

protected:
  // The component under `scenePos` (inside its box, as a click finds it)
  // and its LOOKUP warning, sent on when it changes; `inside` false when
  // the pointer has left the view.
  void    updtHoverWarning(const QPointF &scenePos, bool inside);
  QString hoverWarning;

  // What is under `scenePos`, sent on when it changes -- see
  // hoverInfoChanged(); `inside` false when the pointer has left.
  void    updtHoverInfo(const QPointF &scenePos, bool inside,
                        Qt::MouseButtons buttons);
  QString hoverInfo;

  // --- Drops ---
  //
  // From the Symbol & IP Browser: a drag carrying schematic payload
  // shows the symbol attached to the cursor while it is over the view,
  // using the SAME placement gesture the hotkeys and paste use; the drop
  // commits it.
  //
  // FILES from Explorer, on this canvas only (Robert, 2026-10-07 and
  // 2026-11-18):
  //   - exactly one .qsym on a SCHEMATIC window: placed as a component,
  //     exactly like a symbol dragged from the browser;
  //   - any other set of .qsch and .qsym files, on either kind of
  //     window: opened, each as File > Open would (MainWin::openFiles());
  //   - other files, none of them .qsch or .qsym: One picture or one
  //     file of SPICE model text, or several files all of model text
  //     (SchClpbrd::filesUse(), MainWin::dropContent(), 2026-12-13).
  // Anything else is refused with the no-entry cursor:  Documents mixed
  // with other files; other files filesUse() has no use for; folders; a
  // .qsym to place that cannot be read; and any drop while the view is
  // busy (SchViewInteract::isBusy()).
  // Extensions are matched without regard to case.
  enum class FileDrop { None, Refused, Open, PlaceSymbol, Content };

  // What a drag of files may do here, and the files.
  FileDrop classifyFileDrop(const QMimeData *mime, QStringList &paths) const;

  // Starts placing the symbol in `path` under `viewPos`. False if the
  // file cannot be used (logged).
  bool beginSymbolFileDrop(const QString &path, const QPoint &viewPos);

  void dragEnterEvent(QDragEnterEvent *event) override;
  void dragMoveEvent(QDragMoveEvent *event) override;
  void dragLeaveEvent(QDragLeaveEvent *event) override;
  void dropEvent(QDropEvent *event) override;

  // Committing on focus loss is what makes "clicking into another
  // panel ends the active edit, applying changes" work -- the panel
  // steals focus and no mouse event ever reaches this widget.
  void focusOutEvent(QFocusEvent *event) override;

  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void leaveEvent(QEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;

  // Mark Text Anchor Points, ON SCREEN: a small black circle, a fixed
  // 3 pixels whatever the zoom, at each marked text's anchor (see
  // SchItemText::anchorMarked()). Output draws its own, in schematic
  // units.
  void drawForeground(QPainter *painter, const QRectF &rect) override;

  // The grid, and a SYMBOL's origin axes over it -- see SymOriginAxes.
  void drawBackground(QPainter *painter, const QRectF &rect) override;

  // Edits that add or remove elements (splitting a wire, deriving a
  // junction) have to change the tree as well as the scene.
  void treeChanged() override;

protected:
  // Note: no separate scene pointer is stored here — the inherited
  // QGraphicsView::scene() accessor already returns exactly what
  // setScene() was given in the constructor, so a second field would
  // just be a redundant copy of the same pointer.
  DocType         docType_;
  const Prefs    *prefs;
  QUndoStack     *undoStack_;

  // The undo stack as last seen -- to tell an undo or redo from a new
  // command. Compared, never dereferenced.
  int                 lastUndoCount_ = 0;
  const QUndoCommand *lastUndoCmd_   = nullptr;
  int                 lastUndoIndex_ = 0;
  SchViewInteract interact;

  // In front of `interact`: events go through it, and it does every change
  // of activity. Declared after `interact`, which it refers to.
  InteractController controller;

  // --- The pointer guard ---
  //
  // While something follows the pointer -- see
  // SchViewInteract::followsPointer() -- the view keeps it in sight:
  //
  //   - Its effect stays inside the visible area. A pointer outside the
  //     view (a drag carried past the edge, or the pointer gone to a
  //     panel or the toolbar) is taken as the nearest point just inside
  //     -- guardedPos() -- so content waits at the edge, and a button
  //     released out there finishes the gesture where it is shown.
  //   - A pointer in the band along the edge pans the view toward that
  //     edge, slowly and steadily, timer-driven: EDGE PANNING. The band
  //     and top speed are Prefs::edgePanBand() and edgePanSpeed().
  //   - The program losing focus (Alt-Tab, another program's window)
  //     cancels it -- SchViewInteract::cancelForFocusLoss() -- leaving
  //     the view where it is; the release that follows is swallowed.
  bool   guarding() const;
  QPoint guardedPos(const QPoint &viewPos) const;

  // The edge pan's velocity for the pointer where it is now, in screen
  // pixels per second: zero outside the band, or outside the view.
  QPointF edgePanVelocity() const;

  void updtEdgePan();     // starts or stops the pan, as wanted now
  void edgePanStep();     // one tick of the pan
  void refollowPointer(); // the pointer's effect again, where it is now
  void onAppStateChanged(Qt::ApplicationState state);

  QTimer       *edgePanTimer = nullptr;
  QElapsedTimer edgePanClock;
  QPointF       edgePanCarry; // fractions of a pixel not yet scrolled
  bool          swallowUntilRelease = false; // see onAppStateChanged()

  // Cross-probing -- see setProbeCbs().
  QStringList probeCandidatesAt(const QPoint &viewPos) const;
  bool        probeIdle() const;
  void        probeMoved(const QPoint &viewPos, const QPoint &globalPos);
  void        showProbeTip(); // the rest timer's end
  void        hideProbeTip();

  std::function<QString(const QStringList &)> probeHoverCb;
  std::function<void(const QStringList &)>    probeClickCb;

  QLabel     *probeTipLbl    = nullptr; // a tooltip-styled window of our own
  QTimer     *probeRestTimer = nullptr;
  QPoint      probeRestPos;       // where the cursor came to rest, viewport
  QPoint      probeTipAt;         // where the tooltip appeared, screen
  QStringList probePressed;       // under a plain press, else empty
  QPoint      probePressPos;      // where, in viewport pixels
  bool        probeArmed = false; // a plain press is in progress

  // The drag in progress, decided once at drag-enter.
  FileDrop    fileDrop_ = FileDrop::None;
  QStringList fileDropPaths_;
  QList<sch::core::recordrules::Omitted>
      fileDropOmitted_; // left out of a placed .qsym
};
