#pragma once

#include <QCursor>
#include <QHash>
#include <QList>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QString>
#include <Qt>
#include <functional>
#include <memory>

#include <ArgUtils.h>
#include <ItemTree.h>
#include <SchItemBase.h> // SchTextEditInfo (held by value below)

#include "EditTextSessionCmd.h"
#include "PropMenu.h"
#include "SchLookup.h"
#include "SchTool.h"
#include "SymPinOverlap.h"

class AddRemElemsCmd;
class InteractController;
class InteractFocus;
class InteractGesture;
class HandlesFocus;
class TextEditActivity;
class LabelFocus;
class PartsFocus;
struct SelPart;
struct SelNote;
class QUndoCommand;
class PointFocus;
class VertexFocus;
class QImage;
class QGraphicsItem;
class QGraphicsRectItem;
class QGraphicsView;
class QCursor;
class QKeyEvent;
class QMouseEvent;
class QUndoCommand;
class QUndoStack;
class QWheelEvent;

class Prefs;
class SchEditAnchor;
namespace sch::render {
class SchItemNet;
}
namespace sch::render {
class SchItemPin;
}
namespace sch::render {
class SchItemTap;
}
namespace sch::render {
class SchItemText;
}
namespace sch::render {
class SchItemWire;
}
class SchEditHandle;
class SchEditGuide;
class SchEditText;
namespace sch::render {
class SchItemBase;
}

// Encapsulates all mouse/wheel-driven canvas interaction — middle-button
// pan, wheel zoom, left-click select/deselect, drag-to-move selected
// items, and direction-sensitive rubber-band selection — for a
// QGraphicsView-based canvas.
//
// Deliberately kept in its own compilation unit, separate from the view
// class that owns it: this interaction model (click/drag/modifier
// behavior) is expected to keep evolving independently of how the canvas
// actually renders content, so isolating it here keeps future changes
// from touching SchView at all.
//
// Selection rules (see project notes for the full rationale):
//   - Plain click on an item makes it the whole selection; clicking the
//     same spot again, where several elements overlap, moves on to the
//     next of them (clickSelect()). Prefs::addToSelMods() and
//     removeFromSelMods() add or remove the one item instead. Click on
//     empty canvas clears the whole selection.
//   - Dragging from an item starts a move instead of a rubber band: if
//     the pressed item isn't already selected, it becomes the sole
//     selection first; if it's already part of a multi-selection, the
//     whole selection moves together. Each move-drag is pushed onto the
//     document's QUndoStack as one MoveItemsCmd when the drag ends.
//   - Dragging from empty canvas starts a rubber band. Drag direction
//     picks inclusion mode, LTSpice-style: dragging downward (anchor
//     above release) is inclusive (touches); dragging upward (anchor
//     below release) is exclusive (fully enclosed only).
//   - Rubber-band drag modifiers pick the selection operation: no
//     modifier replaces the selection, Prefs::addToSelMods() adds to it,
//     and removeFromSelMods() removes from it. The cursor shows a
//     "+" badge while adding and a "-" badge while removing, updated live
//     as held modifiers change during the drag.
//   - The rubber-band rectangle is drawn solid for inclusive, dashed for
//     exclusive, updated live as the drag direction changes.
//
//   - Live-edit: double-clicking a top-level, non-component item enters
//     live-edit mode for that item (clearing any existing selection
//     first). Graphical elements (rect/line/wire/ellipse/arc3p/zigzag/
//     pin) show a small draggable handle at each control point --
//     dragging one live-updates the element and, if a value actually
//     changed, pushes one EditControlPointCmd per completed drag.
//     Text-like elements (text/net) instead hide themselves and show an
//     inline SchEditText box in their place -- full caret/selection
//     editing on the canvas itself, sized to the text and bound to the
//     element's alignment point. Committing (Enter, or clicking
//     elsewhere) pushes one EditTextSessionCmd if anything changed; the model
//     is untouched until then. Escape cancels: mid-drag, it
//     snaps the control point back to its pre-drag value without
//     pushing anything; otherwise (or while text-editing), it exits
//     live-edit / discards the in-progress text edit entirely. Clicking
//     anything other than one of the current handles exits live-edit
//     first (committing any pending text edit), then the click is
//     processed normally. Components/symbols don't support live-edit
//     yet -- double-clicking one is a no-op for now (see project notes:
//     this is planned, deferred work, not an oversight).
//
// How the pieces fit (the state-machine refactor,
// QSchEdit_State_Machine_Analysis):
//   InteractController  the current activity, every transition, panning,
//                        and the command policy
//   InteractActivity     Select (this class's handlers), ColorPick;
//                        Placing (InteractPlacing), the tools
//                        (InteractTools), the text editor
//                        (InteractTextEdit)
//   InteractFocus        what Select points at: a label, a point, a held
//                        vertex, an element's handles -- at most one
//   InteractGesture      the one drag in flight
// This class keeps Select's press, click and key handling, picking,
// snapping, turning and the menus, and the shared state they all use.
namespace arrange {
enum class Op;
}

class SchViewInteract {
  // Ends activities and lets go of focus on its behalf -- see
  // InteractController::starting().
  friend class InteractController;

  // The gestures work on the state they change -- see InteractGesture.
  friend class RubberBandGesture;
  friend class MoveGesture;
  friend class HandleGesture;
  friend class TextSelectGesture;
  friend class VertexGesture;
  friend class PointGesture;
  friend class LabelGesture;
  friend class BlockResizeGesture;

  // The focus -- see InteractFocus.
  friend class LabelFocus;
  friend class PointFocus;
  friend class PartsFocus;
  friend class PartsGesture;
  friend class VertexFocus;
  friend class HandlesFocus;

  // And the activities -- see InteractActivity.
  friend class SelectActivity;
  friend class ColorPickActivity;
  friend class PinPlaceActivity;
  friend class AttrPlaceActivity;
  friend class PlacingActivity;
  friend class TextEditActivity;
  friend class ToolActivity;
  friend class WireToolActivity;
  friend class ShapeToolActivity;
  friend class TapToolActivity;
  friend class TextDropActivity;

public:
  SchViewInteract(QGraphicsView *view, const Prefs *prefs,
                  QUndoStack *undoStack);

  // The controller every activity's entry point asks first (setTool(),
  // beginPlacement(), the text editors). Set once, by the owning view.
  void setController(InteractController *owner) { controller = owner; }

  // Called by the owning view from its own event handler overrides.
  // Each returns true if the event was fully handled and should not
  // also be forwarded to QGraphicsView's own event handling.
  bool handleMousePress(QMouseEvent *event);
  bool handleMouseMove(QMouseEvent *event);
  bool handleMouseRelease(QMouseEvent *event);
  bool handleMouseDoubleClick(QMouseEvent *event);
  bool handleKeyPress(QKeyEvent *event);
  bool handleWheel(QWheelEvent *event);

  // --- Text-edit session queries/commands, for the owning view ---
  //
  // MainWin's Edit menu actions own the Ctrl+X/C/V shortcuts, so those
  // key events never reach this class at all. The view therefore has to
  // hand them here explicitly while an edit session is open; each of
  // these returns true if the text editor consumed the request, false
  // if there's no session and the caller should do its ordinary
  // schematic-level thing instead.
  bool isTextEditing() const { return editor() != nullptr; }

  // The symbol whose attribute text is selected (clicked, not edited),
  // or null. Attribute text is a child item and never in the scene's
  // selection, so this is how the Symbol Properties pane finds the
  // symbol it belongs to.
  QGraphicsItem *activeAttrSymbol() const;

  // The record whose row the Symbol Properties pane selects, or null:
  // the element being live-edited (an attribute, a pin by its label, or
  // a symbol document's own text or pin); else ONE selected part (a block
  // pin, a pin label, an attribute); else a clicked attribute label; else,
  // in a symbol document, the one selected element. The pane shows the
  // block or component (activeAttrSymbol()), or the symbol, with this
  // row selected.
  NodePtr        activePartNode() const;
  bool           textEditHasSel() const;
  QString        textEditSelText() const;
  bool           textEditCut();
  bool           textEditCopy();
  bool           textEditPaste();

  // Undo/redo inside an open edit session, kept entirely separate from
  // the document's QUndoStack -- see the note in SchEditText.h. The
  // document stack sees one EditTextSessionCmd when the session commits, and
  // nothing at all if it's canceled.
  // --- Paste placement ---
  //
  // Pasted content follows the cursor until the user clicks to drop it,
  // rather than landing at a fixed offset. The items are in the scene
  // while this is running -- so they can be seen and positioned -- but
  // NOT yet in the document tree: nothing is committed, and nothing
  // reaches the undo stack, until the drop.
  //
  // Escape or a right-click abandons the paste and deletes the items.
  //
  // `keepFreeRefDes`: a schematic snippet's (a .sch's) designators are
  // kept where free and only colliding ones renamed, as QSpice does --
  // see sch::core::refdes::assignKeeping(). Otherwise every component is
  // renumbered to the lowest free name.
  //
  // `undoText`: the drop's undo step, "Paste" unless given.
  void beginPlacement(const QList<QGraphicsItem *> &items,
                      bool                          keepFreeRefDes = false,
                      const QString                &undoText       = QString());

  // --- Built-in symbol insertion ---
  //
  // A hotkey starts a provisional placement of the first symbol in that
  // key's group; pressing the SAME key again swaps in the next one,
  // wrapping at the end. A DIFFERENT key abandons what is in flight and
  // starts that key's group instead.
  //
  // Returns false when the key belongs to no group, so it can mean
  // whatever it otherwise would.
  bool beginBuiltInInsert(QChar key);

  // Builds the scene item for a library entry and hands it to the
  // ordinary placement gesture -- the same one paste uses, which is
  // where following the cursor, dropping on left-click, canceling on
  // Escape, and panning and zooming mid-placement all come from.
  bool placeBuiltIn(QChar key, int entryIndex);

  // Places any component subtree -- the browser's route in, where there
  // is no hotkey and no cycling, just the one symbol the user picked. A
  // «schematic» root (a .sch from a symbol folder) places everything in
  // it together.
  bool placeComponent(const NodePtr &component);

  // Starts placing a picture: an image file's bytes, sized one unit per
  // pixel of `pixels` (SchItemRect::makeImageRecord()) -- the same
  // placement gesture as paste.
  bool placeImage(const QByteArray &fileBytes, QSize pixels);

  // Several pictures placed together, left to right with a gap between
  // them, their bottoms lined up -- files copied in File Explorer, pasted.
  bool placeImages(const QList<QPair<QByteArray, QSize>> &pictures);

  // Content floating under the pointer -- InteractController's Placing
  // activity (PlacingActivity).
  bool isPlacing() const;

  // In the middle of something a drop must not interrupt: content
  // floating, inline text being edited, a wire or shape partly drawn, a
  // vertex held, or a mouse drag (move, rubber band, handle edit...).
  // The left button is down -- a press that may still become a drag, or
  // a drag under way. Commands are refused meanwhile (MainWin's event
  // filter, and handleKeyPress()): one acting on the items being dragged
  // -- Delete, a rotation, an undo -- would leave the release recording a
  // move of things that had changed or gone.
  bool gestureActive() const {
    return leftButtonDown || dragGesture != nullptr;
  }

  bool isBusy() const;

  // Something follows the pointer: a mouse drag (not a text selection),
  // a left press that may still become one, or the current activity's
  // own work -- see InteractActivity::followsPointer(). SchView keeps its
  // effect inside the visible area and pans at the edges meanwhile.
  bool followsPointer() const;

  // The program lost focus (or the mouse was taken mid-drag): a drag or
  // rubber band is put back, a pan ended, and what is live ended as
  // endLiveMode() ends it. The view stays where it is; text being edited
  // stays open.
  void cancelForFocusLoss();

  // LIVE MODES end before anything but their own input (Robert,
  // 2026-11-19): a click outside the drawing (a pane, the menu bar, the
  // toolbar, a splitter), a command's shortcut other than the view's own
  // (zoom, grid, panes...), another window or program taking over, the
  // window closing. Ended:
  //
  //   a tool             disarmed; its work in progress dropped (a
  //                      wire's live segment -- finished segments stay --
  //                      a shape not yet finished)
  //   floating content   discarded
  //   pin, port or       ended; what was placed stays
  //   attribute placing
  //   a text edit        committed -- only when `commitText`: the
  //                      keyboard's shortcuts, and losing focus, leave it
  //                      open
  //
  // Color picking is Color Preferences' own, and is left alone; so is
  // anything while the left button is down.
  void endLiveMode(bool commitText);

  // Ctrl+R and Ctrl+M are the live mode's own: they turn floating content
  // or the tap tool's tap.
  bool ownsTurnKeys() const;

  // What a click at `scenePos` would pick, best first -- for asking what
  // is under the cursor without picking it (cross-probing).
  QList<QGraphicsItem *> elementsAt(const QPointF &scenePos) const {
    return clickHitsAt(scenePos);
  }

  // Items on the canvas that are not the document: floating paste or
  // placement content, the rubber band, the inline text editor (its
  // handles and anchors are its children). Hidden for printing.
  QList<QGraphicsItem *> transientItems() const;

  // Cursor shown while pasted content is following the pointer, waiting
  // to be dropped. In one place so it is a one-line change to swap in a
  // custom pixmap later.
  static QCursor placementCursor();

  // The cursor for whichever tool is armed, and for `tool`. In ONE place
  // so that every caller that has to restore it -- arming a tool, and
  // handing the cursor back after a pan -- cannot disagree about which
  // it is.
  QCursor        cursorForTool() const;
  static QCursor cursorFor(SchTool tool);

  // Cursor for the wire tool: two endpoint handles joined by a
  // diagonal, the same vocabulary the editor uses for wire endpoints.
  static QCursor wireCursor();

  // The same two-handles-and-a-segment cursor in the annotation
  // color: drawing a line is the same gesture as drawing a wire, and
  // should look like it.
  static QCursor annotCursor();

  // Rectangle tool: an outlined box with markers on the two opposite
  // corners the gesture places.
  static QCursor boxCursor();

  // Triangle tool: an outlined triangle with markers on its three
  // corners, one per click the gesture takes.
  static QCursor triangleCursor();

  // Ellipse tool: an oval with markers on the two opposite corners of
  // its bounding box -- the same two points the gesture places, which
  // is why it mirrors the box cursor rather than marking the oval
  // itself.
  static QCursor ellipseCursor();

  // Arc tool: an open arc with markers on its two ends and one at its
  // midpoint -- the three points the gesture places, in the order it
  // places them.
  static QCursor arcCursor();

  // Coil and zigzag: two-corner shapes like the box, so the markers sit
  // on the two points the gesture places, with the shape's own glyph
  // between them.
  static QCursor coilCursor();
  static QCursor zigzagCursor();

  // Ends any open live-edit session (inline text or control-point
  // handles), applying or discarding text changes. Public because focus
  // loss is driven by the view, not by any event this class sees --
  // clicking into another panel never produces a mouse event here.
  // Safe to call with no session open.
  void endLiveEdit(bool commitText) { exitLiveEdit(commitText); }

  // Shows or hides endpoint handles for a selected electrical element.
  //
  // Wires get their control-point handles from plain SELECTION rather
  // than from double-click live-edit: selecting a wire and dragging an
  // end is the natural gesture, and requiring a double-click first
  // would be a step nobody expects. Dragging the wire's body still
  // moves the whole wire, because a press that misses the handles falls
  // through to the ordinary move path.
  //
  // THE SELECTION RIDES WITH EACH EDIT (Robert, 2026-11-19). Every
  // document command remembers the selection just BEFORE it and just
  // AFTER it -- elements, block pins and pin labels, or a clicked
  // attribute; never a picked wire point, a place rather than an object.
  // Undo puts back the before-selection, redo the after-selection, of
  // what of it is still in the drawing. Selection changes on their own
  // are no undo steps.
  //
  // BEFORE is the selection as it stood when the program was last idle:
  // an edit that changes the selection as it goes (a delete deselects
  // what it removes) does so in the same event as its push, before that
  // is updated. AFTER is the selection when the program is next idle, so
  // a tool that selects what it made just after pushing is counted.
  //
  //   selectionTouched()  the selection or focus changed: the idle
  //                       snapshot is to be updated
  //   commandPushed()     a new command, `cmd`: noted; `live` is every
  //                       command still on the stack -- notes for the
  //                       others are dropped
  //   commandMerged()     the top command took in another: its AFTER
  //                       follows
  //   undoStepped()       an undo (`after` false) or redo (true) of `cmd`
  //                       is done: every selection cleared, then the
  //                       noted one put back; then what updtSelHandles()
  //                       does
  void selectionTouched();
  void commandPushed(const QUndoCommand               *cmd,
                     const QSet<const QUndoCommand *> &live);
  void commandMerged(const QUndoCommand *cmd);
  void undoStepped(const QUndoCommand *cmd, bool after);

  // Overlapping pins merged after `cmd` was pushed or took in another
  // (SymPinOverlap.h): each merge is redone after `cmd` and undone before
  // it. Only while Allow Overlapping Pins is off, in a symbol.
  void mergeOverlapsAfter(const QUndoCommand *cmd);
  void notePinPlaces();

  // Driven by the scene's selectionChanged, and re-run after a move so
  // the handles follow the wire they belong to.
  void updtSelHandles();

  // --- Modal tools ---
  //
  // See SchTool. While a tool is armed, selection is suspended and
  // clicks build geometry; Escape or a right-click disarms it.
  void    setTool(SchTool tool);
  SchTool currTool() const;

  // --- What the user is currently working on ---
  //
  // Exactly one of three things is active at a time, and each permits a
  // different set of operations. Keeping them mutually exclusive is
  // what stops the scattered "is a point picked? is text active?"
  // guards from multiplying, and gives one place to answer what Cut,
  // Copy and Delete act on.
  //
  //   Elements  the ordinary scene selection. Everything works.
  //   AttrText  one component's attribute label, for moving or editing.
  //             Cut/Copy/Delete do NOT apply -- the label belongs to
  //             its symbol, and removing it means hiding it, not
  //             deleting a record.
  //   Point     one connection coordinate, as a drag handle only. Same
  //             exclusion.
  enum class Target { Elements, AttrText, Point };

  // Which, from the focus (InteractFocus).
  Target activeTarget() const;

  // --- Attribute text ---
  //
  // A component's text children are picked BEFORE the component body,
  // so a label lying inside the symbol's outline is still reachable --
  // which the old "hit-test, then walk up to the top-level parent"
  // could never do.
  //
  // Only children of components qualify. A top-level SchItemText is a
  // SPICE directive or comment and stays an ordinary element:
  // band-selectable, movable, deletable.
  sch::render::SchItemText *attrTextAt(const QPointF &scenePos) const;
  void                      selectAttrText(sch::render::SchItemText *text);
  void                      clearAttrText();
  void                      updtAttrTextDecor();

  // Opens the inline editor on the active label: the label is hidden
  // and a horizontal edit box appears over where it was displayed.
  void beginAttrTextEdit();

  // --- Hierarchical block pins ---
  //
  // A block's pins are click targets of their own, as in QSpice: the
  // pin's point (within the pick radius) or its label. A press drags the
  // pin (PartsGesture), a double-click edits its label, and a right-click
  // opens the pin menu. Pins of ordinary symbols are not reachable:
  // their symbol is fixed.
  sch::render::SchItemPin *blockPinAt(const QPointF &scenePos,
                                      bool          *onLabel = nullptr) const;

  // The PART at `scenePos` -- a block's pin (its point), a block pin's
  // label, or any symbol's displayed attribute. False if none.
  bool partAt(const QPointF &scenePos, SelPart &part) const;

  // The parts selected: the PartsFocus, or a lone active label.
  QList<SelPart> currentParts() const;

  // These parts -- of one component -- selected on their own: nothing
  // else selected, a box on each. Empty lets the focus go.
  void selectParts(const QList<SelPart> &parts);

  // The inline editor on a block pin's label, positioned over it as for
  // an attribute label.
  void beginPinLabelEdit(sch::render::SchItemPin *pin);

  // The CENTER anchor was picked in a pin label's editor: centered, a pin
  // label is hidden, so the user is asked first (Yes / No, "Don't ask
  // again" -- for this window only). Yes re-anchors the editor; No
  // leaves it as it was.
  void confirmHidePinLabel();

  // Selects a block pin, with its label, on its own (selectParts()).
  void selectBlockPin(sch::render::SchItemPin *pin);

  // The selected parts' boxes to where the parts now are.
  void updtPartsDecor();

  // The pin menu -- for the pin, or for its label while it is being
  // edited.
  void showPinMenu(sch::render::SchItemPin *pin, const QPoint &globalPos);

  // Pin Order, for the block `pin` belongs to: PinOrderDlg, applied as
  // one undo step.
  void showPinOrder(sch::render::SchItemPin *pin);

  // The pin or attribute whose record is `partNode`, selected as a part
  // -- from a double-click on its name in the properties pane. With no
  // add/remove modifier it REPLACES the selection (a lone attribute
  // becomes the active label, as a click makes it); with one it is added
  // or removed, by the same rules a modifier click follows. Scrolled into
  // view, and the schematic takes the focus. False, doing nothing, for a
  // part that is not displayed (an internal pin, hidden text) or not
  // found.
  bool choosePart(const NodePtr &partNode, Qt::KeyboardModifiers mods);

  // `part` is selected one way or another: as an element (a symbol's own
  // pin or text), as the active attribute label, or among a component's
  // selected parts.
  bool isPartSelected(const sch::render::SchItemBase *part) const;

  // The selection outline or box of the selected part `partNode` drawn as
  // a flash (SelFlashTarget); every other one drawn as usual. Null: none.
  void flashSelectedPart(const NodePtr &partNode);

  // --- Highlight Net ---
  //
  // One net or bus at a time, on this sheet, never saved: see
  // nethighlight::members() for what it lights. Recomputed after every
  // edit, undo and redo (updtNetHighlight()), and gone at the next left
  // click in the schematic.

  // Whether `item` -- a wire, bus or net label -- belongs to the net or
  // bus now highlighted. What the Highlight Net entry shows checked.
  bool isNetHighlighted(const sch::render::SchItemBase *item) const;

  // Highlights the net or bus of `item` (a wire, bus or net label),
  // replacing any other; or, with `on` false, clears the highlight.
  void highlightNet(sch::render::SchItemBase *item, bool on);

  void clearNetHighlight();

  // Follows an edit: the highlight is worked out again from the anchor
  // record, or from the name if that is gone; cleared when nothing
  // carries it any more.
  void updtNetHighlight();

  // Add Port, for the hierarchical block `block`: a pin marker follows
  // the pointer, held to the box, and each click adds a port there
  // (PinPlaceActivity). False, doing nothing, for anything else.
  bool beginAddPort(sch::render::SchItemBase *block);

  // --- A SYMBOL document (SymViewInteract.cpp) ---
  //
  // Its pins, texts and graphics are top-level elements; components,
  // wires and the built-in hotkeys have no place in it.
  void setSymbolDocument(bool on) { symbolDoc = on; }
  bool isSymbolDocument() const { return symbolDoc; }

  // Allow Overlapping Pins (SymPinOverlap.h). On for every symbol
  // opened. setAllowOverlappingPins() sets it with no undo step, for a
  // document just opened; changeAllowOverlappingPins() is the user's
  // change, an undo step that merges overlapping pins when turned off.
  // While it is off a new pin is refused where the symbol has one, and an
  // edit that brings pins together merges them in its own undo step
  // (commandPushed()).
  void setAllowOverlappingPins(bool on);
  void changeAllowOverlappingPins(bool on);
  bool allowOverlappingPins() const { return allowOverlapPins; }

  // Undo, as the window's Undo does it: a merge of overlapping pins that
  // went with the command is taken back first, then the command.
  void undoStep();

  // The Pin tool: a pin marker follows the pointer, snapped to the pin
  // grid, and each click adds a pin there -- Pin#, one undo step -- until
  // Escape or a right click (PinPlaceActivity, with no block). False,
  // doing nothing, but in a symbol document.
  bool beginSymPinPlace();

  // Where a new symbol pin would go for the pointer at `scenePos`.
  Point newSymPinPoint(const QPointF &scenePos) const;

  // A new pin at `at` as one undo step, "Add Pin": labeled Pin# -- its
  // 0-based pin record number -- facing into the symbol's box (its
  // largest rectangle) as Add Port's do; Input, float(64 bit double) on
  // a DLL symbol (Robert). False, with nothing added, where the symbol
  // already has a pin and overlapping pins are not allowed.
  bool addSymPinAt(const Point &at);

  // The symbol's box: its largest top-level rectangle. Null if none.
  QRectF symbolBox() const;

  // ATTRIBUTE ORDER: a symbol's text records in a new order -- the Text
  // Order dialog (PinOrderDlg) on the texts under `symNode`, starting on
  // `current` (null: the first), then one undo step. From a symbol's text
  // or its canvas in the symbol editor, and from a component or one of
  // its attributes on a schematic, where it is that instance's copy that
  // changes (Robert, 2026-11-20).
  //
  // Fully reorderable, the RefDes included: position is meaning -- the
  // first is the RefDes, on a DLL or hierarchical symbol the second is
  // the file name, and the rest are netlisted in order -- which the
  // dialog's note says, and which is the user's to weigh.
  void showTextOrder(const NodePtr &symNode, const NodePtr &current);

  // Add Attribute, for the block or component `comp`: a tether
  // follows the pointer, and each click adds an attribute there
  // (AttrPlaceActivity). False, doing nothing, for anything else.
  bool beginAddAttribute(sch::render::SchItemBase *comp);

  // Where a new port on `block` would go for the pointer at `scenePos`:
  // snapped to the pin grid in the block's frame, held inside its box or
  // on its edges.
  Point newPortPoint(const QGraphicsItem *block, const QPointF &scenePos) const;

  // A new port on `block` at `at` (its frame) as one undo step, "Add
  // Port": labeled Pin# -- its 0-based pin record number -- facing into
  // the box from the edge it is on, QSpice's form otherwise. False, with
  // nothing added, if a pin of the block is already there.
  bool addPortAt(QGraphicsItem *block, const Point &at);

  // A new attribute on `comp` at `at` (its frame) as one undo step, "Add
  // Attribute": reading Attr# -- its 0-based text record number, the
  // RefDes being 0 -- at the size and alignment of the symbol's last
  // VISIBLE attribute record, else 0.681, its text to the right of its
  // anchor and centered on it. False if `comp` has no symbol.
  bool addAttributeAt(QGraphicsItem *comp, const Point &at);

  // --- Connection-point selection ---
  //
  // Clicking near a wire endpoint, net anchor or junction picks THAT
  // COORDINATE rather than the element under the cursor, and dragging
  // it moves every element that meets there -- wire endpoints, net
  // anchors and junctions together. That is what stops a drag silently
  // tearing a junction apart, which the old per-wire control-point drag
  // did.
  //
  // The point is a drag HANDLE, not a selection: Cut, Copy and Delete
  // continue to mean whole elements, and are no-ops while a point is
  // picked. Giving a coordinate those verbs would need meanings they
  // do not obviously have.
  //
  // PINS are never moved. A pin belongs to its component and cannot
  // travel on its own, so dragging a point off a pin is a deliberate
  // disconnect.
  bool pickPointAt(const QPointF &scenePos);
  bool pointPicked() const;
  void clearPickedPoint();

  // Takes the descriptions of any picked net labels down for a drag, and
  // puts them back afterwards.
  void setPickedDescHidden(bool hidden);

  // Moves everything at the picked point to the snapped cursor.
  void updtPointDrag(const QPointF &scenePos, Qt::KeyboardModifiers mods);
  void finishPointDrag();
  void cancelPointDrag();

  // Scene distance corresponding to the configured pick radius at the
  // current zoom.
  double pickRadiusScene() const;

  // --- Insert vertex ---
  //
  // Ctrl+click on a wire's body splits it PROVISIONALLY at that point
  // and leaves a drag box there. The split is scene-only: the document
  // tree is untouched, so saving mid-hold cannot write a wire the user
  // never committed to, and there is nothing on the undo stack to
  // unwind.
  //
  // From there, exactly one of two things happens:
  //   - The box is dragged, and on release the two halves are no longer
  //     collinear. That is a real change, so the split and the move
  //     commit together as ONE undo step.
  //   - Anything else -- the box is never dragged, or it is dragged
  //     somewhere that leaves the halves collinear (including back to
  //     where it started, or onto one of the wire's own ends, which
  //     would make a zero-length segment). Nothing changed, so the
  //     whole gesture is unwound and NOTHING reaches the undo stack.
  //
  // So the rule is simply: the gesture is a no-op unless the wire's
  // shape actually changed.
  //
  // ONE draggable point, not two: the split produces two endpoints at
  // the same coordinate and they move together. Letting them separate
  // would tear the wire apart, which is not what the gesture is for.
  bool beginInsertVertex(const QPointF &scenePos);
  void updtInsertVertex(const QPointF &scenePos, Qt::KeyboardModifiers mods);

  // True while a provisional split is on screen.
  bool vertexHeld() const;

  // Whether scenePos hits the drag box, so a press can start the drag
  // rather than dismissing the vertex.
  bool hitsVertexBox(const QPointF &scenePos) const;

  // Ends the held state: commits if the shape changed, unwinds
  // otherwise. Safe to call when nothing is held.
  void releaseVertex();

  // What Select is pointing at beyond the element selection: an active
  // label, a picked point or a held vertex -- at most one. See
  // InteractFocus.
  std::shared_ptr<InteractFocus> focus;

  // `next` becomes the focus; the one before is let go by its own rule
  // (InteractFocus::release()).
  void setFocusTo(const std::shared_ptr<InteractFocus> &next);

  // The focus is let go by its own rule, and there is none.
  void releaseFocus();

  // Escape: the focus is dropped -- a held vertex unwound.
  void escapeFocus();

  // The focus, if it is of that kind; else null.
  std::shared_ptr<LabelFocus>  labelFocus() const;
  std::shared_ptr<PointFocus>  pointFocus() const;
  std::shared_ptr<VertexFocus> vertexFocus() const;
  std::shared_ptr<PartsFocus>  partsFocus() const;

  // The active label, or null.
  sch::render::SchItemText *activeLabel() const;

  // Snaps an ELECTRICAL point -- a wire endpoint, a net anchor, a pin --
  // to the 100-unit grid, unconditionally. Pins are always on it, so
  // anything that is to connect to one must be too; no modifier offers
  // a finer grid for electrical items. Shift's 10-unit grid is for
  // graphics only -- see snapGraphicPoint().
  Point snapWirePoint(const QPointF &scenePos) const;

  // The element's editable state, for one text-editing session: see
  // EditTextSessionCmd. Captured when editing starts, restored on
  // cancel, and compared at commit to decide whether anything changed.
  SchTextSession captureTextSession(sch::render::SchItemBase *item) const;
  void           applyTextSession(sch::render::SchItemBase *item,
                                  const SchTextSession     &state) const;

  // Snap step for GRAPHICS: the 100-unit grid, or 10 while Shift is
  // held. Used by every graphics gesture, so they cannot disagree.
  qreal graphicSnapStep(Qt::KeyboardModifiers mods) const;

  // A graphics point snapped by graphicSnapStep().
  Point snapGraphicPoint(const QPointF        &scenePos,
                         Qt::KeyboardModifiers mods) const;

  // Cursor for the text drops: a page, since what is being placed is a
  // block of text rather than geometry.
  static QCursor textCursor();

  // See setController(). Null only before the view sets it.
  InteractController *controller = nullptr;

  // The text-editing activity, while the editor is open; null otherwise.
  std::shared_ptr<TextEditActivity> textEditing() const;

  // The open inline editor, and the element it edits; null otherwise.
  SchEditText              *editor() const;
  sch::render::SchItemBase *editedElement() const;

  // The element handles or the editor are open on, if any -- what a turn
  // acts on when nothing is selected.
  sch::render::SchItemBase *liveEditTarget() const;

  // The control-point handles, if they are the focus; else null.
  std::shared_ptr<HandlesFocus> handlesFocus() const;

  // Handles on `item` become the focus. `fromSelection`: see
  // HandlesFocus.
  void showHandles(sch::render::SchItemBase *item, bool fromSelection);

  // The press state every left press records first: where, and nothing
  // picked yet. See handleMousePress().
  void notePress(QMouseEvent *event);

  // Puts the original wire back and drops the preview, touching neither
  // the model nor the undo stack. Safe to call when nothing is held.
  void unwindVertex();

  // The floating content for the cursor at `cursorScene`, dropped as one
  // undo step, or thrown away -- the placement's own (PlacingActivity),
  // for a drag and drop, where Qt sends drag events instead of mouse
  // events. Nothing when nothing floats.
  void updtPlacement(const QPointF &cursorScene);
  void finishPlacement();
  void cancelPlacement();

  // --- Panning (the middle button) ---
  //
  // The same in every activity, so InteractController handles it before
  // any of them sees the event.
  void beginPan(QMouseEvent *event);
  void panMove(QMouseEvent *event);
  void endPan();
  bool panning() const { return isPanning; }

  // The document tree's root container, for edits that add or remove
  // elements. Supplied by the owning view, which owns the tree -- this
  // class deliberately knows nothing about SchView's type.
  // A new tree is a new scene: the highlight is not carried over.
  void setTreeRootNode(const NodePtr &node) {
    treeRoot = node;
    hiliteOn = false;
    hiliteAnchor.reset();
    hiliteName.clear();
  }
  const NodePtr &treeRootNode() const { return treeRoot; }

  // Abandons whatever left-button drag is in progress, restoring the
  // pre-drag state and pushing nothing onto the undo stack -- as if the
  // gesture had never started. Returns false if no drag was active.
  //
  // Reached two ways: Escape, and a right-click while still holding the
  // left button. Both are conventional in schematic and CAD editors,
  // and the right-click version matters most for a long move where the
  // hand is already on the mouse.
  // --- Rotate / mirror ---
  //
  // Acts on the selection, or on nothing if there is none. A single
  // element turns about its own anchor; several turn together about the
  // center of their combined bounds, so their relative geometry is
  // preserved and wires within the selection stay attached to whatever
  // they were attached to.
  //
  // Quarter turns only. A 45-degree turn of POSITIONS would have to
  // carry the sqrt(2) scale that odd rotation codes imply (see
  // sch::core::rotdecode::rotMatrix), which would stretch the whole selection
  // across the schematic -- fine for one symbol's own geometry, not for
  // where things sit.
  enum class Xform { RotateCcw, RotateCw, MirrorX, MirrorY };
  void transformSel(Xform xform);

  // A single selected tap: one 45-degree step, or a mirror, about its
  // pivot end -- see SchItemTap::pivotIndex().
  void transformTap(sch::render::SchItemTap *tap, Xform xform);

  // One step of a transform on a tap's end-to-end vector -- a selected
  // tap's, or the bus tap tool's floating one (TapToolActivity).
  static Point tapVectorAfter(const Point &v, bool rotate, bool ccw,
                              bool mirrorX);

  // Replaces a built-in component with the library's own drawing for
  // its new rotation, keeping the position and the user's label text.
  // Returns false when there is no such variant -- the component then
  // rotates the ordinary way.
  bool swapToVariant(sch::render::SchItemBase *item, int newCode,
                     const Point &newPos, QUndoCommand *gesture);

  // The library's drawing of a built-in component for `newCode`, built
  // as a new item at newPos with the user's label text carried over and
  // its record PARENTLESS; null if there is no such variant.
  QGraphicsItem *buildVariant(sch::render::SchItemBase *item, int newCode,
                              const Point &newPos);

  // Maps a point about a center, for the quarter turns and mirrors. The
  // pivot is given DOUBLED, so it can sit on a half unit -- the center of
  // a span whose ends differ by an odd amount. The result is exact
  // whenever both pivot coordinates are whole or both are half; otherwise
  // (one of each) it is rounded, which needs a graphic with an odd extent
  // on one axis only.
  static Point mapAboutCenter2(const Point &p, const Point &center2, int m11,
                               int m12, int m21, int m22);

  // A COIL's corners and rotate code after a quarter turn or mirror, as
  // QSpice writes them: in and out through p1, p2 and code. The pivot
  // and 2x2 as for mapAboutCenter2(). See the definition.
  static void coilAfterXform(Xform xform, const Point &center2, int m11,
                             int m12, int m21, int m22, Point &p1, Point &p2,
                             int &code);

  // A box shape's rotate code after a quarter turn or mirror -- see
  // SchBoxFrame::codeAfterTurn(). The coil, rect, ellipse, zigzag and
  // four-point arc.
  static int boxCodeAfterXform(Xform xform, int code);

  // An element's control points after a quarter turn or mirror: each
  // mapped about the pivot, with a mirror's swaps applied -- see
  // SchItemBase::controlPointAfterMirror(). The pivot and 2x2 as for
  // mapAboutCenter2().
  static QList<Point>
  controlPointsAfterXform(const sch::render::SchItemBase *item, Xform xform,
                          const Point &center2, int m11, int m12, int m21,
                          int m22);

  // The pivot a quarter turn or mirror of `items` uses, DOUBLED. False if
  // there is nothing to turn. Shared by the selection and by content still
  // being placed (PlacingActivity::transform()).
  static bool pivot2Of(const QList<QGraphicsItem *> &items, Point &center2);

  // Sets a component's orientation ABSOLUTELY -- "Rotated 180", not
  // "turn a quarter" -- as the symbol context menu offers. Swaps in the
  // library's drawing for that rotation where there is one.
  void setComponentOrient(sch::render::SchItemBase *item, int newCode);

  // Starts placing a NET NAME label, carrying the next free auto name.
  bool beginNetLabelInsert();

  // The lowest free N-number in this document: N01, N02, ...
  QString nextFreeNetName() const;

  // Right-click menu for a text element -- a SPICE directive, a symbol
  // attribute, or a net label. Each has its own menu, and a different
  // one again while being EDITED, mirroring QSpice.
  //
  // Returns false when there is nothing to show a menu for, so the
  // click can go on to mean whatever it otherwise would.
  // The text element a keystroke or menu should act on: the active
  // attribute label, or a lone selected text element.
  sch::render::SchItemText *selectedTextElement() const;

  // Flips it between SPICE directive and comment. Returns false when
  // there is no text element to act on.
  bool toggleSelectedComment();

  bool showTextElementMenu(const QPoint &globalPos);

  void setContextMenuCb(std::function<void(const QPoint &)> cb) {
    contextMenuCb = std::move(cb);
  }

  // Raised when a right-click lands ON an element, as opposed to empty
  // canvas. MainWin builds the menu, because it owns the actions.
  void setElementMenuCb(std::function<void(const QPoint &)> cb) {
    elementMenuCb = std::move(cb);
  }

  void rotateSel(bool ccw);
  // aboutHorizontalAxis is currently never true: QSpice offers one
  // mirror, across the VERTICAL axis, and twice restores the original.
  // The horizontal case is kept because transformSel() needs it anyway
  // -- a vertical mirror IS a horizontal one plus a half turn -- and
  // because a menu entry for it is one line if it is ever wanted.
  void mirrorSel(bool aboutHorizontalAxis);

  bool cancelActiveDrag();

  // Removes the selection, or -- when nothing is selected -- whatever
  // element is under the mouse cursor. Returns false if there was
  // nothing to delete.
  //
  // Junctions are never deleted this way: they are derived from the
  // wires and reappear immediately, so offering to delete one would be
  // a lie.
  bool deleteSelectionOrUnderCursor();

  // Edit > Align and Distribute (Arrange.h): The selected components aligned or
  // distributed as one undo step, the wires on their pins stretched to
  // follow -- diagonal if need be.  Other selected items stay.  False if
  // too few components are selected or none would move.
  bool arrangeSelection(arrange::Op op);

  // How many components are selected, for enabling Arrange.
  int selectedComponentCount() const;

  // TEMPORARY, for comparing anchor rules against QSpice: applies the
  // current net rules (SchConnect::updtNetAnchors()) to EVERY net in the
  // document -- labels and grounds -- as one undo step. Returns the
  // number of nets whose anchor changed.
  int reAnchorAllNets();

  // Invert OverBar on EVERY character of a text element or net label, as
  // one undo step -- the context menu's action when not editing.
  void invertOverbarsOf(sch::render::SchItemBase *item);

  // Invert Case on EVERY letter of a text element, as one undo step.
  void invertCaseOf(sch::render::SchItemBase *item);

  // How a menu's property entries (PropMenu) apply to `item`: one undo
  // step -- or, while EDITING it, straight onto the element and the open
  // editor. See showTextElementMenu().
  PropMenu::Target propTarget(sch::render::SchItemBase *item, bool editing);

  // The menu for SEVERAL selected parts, right-clicked on one of them:
  // Font Size and Text Color for their labels and attributes, Delete for
  // their pins. See PartsFocus.
  void showPartsMenu(const QPoint &globalPos);

  // The selected parts' PINS deleted, one undo step; a beep if there are
  // none. Delete with parts selected, and the parts menu.
  void deleteParts();

  // --- Net labels by name ---
  //
  // Net names compare IGNORING CASE; see sameNetName().

  // Invert Case on a net label: every label of its name, ignoring case,
  // takes its new spelling, and their wires follow -- one undo step.
  void invertNetCase(sch::render::SchItemNet *net);

  // Update All with Same Name, from the editing menu: the open edit of
  // `net` commits, and every other label that had its old name takes
  // its new one, wires following -- one undo step.
  void updtAllWithSameName(sch::render::SchItemNet *net);

  static bool sameNetName(const QString &a, const QString &b);

  bool textEditCanUndo() const;
  bool textEditCanRedo() const;
  bool textEditUndo();
  bool textEditRedo();

  // Called whenever anything changes that the Edit menu's enabled
  // states depend on: an edit session starting or ending, or its
  // selection changing. Enabled state isn't cosmetic here -- a disabled
  // QAction doesn't fire its shortcut at all, so Ctrl+X would be dead
  // during editing if Cut stayed grayed out from the (necessarily
  // empty) scene selection.
  //
  // A callback rather than a signal because this class is not a QObject
  // and doesn't know its owner's concrete type -- see the note on why
  // it's kept independent of the view class.
  void setEditStateChangedCb(std::function<void()> callback) {
    editStateChangedCb = std::move(callback);
  }

  // A short message for the status bar -- which of several stacked
  // elements a click picked, say.
  void setStatusMsgCb(std::function<void(const QString &)> callback) {
    statusMsgCb = std::move(callback);
  }

protected:
  enum class SelOperation { Replace, Add, Remove };

  // The gesture in flight -- see InteractGesture. `next` becomes it, and
  // is told so (begin()).
  void startGesture(const std::shared_ptr<InteractGesture> &next);

  // Every net label named `oldName`, ignoring case -- except `skip` and
  // grounds -- renamed to `newName`, each applied at once and recorded
  // under `gesture`. The caller runs the connectivity pass and pushes.
  void renameNetLabels(const QString &oldName, const QString &newName,
                       sch::render::SchItemNet *skip, QUndoCommand *gesture);

  void applySel(const QRectF &sceneRect, bool inclusive,
                SelOperation operation);

  // A band started inside the block `scope`: its PARTS -- pins (by their
  // point; the label comes with), pin labels, attributes -- the band
  // touches (inclusive) or encloses, and never the block itself.
  void applyPartsSel(QGraphicsItem *scope, const QRectF &sceneRect,
                     bool inclusive, SelOperation operation);

  // The unselected hierarchical block whose BOX holds `scenePos`, or null
  // -- where a band selects that block's parts.
  QGraphicsItem *blockInteriorAt(const QPointF &scenePos) const;

  SelOperation currSelOperation(Qt::KeyboardModifiers mods) const;

  // Parts -- of one component -- added to or taken from the parts
  // selected, by a modifier click or band. Refused with a beep while
  // whole elements are selected, or for another component's parts.
  void modifyParts(const QList<SelPart> &changes, SelOperation operation);

  // The PARTS an enclosing band at `sceneRect` holds -- block pins (their
  // points; a pin's label then goes with it), block pin labels without
  // their pin, displayed attributes -- when they all belong to ONE
  // component that the band does not hold whole. Empty otherwise.
  QList<SelPart> partsEnclosedBy(const QRectF &sceneRect) const;

  // --- Picking ---
  //
  // CLICKING and DRAGGING ask different questions of the same point:
  //   - a click picks the best element actually HIT -- an outline, a
  //     stroke, text, a pin, a symbol body, a filled interior; never
  //     the inside of a hollow shape;
  //   - a drag grabs only a firm hit or a symbol body, or an element
  //     already selected (whose inside then counts too); anything else
  //     starts a rubber band.
  //
  // Every pick in the view goes through hitsAt(), so selecting, the
  // context menu, double-click and Delete-under-the-cursor agree.
  struct PickHit {
    QGraphicsItem                     *item = nullptr; // top-level element
    sch::render::SchItemBase::HitLevel level =
        sch::render::SchItemBase::HitLevel::None;
  };

  // Stroke tolerance, in device pixels, at any zoom.
  static constexpr double kPickTolerancePx = 4.0;

  // Every selectable top-level element under `scenePos`, Inside hits
  // included, best first: hit level, then kind (text > pins and
  // junctions > symbols > wires and nets > graphics), then smallest
  // area, then the one painted on top.
  QList<PickHit> hitsAt(const QPointF &scenePos) const;

  // What a CLICK can pick there, best first -- hitsAt() without the
  // Inside hits.
  QList<QGraphicsItem *> clickHitsAt(const QPointF &scenePos) const;

  // What a DRAG from there grabs, or null for a rubber band.
  static QGraphicsItem *dragTargetOf(const QList<PickHit> &hits);

  // A plain click, with cycling: clicking again on the same spot -- the
  // pointer not moved away in between -- picks the next of `hits`.
  void clickSelect(const QList<QGraphicsItem *> &hits);

  // Alt+click: a menu of everything a click there could pick. False if
  // there is nothing.
  bool showPickList(const QList<QGraphicsItem *> &hits,
                    const QPoint                 &globalPos);

  // "Component R1", "Wire", "Rectangle" -- for the pick list and the
  // status bar.
  static QString elementLabel(const QGraphicsItem *item);

  // A placed symbol's LOOKUP problems: logged, the first one in the
  // status bar.
  void reportLookups(const SchLookup::Report &report) const;

  void statusMsg(const QString &text) const {
    if (statusMsgCb) statusMsgCb(text);
  }

  // Live-edit. enterLiveEdit() opens the inline text editor on an item
  // with a textKind() (TextEditActivity), or shows its control-point
  // handles (HandlesFocus). exitLiveEdit() ends whichever of those is
  // showing; commitText says whether an editor's text is applied (Enter,
  // click-elsewhere) or discarded (Escape).
  void enterLiveEdit(sch::render::SchItemBase *item);
  void exitLiveEdit(bool commitText = true);

  // Opens the inline editor on `item`'s own text -- the text-editing
  // activity.
  void beginTextEdit(sch::render::SchItemBase *item);

  // The editor on a NEW text element, in the scene but not yet in the
  // document: committing adds it as one undo step named `undoText`,
  // canceling discards it -- see TextEditActivity::setCreating(). False
  // if no editor opened; the element is then still the caller's.
  bool beginNewTextEdit(sch::render::SchItemBase *item,
                        const QString            &undoText);

  // The anchor decoration under the given scene position, or null.
  // Clicks on a decoration reanchor the text and must never be treated
  // as a click outside the editor (which would end the edit).
  SchEditAnchor *anchorAt(const QPointF &scenePos) const;

  void notifyEditStateChanged() const {
    if (editStateChangedCb) editStateChangedCb();
  }

  // Cached, lazily-built cursors shown while rubber-band dragging, so
  // the pixmap/painting work happens once rather than on every mouse
  // move. rubberBandCursorFor() returns the right one for the given
  // operation; makeBadgedSelCursor() builds the add/remove
  // variants (a small dashed-selection glyph with a "+" or "-" badge).
  static QCursor rubberBandCursorFor(SelOperation operation);
  static QCursor makeBadgedSelCursor(bool isAddBadge);

  QGraphicsView *view;
  const Prefs   *prefs;
  QUndoStack    *undoStack;

  // --- The selection set aside while content floats ---
  //
  // beginPlacement() takes the selection down so only the floating
  // content reads as selected; it comes back if the placement ends
  // without a drop (Escape, a right click, the drag leaving the view,
  // another activity starting) and is forgotten when the content is
  // dropped. A placement REPLACED by another (a hotkey cycling through a
  // group) keeps the first one's.

  // The selection as it is, set aside -- see above. Nothing if one is
  // already set aside.
  void saveSelection();

  // The set-aside selection back, minus anything no longer in the scene.
  void restoreSelection();

  // The set-aside selection forgotten: the drop selected the content.
  void forgetSelection();

  bool                   savedSelValid = false;
  QList<QGraphicsItem *> savedItems;           // the scene's selected items
  QList<QGraphicsItem *> savedPartItems;       // a PartsFocus's parts' items...
  QList<int>             savedPartKinds;       // ...and their SelPart::Kind
  QGraphicsItem         *savedLabel = nullptr; // the active label

  // While beginPlacement() replaces one placement with another: the
  // ending one leaves the set-aside selection alone.
  bool replacingPlacement = false;

  // Panning state (middle-button drag).
  bool   isPanning = false;
  QPoint lastPanViewportPos;

  // Left-button press/click/drag state.
  bool           leftButtonDown = false;
  QPoint         pressViewportPos;
  QPointF        selAnchorScenePos;
  QGraphicsItem *pressedItem = nullptr; // what a drag would grab

  // The drag in progress, if any. Shared, not unique: a gesture's own
  // commit can end up canceling the gesture in flight (a push that
  // changes the selection, say), and the copy the caller holds keeps it
  // alive until its function returns.
  std::shared_ptr<InteractGesture> dragGesture;

  // What a click at the press point could pick, best first.
  QList<QGraphicsItem *> pressClickHits;

  // Click cycling: the candidates of the last plain click, which of
  // them it picked, and where. Pointers are only COMPARED, never
  // followed -- an element deleted since is simply a mismatch.
  QList<QGraphicsItem *> cycleItems;
  int                    cycleIndex = -1;
  QPoint                 cycleViewportPos;

  // A selected net's anchor, marked with a handle -- QSpice shows where
  // a label attaches, connected or not. UI-only, like the live-edit
  // handles; rebuilt from updtSelHandles() whenever the selection or the
  // undo stack changes, and carried along during a move-drag or a
  // placement.
  struct NetAnchorMark {
    sch::render::SchItemNet *net  = nullptr;
    SchEditHandle           *mark = nullptr;
  };

  QList<NetAnchorMark> netAnchorMarks;

  void clearNetAnchorMarks();
  void updtNetAnchorMarks();
  void followNetAnchorMarks(); // reposition only, during a drag

  NodePtr treeRoot;

  // --- Highlight Net: the record it was asked for and its net's name
  // then. Held weakly: a deleted anchor must not be kept alive by this.
  bool                    hiliteOn = false;
  std::weak_ptr<TreeNode> hiliteAnchor;
  QString                 hiliteName;

  // Marks the scene items built from `nodes`, and unmarks every other.
  void markNetHighlight(const QSet<const TreeNode *> &nodes);

  // The pivot of the last GROUP turn and what it left behind, so the
  // next turn of the same group reuses it -- see transformSel().
  bool                  lastXformValid = false;
  Point                 lastXformPivot2;
  int                   lastXformUndoIndex = -1;
  QSet<QGraphicsItem *> lastXformSel;

  std::function<void()>                editStateChangedCb;
  std::function<void(const QString &)> statusMsgCb;

  // Raised when a right-click lands on empty canvas with no gesture in
  // flight. MainWin owns the menu, because it owns the QActions.
  std::function<void(const QPoint &)>             contextMenuCb;
  std::function<void(const QPoint &)>             elementMenuCb;

  // confirmHidePinLabel()'s "Don't ask again": this window, this
  // session.
  bool askHidePinLabel = true;

  // See selectionTouched(). Shared pointers, so this header needs only
  // the type's name.
  std::shared_ptr<SelNote> currentSelection() const;
  void                     restoreSelection(const SelNote &note);
  void                     refreshIdleSelection();

  std::shared_ptr<SelNote> idleSelection; // as of the last idle moment
  bool                     idleQueued = false;
  const QUndoCommand      *afterOwed  = nullptr; // pushed, AFTER not yet noted
  QHash<const QUndoCommand *, std::pair<std::shared_ptr<SelNote>,
                                        std::shared_ptr<SelNote>>>
      selNotes; // per command: before, after

  // See setSymbolDocument() and setAllowOverlappingPins().
  bool symbolDoc        = false;
  bool allowOverlapPins = true;

  // Per command, the pin merges that went with it (mergeOverlapsAfter()),
  // and where the pins were when the stack last changed -- to tell the
  // pins an edit moved from those it did not.
  QHash<const QUndoCommand *, QList<std::shared_ptr<AddRemElemsCmd>>> pinMerges;
  SymPinOverlap::Places                                               pinPlaces;

  // A press on a part not selected -- a pin, a pin label, an attribute.
  // A drag from it is a band; only a CLICK selects it (or, with the
  // modifiers, adds or removes it), on the release.
  // Held as its two fields (SelPart is only declared here); kind is
  // SelPart::Kind's value, and the item null when there is none.
  sch::render::SchItemBase *pressedPartItem = nullptr;
  int                       pressedPartKind = 0;
};
