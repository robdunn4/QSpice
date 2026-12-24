#pragma once

#include <QList>
#include <QPointF>
#include <QRectF>

#include <memory>
#include <utility>

#include <ArgUtils.h>
#include <ItemTree.h>

#include "InteractFocus.h"

class HandlesFocus;
class QGraphicsView;
class QGraphicsItem;
class QGraphicsRectItem;
class QMouseEvent;
class SchViewInteract;

namespace sch::render {
class SchItemBase;
class SchItemPin;
}

// A mouse GESTURE: what one press-drag-release of the left button is
// doing. One object per drag, created when the drag begins and gone when
// it ends -- so whatever it holds (a snapshot of where things started,
// the rubber band on screen) cannot outlive it or leak into the next one.
//
//   RubberBandGesture   dragging a selection rectangle
//   MoveGesture         moving the selection (wires attached stretch)
//   HandleGesture       a live-edit handle: a shape's or wire's point
//   TextSelectGesture   selecting text inside the inline editor
//   VertexGesture       the vertex Ctrl+click put into a wire
//   PointGesture        a picked connection point
//   LabelGesture        a component's attribute label
//   BlockResizeGesture  a hierarchical block's box, by a handle
//   PartsGesture        selected parts of one component
//
// Each ends exactly one of two ways:
//
//   commit()  the button came up: the result is kept, and pushed to the
//             undo stack as one step if anything changed
//   cancel()  abandoned -- Escape, a right-click, a lost release, or
//             another activity starting: everything is put back and its
//             temporary items are removed
//
// Step 4 of the state-machine refactor (QSchEdit_State_Machine_Analysis).
// SchViewInteract still decides at the press which gesture a drag starts,
// and holds the one in flight; that decision moves to the activities in
// step 5. The geometry and undo commands are as they were in
// SchViewInteract's handlers, moved here unchanged.
class InteractGesture {
public:
  enum class Kind {
    RubberBand,
    Move,
    Handle,
    TextSelect,
    Vertex,
    Point,
    Label,
    Resize,
    Parts
  };

  explicit InteractGesture(SchViewInteract &owner) : interact(owner) {}
  virtual ~InteractGesture() = default;

  InteractGesture(const InteractGesture &)            = delete;
  InteractGesture &operator=(const InteractGesture &) = delete;

  virtual Kind kind() const = 0;

  // Called once it is the gesture in flight.
  virtual void begin() {}

  // The pointer moved with the button down.
  virtual void update(QMouseEvent *event) = 0;

  // The button came up. True when the selection handles need rebuilding
  // afterwards (the selection, or the element they sit on, changed).
  virtual bool commit(QMouseEvent *event) = 0;

  virtual void cancel() = 0;

  // True for the gestures that are no longer in flight while their
  // commit() runs -- those whose commit can start something else (a
  // label's click opens its editor) or that work on a FOCUS (a picked
  // point, a held vertex) which outlives the drag.
  virtual bool endsBeforeCommit() const { return false; }

  // Temporary items it has in the scene -- not the document.
  virtual QList<QGraphicsItem *> items() const { return {}; }

protected:
  SchViewInteract &interact;
};

// Dragging from empty canvas, or from anything not selected -- a drag
// SELECTS, it does not move; only a drag on the selection moves it.
// Downward on screen is inclusive (touching counts), upward exclusive
// (only what is enclosed); see SchViewInteract::applySel().
//
// Started inside an unselected hierarchical BLOCK's box, it selects that
// block's parts and nothing else -- never the block itself.
class RubberBandGesture : public InteractGesture {
public:
  using InteractGesture::InteractGesture;
  ~RubberBandGesture() override;

  Kind                   kind() const override { return Kind::RubberBand; }
  void                   begin() override;
  void                   update(QMouseEvent *event) override;
  bool                   commit(QMouseEvent *event) override;
  void                   cancel() override;
  QList<QGraphicsItem *> items() const override;

protected:
  // Removes the band; `apply` selects with it.
  void end(bool apply, Qt::KeyboardModifiers mods);

  QGraphicsRectItem *band      = nullptr;
  bool               inclusive = true; // until the direction is known
  QGraphicsItem     *scope     = nullptr; // the block it started in, if any
};

// Dragging the selection. Wires with an end on it stretch, junction dots
// on it travel with it; the whole thing is one undo step.
class MoveGesture : public InteractGesture {
public:
  using InteractGesture::InteractGesture;

  Kind kind() const override { return Kind::Move; }
  void begin() override;
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;

protected:
  // A wire endpoint that follows the selection without the wire itself
  // being selected: the wire stays put at one end and stretches.
  //
  // Index is the wire's own control-point index, and origin is its
  // pre-drag value -- captured once at the start, so every mouse-move
  // recomputes from the original rather than accumulating, exactly as
  // the moved items do. That's what keeps a long drag from drifting.
  struct StretchEndpoint {
    sch::render::SchItemBase *wire  = nullptr;
    int                       index = -1;
    Point                     origin;
  };

  // A junction dot sitting on a coordinate the selection is moving.
  //
  // Junctions are derived state, reconciled by
  // SchConnect::updtJunctions() off the undo stack -- which only runs
  // when the gesture is pushed. Without carrying them through the drag
  // the dot stays behind while its wires move, snapping into place only
  // on release.
  struct DragJunction {
    sch::render::SchItemBase *junction = nullptr;
    Point                     origin;
  };

  // What else moves with the selection, and on which grid -- worked out
  // once, at the start.
  void buildPlan();

  // The translation to apply this frame: the raw accumulated delta
  // snapped to snapStep -- or, for a wholly graphical move with Shift
  // held, to the 10-unit fine grid.
  //
  // Snapping the DELTA rather than each item's target position is
  // deliberate. Snapping targets independently pulls every item onto
  // the grid individually, so a selection whose items sit on different
  // offsets is silently deformed by the first drag -- and a stretched
  // wire endpoint would be snapped away from the pin it is attached to.
  // A snapped delta preserves every relative position in the selection
  // and keeps anything already on-grid on it.
  QPointF snappedDelta(Qt::KeyboardModifiers mods) const;

  // The items moved and where each started. totalDelta accumulates the
  // raw (unsnapped) mouse movement since the start, so each item's
  // target is always computed fresh from its original position rather
  // than by compounding per-frame deltas -- what lets the position be
  // grid-snapped cleanly on every move instead of drifting.
  QList<QGraphicsItem *> moveItems;
  QList<QPointF>         oldPos;
  QPointF                totalDelta;
  QPointF                lastScenePos;

  QList<StretchEndpoint> stretchPoints;
  QList<DragJunction>    dragJunctions;

  // Grid the delta snaps to: sch::core::kElectricalGrid when anything
  // electrical is involved, sch::core::kGraphicGrid otherwise (made
  // finer by Shift -- see snappedDelta()).
  qreal snapStep = 0.0;

  // Whether anything electrical is involved, moved or stretched.
  // Decides whether Shift's fine grid may apply.
  bool electrical = false;
};

// Dragging one of the live-edit handles: a shape's control point, or a
// wire's end shown by selecting it. Snaps the POSITION -- one point
// landing on the grid, no relative geometry to keep.
class HandleGesture : public InteractGesture {
public:
  HandleGesture(SchViewInteract &owner, std::shared_ptr<HandlesFocus> on,
                int handleIndex)
      : InteractGesture(owner), handles(std::move(on)), index(handleIndex) {}

  Kind kind() const override { return Kind::Handle; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;

protected:
  // Whether the handles it belongs to are still the focus, and have this
  // handle.
  bool valid() const;

  std::shared_ptr<HandlesFocus> handles;
  int                           index = -1;
};

// Dragging out a selection inside the inline text editor.
class TextSelectGesture : public InteractGesture {
public:
  using InteractGesture::InteractGesture;

  Kind kind() const override { return Kind::TextSelect; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;
};

// Dragging the vertex a Ctrl+click held in a wire. The HELD vertex is the
// interaction's (it outlasts the drag); the drag only moves it, and its
// release decides: commit, or unwind if it ends back on the line.
//
// Two ways in: the Ctrl+press that inserts the vertex (`inserting`), which
// follows the drag straight away -- a Ctrl+click that never becomes a
// drag leaves the vertex held, its box waiting to be dragged -- and a
// later press on that box.
class VertexGesture : public InteractGesture {
public:
  VertexGesture(SchViewInteract &owner, bool insert)
      : InteractGesture(owner), inserting(insert) {}

  Kind kind() const override { return Kind::Vertex; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;
  bool endsBeforeCommit() const override { return true; }

protected:
  bool inserting = false; // started by the Ctrl+press that inserted it
  bool dragged   = false; // past the click tolerance
};

// Dragging a picked connection point, with everything that meets there.
// The pick itself is the interaction's: releasing without moving leaves
// it picked.
class PointGesture : public InteractGesture {
public:
  using InteractGesture::InteractGesture;

  Kind kind() const override { return Kind::Point; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;
  bool endsBeforeCommit() const override { return true; }
};

// Pressing the ACTIVE attribute label: a drag moves it, and a press that
// never becomes a drag opens its editor on release.
class LabelGesture : public InteractGesture {
public:
  // `grabScenePos`: where the label was pressed.
  LabelGesture(SchViewInteract &owner, const QPointF &grabScenePos);

  Kind kind() const override { return Kind::Label; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;
  bool endsBeforeCommit() const override { return true; }

protected:
  QPointF grabParent;      // the press, in the symbol's coordinates
  Point   origin;          // the label's position when pressed
  bool    dragged = false; // past the slack: a drag, not a click
};

// Something wired to a point: a wire's end (`index` its control
// point), or a net label or junction moved whole (`index` -1), with
// where it was.
struct AttachedEnd {
  sch::render::SchItemBase *item  = nullptr;
  int                       index = -1;
  Point                     origin;
};

// A hierarchical block's box and its new pins -- shared by Add Port
// (PinPlaceActivity), the band and the resize.
namespace blockpin {

// A block whose ports are the user's to edit -- add, move, retype,
// rename, select as parts, resize the box: a HIERARCHICAL block (blank
// type) or a DLL block ("Ø(.DLL)"). An ordinary symbol's pins are fixed.
bool isPortBlock(const NodePtr &compNode);

// The block's box, in its own frame: its largest rectangle. Null if it
// has none.
QRectF blockBox(const QGraphicsItem *comp);

// The alignment a NEW pin's label takes at `p` in a box `bounds`: on the
// left edge it hangs right, into the box (WEST); on the right edge left
// (EAST); on the edge drawn at the top, below it, centered; on the
// bottom, above it; inside, as on the left. Vertically centered on the
// side edges -- QSpice's own 7 and 11.
int newPinAlign(const QRectF &bounds, const Point &p);

// A NEW pin's label offset at `p`: on a SIDE edge (and inside), indented
// 10 into the box -- the parent schematic generator's indent; on the top
// and bottom edges, none.
Point newPinOffset(const QRectF &bounds, const Point &p);

} // namespace blockpin

// Dragging a HANDLE of a hierarchical block's box -- one of its two
// corners, opened by double-clicking the block's empty area -- to resize
// it. A graphics box's handle drag, but for the block: the two edges that
// meet at the corner snap to the 100 grid in the block's own frame, and
// the box stays at least one grid step across. Pins ON a moving edge go
// with it, and whatever is wired to them follows; so does attribute text
// sitting on it. Every other pin stays where it is, even if that leaves
// it outside the box. One undo step.
class BlockResizeGesture : public InteractGesture {
public:
  // Edges, in the block's own frame.
  enum Edge { MinX = 1, MaxX = 2, MinY = 4, MaxY = 8 };

  // `on`: the handles, on the block's box rectangle; `corner`: the
  // handle pressed -- the rectangle's control point.
  BlockResizeGesture(SchViewInteract &owner, std::shared_ptr<HandlesFocus> on,
                     int corner, const QPointF &grabScenePos);

  // The block a box rectangle belongs to, when `item` is a hierarchical
  // block's box -- its largest rectangle. Null for anything else.
  static QGraphicsItem *blockOfBox(const sch::render::SchItemBase *item);

  // Where a block box's four handles go: The corners shown at the
  // TOP-LEFT and BOTTOM-RIGHT on screen first, whatever the block's
  // rotation or mirror and whichever corners the record stores, then the
  // other two -- in the box's own coordinates.  Any of them can be
  // dragged: The two edges that meet there move.
  static QList<Point> handleCorners(const sch::render::SchItemBase *rect,
                                    const QGraphicsView            *view);

  Kind kind() const override { return Kind::Resize; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;

protected:
  // A pin or text on a moving edge, and which of its coordinates go
  // with it. Wired ends at a pin travel with that pin.
  struct Rider {
    sch::render::SchItemBase *item = nullptr;
    Point                     origin;
    int                       edges = 0; // the moving edges it is on
    QList<AttachedEnd>        ends;
  };

  // Everything to the box `next` (the block's frame).
  void apply(const QRectF &next);

  // The handles back on the rectangle as it now is.
  void refreshHandles();

  std::shared_ptr<HandlesFocus> handles;
  QGraphicsItem                *comp = nullptr;
  sch::render::SchItemBase *rect = nullptr; // the box's rectangle
  QList<Point>              rectOrigin;     // its two corners
  QRectF                    box;            // as pressed, normalized
  QPointF                   grabLocal;
  int                       edges = 0;
  QList<Rider>              riders;
  bool                      changed = false;
};

// Dragging the selected PARTS of one component (PartsFocus) together:
// pins with their labels and whatever is wired to them, pin labels alone
// (their offsets), attributes. One shared movement, in the component's
// own frame. With a pin among them it snaps to the 100 grid -- the pins
// may leave the box -- and never drops a pin onto one left behind; without, it
// snaps as a label drag does: 10 units, freehand with Shift. One undo step. A
// press that never becomes a drag selects just the part pressed.
class PartsGesture : public InteractGesture {
public:
  PartsGesture(SchViewInteract &owner, const QPointF &grabScenePos,
               const SelPart &pressed);

  Kind kind() const override { return Kind::Parts; }
  void update(QMouseEvent *event) override;
  bool commit(QMouseEvent *event) override;
  void cancel() override;
  bool endsBeforeCommit() const override { return true; }

protected:
  struct Moving {
    SelPart            part;
    Point              origin; // pt1, the label offset, or the position
    QList<AttachedEnd> ends;   // a pin's wired ends
  };

  // Everything moved by `delta` from where it started.
  void applyDelta(const Point &delta);

  QGraphicsItem *comp = nullptr;
  SelPart        pressed;
  QPointF        grabLocal;
  QList<Moving>  moving;
  QList<Point>   others; // the pins left behind
  bool           hasPins = false;
  bool           dragged = false;
  Point          delta; // the movement applied
};
