#pragma once

#include <QList>
#include <QPointF>
#include <Qt>

#include <memory>

#include <ArgUtils.h>

class QGraphicsItem;
class SchEditGuide;
class SchEditHandle;
class SchViewInteract;

namespace sch::render {
class SchItemPin;
class SchItemBase;
class SchItemText;
} // namespace sch::render

// What Select is pointing at when it is not the ordinary element
// selection -- the FOCUS. At most one at a time, held by SchViewInteract;
// starting another lets go of the one before, by that one's rule.
//
//   LabelFocus   a component's attribute label, clicked: it can be
//                dragged, or clicked again to edit
//   PointFocus   a connection point, picked: everything that meets there
//                drags together
//   VertexFocus  a vertex Ctrl+click put into a wire, held: dragging its
//                box bends the wire
//   HandlesFocus an element's control-point handles: a single selected
//                wire's ends, or a shape opened for editing (double-click,
//                or just drawn) -- dragging one moves that point
//
// The plain element selection is no focus at all -- except that a
// single selected wire shows its handles, which follow the selection. Each
// focus owns its decorations (the label's box and tether, the point's box, the
// vertex's preview) and removes them when it is let go.
//
//   release()  let go -- another focus or activity starting, a click
//              elsewhere: a label or point is simply dropped; a held
//              vertex COMMITS if it was moved off the line, else unwinds
//   escape()   Escape: dropped -- a held vertex unwinds
//
// Step 6 of the state-machine refactor (QSchEdit_State_Machine_Analysis).
// The code moved here from SchViewInteract unchanged; before, the three
// lived in separate fields, and nothing stopped a label staying active
// while a point was picked or a vertex inserted.
class InteractFocus {
public:
  enum class Kind { Label, Point, Vertex, Handles, Parts };

  explicit InteractFocus(SchViewInteract &owner) : interact(owner) {}
  virtual ~InteractFocus() = default;

  InteractFocus(const InteractFocus &)            = delete;
  InteractFocus &operator=(const InteractFocus &) = delete;

  virtual Kind kind() const = 0;

  virtual void release() = 0;
  virtual void escape() { release(); }

  // Whether any key at all lets it go (before the key does what it does).
  // Only a held vertex: it resolves on the next activity.
  virtual bool releasedByKeys() const { return false; }

  // Whether a press at `scenePos` is on its box -- the start of a drag.
  virtual bool hitsBox(const QPointF &scenePos) const = 0;

protected:
  // Removes and deletes a decoration, if there is one.
  void discard(QGraphicsItem *&item);

  SchViewInteract &interact;
};

class LabelFocus : public InteractFocus {
public:
  // Shown at once: the highlight box and the tether to its symbol.
  LabelFocus(SchViewInteract &owner, sch::render::SchItemText *label);

  Kind kind() const override { return Kind::Label; }
  void release() override { hideDecor(); }
  bool hitsBox(const QPointF &scenePos) const override;

  sch::render::SchItemText *text() const { return label; }

  // The box and tether follow the label (a drag, an anchor change).
  void updtDecor();

  // The editor replaces them while the label is edited; the label stays
  // the focus.
  void hideDecor();

  // The box drawn as a flash -- see SelFlashTarget.
  void setFlash(bool on);

protected:
  sch::render::SchItemText *label  = nullptr;
  QGraphicsItem            *box    = nullptr;
  QGraphicsItem            *tether = nullptr;
};

class PointFocus : public InteractFocus {
public:
  // A connection point -- not a pin, not a tap's -- within the pick
  // radius of `scenePos`, nearest first, with everything meeting there;
  // null if there is none. Shown at once (its box).
  static std::shared_ptr<PointFocus> pickAt(SchViewInteract &owner,
                                            const QPointF   &scenePos);

  explicit PointFocus(SchViewInteract &owner) : InteractFocus(owner) {}

  Kind kind() const override { return Kind::Point; }
  void release() override { discard(box); }
  bool hitsBox(const QPointF &scenePos) const override;

  // The drag: the point and its members to the snapped `scenePos`; then
  // committed as one undo step, or put back.
  void follow(const QPointF &scenePos, Qt::KeyboardModifiers mods);
  void finish();
  void cancel();

  // The descriptions of any net labels among the members come down for
  // the drag -- see SchItemNet::setDescHidden().
  void setDescHidden(bool hidden);

protected:
  // An element meeting at the point, and its pre-drag value -- captured
  // once, so each move recomputes from the originals rather than
  // accumulating.
  struct Member {
    sch::render::SchItemBase *item = nullptr;
    int   index = -1; // control-point index, or -1 for whole-item move
    Point origin;
  };

  Point          point;
  QList<Member>  members;
  QGraphicsItem *box = nullptr;
};

class VertexFocus : public InteractFocus {
public:
  // A provisional vertex in the wire or line under `scenePos`: the click
  // projected onto it, not snapped -- nothing has moved yet. Null if
  // there is no wire there, or the point is one of its ends. Shown at
  // once: the original hidden, two preview segments and the drag box.
  static std::shared_ptr<VertexFocus> insertAt(SchViewInteract &owner,
                                               const QPointF   &scenePos);

  explicit VertexFocus(SchViewInteract &owner) : InteractFocus(owner) {}

  Kind kind() const override { return Kind::Vertex; }
  void release() override;
  void escape() override { unwind(); }
  bool releasedByKeys() const override { return true; }
  bool hitsBox(const QPointF &scenePos) const override;

  // The drag: the vertex to the snapped `scenePos`.
  void follow(const QPointF &scenePos, Qt::KeyboardModifiers mods);

  // Puts the original wire back and drops the preview, touching neither
  // the model nor the undo stack.
  void unwind();

protected:
  // Replaces the original with the two halves for real, as one undo step,
  // and runs the connectivity passes.
  void commit();

  void show();
  void draw();
  void clearPreview();

  sch::render::SchItemBase *wire   = nullptr;
  bool                      isLine = false;
  Point                     endA;
  Point                     endB;
  Point                     pos;
  bool                      moved = false;
  QList<QGraphicsItem *>    preview; // two segments, then the drag box
};

class HandlesFocus : public InteractFocus {
public:
  // `fromSelection`: shown because `item` is the single selected element,
  // so they follow the selection; otherwise opened on it (a double-click,
  // a shape just drawn) and kept until something else takes the focus.
  HandlesFocus(SchViewInteract &owner, sch::render::SchItemBase *item,
               bool fromSelection);

  Kind kind() const override { return Kind::Handles; }
  void release() override;
  bool hitsBox(const QPointF &scenePos) const override {
    return handleAt(scenePos) >= 0;
  }

  // The handle at `scenePos`, or -1.
  int handleAt(const QPointF &scenePos) const;

  sch::render::SchItemBase *element() const { return item; }
  bool                      fromSelection() const { return fromSel; }

  // The handles put back on the element's current geometry -- an undo,
  // a turn or a canceled drag moves it without changing what is focused
  // -- and that geometry taken as the new starting point.
  void rebuild();

  // A box (a rect, a picture, or an ellipse) whose frame is upright:
  // Four handles, one on each corner (Robert, 2026-12-11), not two on the
  // corners the record stores.  Handles 0 and 1 are those two, 2 and 3
  // the other two:  (pt1.x, pt2.y) and (pt2.x, pt1.y).  A tilted box (an
  // odd rotation code) keeps its two.  A hierarchical block's box has
  // four as well, from BlockResizeGesture::handleCorners().
  static bool         isBox(const sch::render::SchItemBase *item);
  static QList<Point> boxCorners(const QList<Point> &stored);

  // The handle opposite `index` on a box:  0 and 1, 2 and 3.
  static int oppositeCorner(int index) { return index ^ 1; }

  // A box's two stored points with corner `index` moved to `p` and the
  // opposite corner left where it is.
  static QList<Point> storedAfterCorner(const QList<Point> &stored, int index,
                                        const Point &p);

  // For HandleGesture: how many, where each started, and moving one.
  int   count() const { return static_cast<int>(handles.size()); }
  Point origin(int index) const { return orig.value(index); }
  void  setOrigin(int index, const Point &p);
  void  moveHandle(int index, const Point &p);

  // The element's edit guide, if it has one (an arc's construction
  // lines), redrawn from its geometry.
  void refreshGuide();

protected:
  void clearGuide();

  sch::render::SchItemBase *item    = nullptr;
  bool                      fromSel = false;
  QList<SchEditHandle *>    handles;
  SchEditGuide             *guide = nullptr;

  // The control points when the handles were built, kept in step after
  // each committed drag: the Escape-mid-drag revert target, and the "old"
  // value for the EditControlPointCmd pushed on release.
  QList<Point> orig;
};

// One PART of a component, selected on its own rather than the whole
// component: an attribute (any component), a hierarchical block's pin --
// whose label always goes with it -- or a block pin's label alone.
struct SelPart {
  enum class Kind { Attr, Pin, PinLabel };

  Kind                      kind = Kind::Attr;
  sch::render::SchItemBase *item = nullptr; // the text, or the pin

  bool operator==(const SelPart &other) const {
    return kind == other.kind && item == other.item;
  }
};

// Parts of ONE component, selected together -- never with whole
// elements, never with another component's parts. Clicked (a pin, a pin
// label), added and removed with the selection modifiers, or caught by an
// enclosing band inside the component; dragged together (PartsGesture).
// Each has a highlight box; the Symbol Properties pane shows the
// component; Delete deletes the pins among them.
//
// A LONE attribute selected by a plain click is a LabelFocus instead, as
// before -- it keeps its tether and its click-again-to-edit.
class PartsFocus : public InteractFocus {
public:
  PartsFocus(SchViewInteract &owner, const QList<SelPart> &parts);

  Kind kind() const override { return Kind::Parts; }
  void release() override { clearDecor(); }

  // A press on a selected part -- a pin's label counts when its pin is
  // selected.
  bool hitsBox(const QPointF &scenePos) const override;

  // The component the parts belong to.
  QGraphicsItem *owner() const;

  const QList<SelPart> &parts() const { return selected; }

  // Selected -- a pin's label also when its pin is.
  bool contains(const SelPart &part) const;

  // Selecting a pin takes in its label; a label whose pin is selected is
  // already in, and cannot be taken out alone.
  void add(const SelPart &part);
  void remove(const SelPart &part);

  // Parts no longer in the scene (an undone Add Port) dropped.
  void prune();

  // The boxes to where the parts now are.
  void updtDecor();

  // The box of the part whose item is `item` drawn as a flash -- see
  // SelFlashTarget; null for none.
  void setFlash(const QGraphicsItem *item);

protected:
  void clearDecor();

  QList<SelPart>         selected;
  QList<QGraphicsItem *> boxes;
  const QGraphicsItem   *flashItem = nullptr;
};
