#include "InteractFocus.h"

#include <QGraphicsLineItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QLineF>
#include <QObject>
#include <QPen>
#include <QRectF>
#include <QTransform>
#include <QUndoCommand>
#include <QUndoStack>
#include <QtGlobal>

#include <cmath>

#include <RenderStyle.h>
#include <SchItemBase.h>
#include <SchItemComp.h>
#include <SchItemEllipse.h>
#include <SchItemLine.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchItemTap.h>
#include <SchItemText.h>
#include <SchItemWire.h>
#include <SchPointKey.h>
#include <SelHiLiteItem.h>

#include "AddRemElemsCmd.h"
#include "EditControlPointCmd.h"
#include "InputPrefs.h"
#include "InteractGesture.h"
#include "MoveItemsCmd.h"
#include "SchConnect.h"
#include "SchEditGuide.h"
#include "SchEditHandle.h"
#include "SchViewInteract.h"

using sch::render::RenderStyle;
using sch::render::SchItemBase;
using sch::render::SchItemComp;
using sch::render::SchItemLine;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemTap;
using sch::render::SchItemText;
using sch::render::SchItemWire;
using sch::render::SelHiLiteStyle;

namespace {

// A line reports no CONNECTION points -- it is not electrical -- so its
// control points stand in when the pick considers one.
QList<QPointF> lineScenePoints(const SchItemBase *item) {
  QList<QPointF> out;
  if (item == nullptr) return out;

  for (const Point &p : item->controlPoints())
    out.append(item->mapToScene(QPointF(p.x, p.y)));

  return out;
}

} // namespace

namespace {

// The pen of a selected part's box: the selection outline's, or its
// flash (SelHiLiteStyle).
QPen selBoxPen(bool flash) {
  QPen pen(flash ? SelHiLiteStyle::flashColor : SelHiLiteStyle::color);
  pen.setCosmetic(true);
  pen.setWidth(flash ? SelHiLiteStyle::flashWidth : SelHiLiteStyle::width);
  return pen;
}

} // namespace

void InteractFocus::discard(QGraphicsItem *&item) {
  if (item == nullptr) return;
  if (item->scene() != nullptr) item->scene()->removeItem(item);
  delete item;
  item = nullptr;
}

// ---------------------------------------------------------------------------
// LabelFocus
// ---------------------------------------------------------------------------

LabelFocus::LabelFocus(SchViewInteract &owner, SchItemText *text)
    : InteractFocus(owner), label(text) {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr || label == nullptr) return;

  // Its own highlight: attribute text is a CHILD item, so it is not
  // wrapped in SelHiLiteItem and cannot show the ordinary selection
  // outline. A box around its scene-space bounds says the same thing.
  QGraphicsRectItem *rect =
      new QGraphicsRectItem(label->mapRectToScene(label->elementRect()));
  rect->setPen(selBoxPen(false));
  rect->setBrush(Qt::NoBrush);
  rect->setZValue(SchItemBase::kZDecoration);
  scene->addItem(rect);
  box = rect;

  // Dashed tether from the label to the middle of its symbol, so a label
  // sitting well away from its body still reads as belonging to it --
  // and, while dragging, shows which symbol it is leaving.
  const Prefs       *prefs = interact.prefs;
  QGraphicsLineItem *line  = new QGraphicsLineItem();
  QPen               tetherPen((prefs != nullptr) ? prefs->tetherColor()
                                                  : Prefs::kDefaultTetherColor);
  tetherPen.setCosmetic(true);
  tetherPen.setStyle(Qt::DashLine);
  line->setPen(tetherPen);
  line->setZValue(SchItemBase::kZDecoration);
  scene->addItem(line);
  tether = line;

  updtDecor();
}

bool LabelFocus::hitsBox(const QPointF &scenePos) const {
  return label != nullptr && interact.attrTextAt(scenePos) == label;
}

void LabelFocus::updtDecor() {
  if (label == nullptr) return;

  const QRectF shown = label->mapRectToScene(label->elementRect());

  if (box != nullptr) static_cast<QGraphicsRectItem *>(box)->setRect(shown);

  if (tether == nullptr) return;

  QGraphicsItem *parent = label->parentItem();
  if (parent == nullptr) return;

  // Center of the SYMBOL BODY, which excludes its labels -- tethering to
  // a center that moved with the label would be circular.
  const SchItemBase *comp = dynamic_cast<const SchItemBase *>(parent);
  const QRectF       body = (comp != nullptr)
                                ? parent->mapRectToScene(comp->elementRect())
                                : parent->mapRectToScene(parent->boundingRect());

  // From the symbol's center to the label's live ANCHOR POINT, not to the
  // middle of the text. The anchor is what the label's position actually
  // is, so the tether points at the thing being moved -- and it shifts to
  // a different corner of the text once the anchor is changed in the
  // editor.
  const Point   at          = label->getPosition();
  const QPointF anchorScene = label->mapToScene(QPointF(at.x, at.y));

  static_cast<QGraphicsLineItem *>(tether)->setLine(
      QLineF(anchorScene, body.center()));
}

void LabelFocus::hideDecor() {
  discard(tether);
  discard(box);
}

void LabelFocus::setFlash(bool on) {
  if (box != nullptr)
    static_cast<QGraphicsRectItem *>(box)->setPen(selBoxPen(on));
}

// ---------------------------------------------------------------------------
// PartsFocus
// ---------------------------------------------------------------------------

namespace {
// What a selected part's box goes around: a pin's marker and label, a
// pin label alone, an attribute's text.
QRectF partShown(const SelPart &part) {
  if (part.item == nullptr) return {};

  const SchItemPin *pin = dynamic_cast<const SchItemPin *>(part.item);
  if (pin == nullptr)
    return part.item->mapRectToScene(part.item->elementRect());

  if (part.kind == SelPart::Kind::PinLabel)
    return pin->mapRectToScene(pin->labelRect());

  QRectF local = pin->bodyRect();
  if (!pin->labelRect().isNull()) local = local.united(pin->labelRect());
  return pin->mapRectToScene(local);
}
} // namespace

namespace {
// A part's tether, in scene coordinates: from the label's ANCHOR -- its
// position, not the middle of the text -- to its pin's point, or to the
// center of its symbol's body. False when there is nothing to draw: a
// label sitting on its own pin.
bool tetherOf(const SelPart &part, QPointF &from, QPointF &to) {
  if (part.item == nullptr) return false;

  if (const SchItemPin *pin = dynamic_cast<const SchItemPin *>(part.item)) {
    const Point at     = pin->getPosition();
    const Point offset = pin->labelOffset();
    if ((offset.x == 0 && offset.y == 0) || pin->labelRect().isNull())
      return false;

    from = pin->mapToScene(QPointF(at.x + offset.x, at.y + offset.y));
    to   = pin->mapToScene(QPointF(at.x, at.y));
    return true;
  }

  const QGraphicsItem *parent = part.item->parentItem();
  const SchItemBase   *comp   = dynamic_cast<const SchItemBase *>(parent);
  if (comp == nullptr) return false;

  const Point at = part.item->getPosition();
  from           = part.item->mapToScene(QPointF(at.x, at.y));
  to             = parent->mapRectToScene(comp->elementRect()).center();
  return true;
}
} // namespace

PartsFocus::PartsFocus(SchViewInteract &owner, const QList<SelPart> &parts)
    : InteractFocus(owner) {
  for (const SelPart &part : parts) add(part);
}

bool PartsFocus::hitsBox(const QPointF &scenePos) const {
  SelPart part;
  return interact.partAt(scenePos, part) && contains(part);
}

QGraphicsItem *PartsFocus::owner() const {
  if (selected.isEmpty() || selected.first().item == nullptr) return nullptr;
  return selected.first().item->parentItem();
}

bool PartsFocus::contains(const SelPart &part) const {
  if (selected.contains(part)) return true;

  // A label rides with its selected pin.
  if (part.kind != SelPart::Kind::PinLabel) return false;
  return selected.contains(SelPart{SelPart::Kind::Pin, part.item});
}

void PartsFocus::add(const SelPart &part) {
  if (part.item == nullptr || contains(part)) return;

  // The pin takes its label in: drop the label on its own.
  if (part.kind == SelPart::Kind::Pin)
    selected.removeAll(SelPart{SelPart::Kind::PinLabel, part.item});

  selected.append(part);
  updtDecor();
}

void PartsFocus::remove(const SelPart &part) {
  if (selected.removeAll(part) > 0) updtDecor();
}

void PartsFocus::prune() {
  // Gone from the document (an undone Add Port), or no longer drawn: a
  // pin given a net inside the symbol (internal), text hidden -- a box
  // around nothing would select something the user cannot see.
  const qsizetype before = selected.size();
  selected.removeIf([](const SelPart &part) {
    if (part.item == nullptr || part.item->scene() == nullptr) return true;

    if (const SchItemPin *pin = dynamic_cast<const SchItemPin *>(part.item))
      return pin->isInternal();
    if (const SchItemText *text = dynamic_cast<const SchItemText *>(part.item))
      return !text->isDisplayed();
    return false;
  });
  if (selected.size() != before) updtDecor();
}

void PartsFocus::setFlash(const QGraphicsItem *item) {
  if (item == flashItem) return;
  flashItem = item;
  updtDecor();
}

void PartsFocus::clearDecor() {
  for (QGraphicsItem *&box : boxes) discard(box);
  boxes.clear();
}

void PartsFocus::updtDecor() {
  clearDecor();

  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr) return;

  // Parts are CHILD items, with no selection outline of their own -- the
  // same highlight an active attribute label gets.
  for (const SelPart &part : selected) {
    QGraphicsRectItem *rect = new QGraphicsRectItem(partShown(part));
    rect->setPen(selBoxPen(part.item != nullptr && part.item == flashItem));
    rect->setBrush(Qt::NoBrush);
    rect->setZValue(SchItemBase::kZDecoration);
    scene->addItem(rect);
    boxes.append(rect);

    // The dashed TETHER, as the active attribute label has: from the
    // label's anchor to what it belongs to -- a pin label to its pin's
    // point, an attribute to the middle of its symbol's body. So a label
    // dragged away from its pin still reads as that pin's.
    QPointF from;
    QPointF to;
    if (!tetherOf(part, from, to)) continue;

    const Prefs       *prefs = interact.prefs;
    QGraphicsLineItem *line  = new QGraphicsLineItem(QLineF(from, to));
    QPen               tetherPen((prefs != nullptr) ? prefs->tetherColor()
                                                    : Prefs::kDefaultTetherColor);
    tetherPen.setCosmetic(true);
    tetherPen.setStyle(Qt::DashLine);
    line->setPen(tetherPen);
    line->setZValue(SchItemBase::kZDecoration);
    scene->addItem(line);
    boxes.append(line);
  }
}

// ---------------------------------------------------------------------------
// PointFocus
// ---------------------------------------------------------------------------

std::shared_ptr<PointFocus> PointFocus::pickAt(SchViewInteract &owner,
                                               const QPointF   &scenePos) {
  QGraphicsScene *scene = owner.view->scene();
  if (scene == nullptr) return nullptr;

  const double radius = owner.pickRadiusScene();
  const double radSq  = radius * radius;

  // Nearest connection point within the radius wins, so two endpoints
  // close together stay distinguishable by clicking nearer to one.
  bool   found  = false;
  double bestSq = radSq;
  Point  best;

  for (QGraphicsItem *item : scene->items()) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem == nullptr) continue;

    // Electrical elements, plus LINES -- a line is not electrical, but two
    // lines meeting at a point are joined exactly as two wires are, and
    // dragging that corner should move both.
    const bool isLine = (dynamic_cast<const SchItemLine *>(item) != nullptr) &&
                        (item->parentItem() == nullptr);
    if (!schItem->isElectrical() && !isLine) continue;

    // A pin is a connection point but cannot be dragged, so picking one
    // would offer a handle that does nothing.
    if (dynamic_cast<const SchItemPin *>(item) != nullptr) continue;

    // Nor a TAP: its shape is fixed, so it moves whole, never by an end.
    if (dynamic_cast<const SchItemTap *>(item) != nullptr) continue;

    for (const QPointF &p :
         (isLine ? lineScenePoints(schItem) : SchConnect::scenePoints(item))) {
      const double dx  = p.x() - scenePos.x();
      const double dy  = p.y() - scenePos.y();
      const double dSq = dx * dx + dy * dy;
      if (dSq > bestSq) continue;

      bestSq = dSq;
      best   = Point(static_cast<int>(std::lround(p.x())),
                     static_cast<int>(std::lround(p.y())));
      found  = true;
    }
  }

  if (!found) return nullptr;

  std::shared_ptr<PointFocus> picked = std::make_shared<PointFocus>(owner);

  // Everything that meets at that coordinate travels together.
  const sch::core::PointKey key = sch::core::keyFor(QPointF(best.x, best.y));

  for (QGraphicsItem *item : scene->items()) {
    SchItemBase *schItem = dynamic_cast<SchItemBase *>(item);
    if (schItem == nullptr) continue;

    const bool isLine = (dynamic_cast<SchItemLine *>(item) != nullptr) &&
                        (item->parentItem() == nullptr);
    if (!schItem->isElectrical() && !isLine) continue;

    if (dynamic_cast<SchItemPin *>(item) != nullptr) continue; // stays put
    if (dynamic_cast<SchItemTap *>(item) != nullptr) continue; // moves whole

    // A COMPONENT is never a member either.
    //
    // It reports its pins' coordinates as its own connection points, so
    // dragging a wire endpoint that sits on a pin collected the whole
    // symbol -- with index -1, meaning "move the element" -- and moveTo()
    // then relocated the component so its ANCHOR landed under the cursor.
    // That reads as the wire endpoint jumping to the middle of the
    // symbol, when in fact the symbol jumped to the endpoint.
    //
    // A component cannot have one connection point moved on its own: its
    // pins are fixed in its symbol. Dragging an endpoint off a pin is a
    // deliberate disconnect, exactly as for the pin itself.
    if (dynamic_cast<SchItemComp *>(item) != nullptr) continue;

    const QList<QPointF> pts =
        isLine ? lineScenePoints(schItem) : SchConnect::scenePoints(item);
    const QList<Point> ctrl = schItem->controlPoints();

    for (int i = 0; i < pts.size(); ++i) {
      if (!(sch::core::keyFor(pts[i]) == key)) continue;

      Member member;
      member.item = schItem;

      if (i < ctrl.size()) {
        // A wire: move just this endpoint.
        member.index  = i;
        member.origin = ctrl[i];
      } else {
        // A net label or junction: the whole element is the point.
        member.index  = -1;
        member.origin = schItem->getPosition();
      }

      picked->members.append(member);
    }
  }

  if (picked->members.isEmpty()) return nullptr;

  picked->point = best;

  SchEditHandle *handle = new SchEditHandle();
  handle->setPos(best.x, best.y);
  scene->addItem(handle);
  picked->box = handle;

  return picked;
}

bool PointFocus::hitsBox(const QPointF &scenePos) const {
  QGraphicsScene *scene = interact.view->scene();
  return box != nullptr && scene != nullptr &&
         scene->itemAt(scenePos, interact.view->transform()) == box;
}

void PointFocus::setDescHidden(bool hidden) {
  // Every net in the PICKED set -- the drag moves a connection point and
  // everything meeting it, which is how a net label usually gets dragged:
  // its anchor shares a point with the wire ends.
  for (const Member &member : members)
    if (SchItemNet *net = dynamic_cast<SchItemNet *>(member.item))
      net->setDescHidden(hidden);
}

void PointFocus::follow(const QPointF &scenePos, Qt::KeyboardModifiers mods) {
  // Snapped as a POSITION: a coordinate is being chosen, and landing on
  // the electrical grid is what lets it connect to whatever is there.
  //
  // Which grid depends on WHAT IS BEING MOVED. A point made only of line
  // endpoints is annotation and takes the graphics grid, the same one the
  // line tool places on -- restricting it to 100 made lines editable only
  // at a coarser resolution than they could be drawn. Anything electrical
  // in the set forces the electrical grid, because that is what lets it
  // connect.
  bool anyElectrical = false;
  for (const Member &member : members)
    if (member.item != nullptr && member.item->isElectrical())
      anyElectrical = true;

  const Point at = anyElectrical ? interact.snapWirePoint(scenePos)
                                 : interact.snapGraphicPoint(scenePos, mods);

  for (const Member &member : members)
    if (member.index >= 0) member.item->setControlPoint(member.index, at);
    else member.item->moveTo(at);

  point = at;
  if (box != nullptr) box->setPos(at.x, at.y);
}

void PointFocus::finish() {
  QUndoStack *undoStack = interact.undoStack;
  if (undoStack == nullptr) return;

  // Nothing to record if it did not actually move -- and the point stays
  // picked.
  bool anyMoved = false;
  for (const Member &member : members) {
    const Point now = (member.index >= 0)
                          ? member.item->controlPoints().value(member.index)
                          : member.item->getPosition();
    if (now.x != member.origin.x || now.y != member.origin.y) anyMoved = true;
  }

  if (!anyMoved) return;

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Move Connection"));

  for (const Member &member : members) {
    if (member.index >= 0) {
      new EditControlPointCmd(member.item, member.index, member.origin, point,
                              gesture);
    } else {
      new MoveItemsCmd({member.item},
                       {QPointF(member.origin.x, member.origin.y)},
                       {QPointF(point.x, point.y)}, gesture);
    }
  }

  // The point may have landed on another wire, completed a collinear run,
  // or changed what a net attaches to. The picked members are what moved
  // -- a label whose anchor shares the point comes through here, and only
  // it is re-anchored.
  QList<QGraphicsItem *> touched;
  for (const Member &member : members) touched.append(member.item);

  SchConnect::normalizeConnectivity(interact.view->scene(),
                                    interact.treeRootNode(), gesture, touched);

  undoStack->push(gesture);

  // The elements that met here may have been split or merged, so the
  // captured members no longer describe the scene.
  interact.clearPickedPoint();
}

void PointFocus::cancel() {
  for (const Member &member : members)
    if (member.index >= 0)
      member.item->setControlPoint(member.index, member.origin);
    else member.item->moveTo(member.origin);

  interact.clearPickedPoint();
}

// ---------------------------------------------------------------------------
// VertexFocus
// ---------------------------------------------------------------------------

std::shared_ptr<VertexFocus> VertexFocus::insertAt(SchViewInteract &owner,
                                                   const QPointF   &scenePos) {
  QGraphicsScene *scene = owner.view->scene();
  if (scene == nullptr) return nullptr;

  // The wire under the cursor. Its stroked shape() gives the click
  // tolerance, so this is the same hit the user sees. A LINE qualifies
  // too: it is a two-point segment like a wire, and splitting one is the
  // same gesture -- only what gets built on commit differs.
  SchItemBase *found  = nullptr;
  bool         isLine = false;

  for (QGraphicsItem *item :
       scene->items(scenePos, Qt::IntersectsItemShape, Qt::DescendingOrder,
                    owner.view->transform())) {
    if (item->parentItem() != nullptr) continue; // symbol geometry

    if (SchItemWire *w = dynamic_cast<SchItemWire *>(item)) {
      found = w;
      break;
    }

    if (SchItemLine *l = dynamic_cast<SchItemLine *>(item)) {
      found  = l;
      isLine = true;
      break;
    }
  }

  if (found == nullptr) return nullptr;

  const QList<Point> ends = found->controlPoints();
  if (ends.size() < 2) return nullptr;

  // The vertex starts ON THE WIRE, at the click point projected onto it,
  // and is NOT snapped to the grid.
  //
  // Nothing has moved yet: the gesture is provisional until the box is
  // dragged, so putting the vertex on a grid point here would bend the
  // wire before the user asked for anything. Grid snapping applies to the
  // drag, where a position is actually being chosen.
  const QPointF a(ends[0].x, ends[0].y);
  const QPointF b(ends[1].x, ends[1].y);
  const QPointF ab = b - a;

  const double lenSq = ab.x() * ab.x() + ab.y() * ab.y();
  if (lenSq <= 0.0) return nullptr;

  double t =
      ((scenePos.x() - a.x()) * ab.x() + (scenePos.y() - a.y()) * ab.y()) /
      lenSq;
  t = qBound(0.0, t, 1.0);

  const QPointF on = a + ab * t;
  const Point   at(static_cast<int>(std::lround(on.x())),
                   static_cast<int>(std::lround(on.y())));

  // A vertex at either end is just the end -- nothing to insert.
  if ((at.x == ends[0].x && at.y == ends[0].y) ||
      (at.x == ends[1].x && at.y == ends[1].y))
    return nullptr;

  std::shared_ptr<VertexFocus> held = std::make_shared<VertexFocus>(owner);
  held->wire                        = found;
  held->isLine                      = isLine;
  held->endA                        = ends[0];
  held->endB                        = ends[1];
  held->pos                         = at;
  held->show();
  return held;
}

void VertexFocus::show() {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr || wire == nullptr) return;

  // Scene-only: the original is hidden and two preview lines stand in for
  // it. The document tree keeps the single wire until (and unless) this
  // commits.
  wire->setVisible(false);

  for (int i = 0; i < 2; ++i) {
    QGraphicsLineItem *seg = new QGraphicsLineItem();
    QPen               pen(RenderStyle::current().wire);
    pen.setCosmetic(true);
    seg->setPen(pen);
    // Where the wire or line it stands in for draws.
    seg->setZValue(wire->zValue());
    scene->addItem(seg);
    preview.append(seg);
  }

  // The drag box, which is the whole point of the held state.
  SchEditHandle *handle = new SchEditHandle();
  scene->addItem(handle);
  preview.append(handle);

  draw();
}

void VertexFocus::follow(const QPointF &scenePos, Qt::KeyboardModifiers mods) {
  if (wire == nullptr) return;

  // Snapped as a POSITION rather than a delta: a point is being chosen,
  // not existing geometry translated, and landing on the grid is what
  // lets it coincide with a pin or a net anchor. Always the 100-unit grid
  // for a wire; Shift's fine grid applies only to a line.
  //
  // A vertex inserted into a LINE is annotation and uses the graphics
  // grid, matching how the line was drawn.
  pos = isLine ? interact.snapGraphicPoint(scenePos, mods)
               : interact.snapWirePoint(scenePos);

  moved = true;
  draw();
}

void VertexFocus::draw() {
  if (preview.size() < 3) return;

  if (QGraphicsLineItem *a = dynamic_cast<QGraphicsLineItem *>(preview[0]))
    a->setLine(endA.x, endA.y, pos.x, pos.y);
  if (QGraphicsLineItem *b = dynamic_cast<QGraphicsLineItem *>(preview[1]))
    b->setLine(pos.x, pos.y, endB.x, endB.y);

  preview[2]->setPos(pos.x, pos.y);
}

bool VertexFocus::hitsBox(const QPointF &scenePos) const {
  QGraphicsScene *scene = interact.view->scene();
  if (wire == nullptr || preview.size() < 3 || scene == nullptr) return false;

  // Hit-tested through the scene so the box's ItemIgnoresTransformations
  // sizing is honored -- its clickable area is device pixels, and only
  // the view transform resolves that to scene coordinates.
  return scene->itemAt(scenePos, interact.view->transform()) == preview[2];
}

void VertexFocus::release() {
  if (wire == nullptr) return;

  // Never dragged means nothing changed -- checked explicitly rather than
  // inferred from collinearity. The starting vertex is the click
  // projected onto the wire and ROUNDED to integer coordinates, so on a
  // diagonal it can miss the exact line by a fraction; a collinearity
  // test would then read that rounding as a real edit and commit a vertex
  // the user never moved.
  if (!moved) {
    unwind();
    return;
  }

  // Dragged back onto the line: still nothing changed.
  const qint64 cross = static_cast<qint64>(pos.x - endA.x) * (endB.y - endA.y) -
                       static_cast<qint64>(pos.y - endA.y) * (endB.x - endA.x);

  // Landing on either end would leave a zero-length segment, which is not
  // a wire at all -- treated as "nothing changed" too.
  const bool degenerate = (pos.x == endA.x && pos.y == endA.y) ||
                          (pos.x == endB.x && pos.y == endB.y);

  if (cross == 0 || degenerate) unwind();
  else commit();
}

void VertexFocus::unwind() {
  if (wire == nullptr) return;

  clearPreview();
  wire->setVisible(true);
  wire = nullptr;
}

void VertexFocus::commit() {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;
  if (wire == nullptr || scene == nullptr || undoStack == nullptr) {
    unwind();
    return;
  }

  SchItemBase *original = wire;
  const Point  a = endA, b = endB, at = pos;

  clearPreview();
  original->setVisible(true);
  wire = nullptr;

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Insert Vertex"));

  // Scene FIRST, then the commands. The connectivity passes read the
  // scene, so the halves have to be really there before they run --
  // building the commands first and letting them apply at push time
  // leaves the passes looking at the original, unsplit wire.
  // AddRemElemsCmd tolerates this and still owns the tree half.
  QList<QGraphicsItem *> segs;

  if (isLine) {
    const SchItemLine *src = dynamic_cast<const SchItemLine *>(original);
    segs.append(SchConnect::makeLineLike(src, a, at));
    segs.append(SchConnect::makeLineLike(src, at, b));
  } else {
    const SchItemWire *src = dynamic_cast<const SchItemWire *>(original);
    segs.append(SchConnect::makeWireLike(src, a, at));
    segs.append(SchConnect::makeWireLike(src, at, b));
  }

  for (QGraphicsItem *seg : segs) scene->addItem(seg);
  scene->removeItem(original);

  new AddRemElemsCmd(scene, segs, AddRemElemsCmd::Mode::Add,
                     interact.treeRootNode(), gesture);
  new AddRemElemsCmd(scene, {original}, AddRemElemsCmd::Mode::Remove, nullptr,
                     gesture);

  // A wire's new corner may have landed on another wire or a net anchor.
  // A line connects to nothing, so it needs only the collinear collapse --
  // which is also what rejoins it if the vertex went straight back onto
  // the line.
  if (isLine)
    SchConnect::normalizeAnnotations(scene, interact.treeRootNode(), gesture);
  else
    SchConnect::normalizeConnectivity(scene, interact.treeRootNode(), gesture);

  undoStack->push(gesture);
}

void VertexFocus::clearPreview() {
  for (QGraphicsItem *item : preview) {
    if (item->scene() != nullptr) item->scene()->removeItem(item);
    delete item;
  }
  preview.clear();
}

// ---------------------------------------------------------------------------
// HandlesFocus
// ---------------------------------------------------------------------------

HandlesFocus::HandlesFocus(SchViewInteract &owner, SchItemBase *element,
                           bool fromSelection)
    : InteractFocus(owner), item(element), fromSel(fromSelection) {
  rebuild();
}

bool HandlesFocus::isBox(const SchItemBase *item) {
  if (dynamic_cast<const sch::render::SchItemRect *>(item) == nullptr &&
      dynamic_cast<const sch::render::SchItemEllipse *>(item) == nullptr)
    return false;
  if (item->orientCode() % 2 != 0) return false;
  if (BlockResizeGesture::blockOfBox(item) != nullptr) return false;
  return item->controlPoints().size() == 2;
}

QList<Point> HandlesFocus::boxCorners(const QList<Point> &stored) {
  if (stored.size() < 2) return stored;
  const Point p1 = stored.at(0);
  const Point p2 = stored.at(1);
  return {p1, p2, Point(p1.x, p2.y), Point(p2.x, p1.y)};
}

QList<Point> HandlesFocus::storedAfterCorner(const QList<Point> &stored,
                                             int index, const Point &p) {
  if (stored.size() < 2) return stored;
  Point p1 = stored.at(0);
  Point p2 = stored.at(1);

  // Each corner is made of one stored point's x and one's y; those two
  // follow the pointer.  The opposite corner is made of the other two.
  switch (index) {
  case 0:
    p1 = p;
    break;
  case 1:
    p2 = p;
    break;
  case 2:
    p1.x = p.x;
    p2.y = p.y;
    break;
  case 3:
    p2.x = p.x;
    p1.y = p.y;
    break;
  default:
    break;
  }
  return {p1, p2};
}

void HandlesFocus::release() {
  for (SchEditHandle *handle : handles) delete handle;
  handles.clear();
  clearGuide();
  orig.clear();
}

void HandlesFocus::rebuild() {
  for (SchEditHandle *handle : handles) delete handle;
  handles.clear();

  QGraphicsScene *scene = interact.view->scene();
  if (item == nullptr || scene == nullptr) {
    clearGuide();
    return;
  }

  // Control points are in the element's own coordinates: the scene's for
  // a top-level element, its component's for one inside a component (a
  // hierarchical block's box).
  //
  // A hierarchical block's BOX: its on-screen top-left and bottom-right
  // corners, not the two the record stores -- BlockResizeGesture drags
  // them.
  orig = item->controlPoints();
  if (BlockResizeGesture::blockOfBox(item) != nullptr)
    orig = BlockResizeGesture::handleCorners(item, interact.view);
  else if (isBox(item)) orig = boxCorners(orig);
  for (const Point &p : orig) {
    SchEditHandle *handle = new SchEditHandle();
    handle->setPos(item->mapToScene(QPointF(p.x, p.y)));
    scene->addItem(handle);
    handles.append(handle);
  }

  refreshGuide();
}

int HandlesFocus::handleAt(const QPointF &scenePos) const {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr) return -1;

  SchEditHandle *handle = dynamic_cast<SchEditHandle *>(
      scene->itemAt(scenePos, interact.view->transform()));
  return (handle != nullptr) ? static_cast<int>(handles.indexOf(handle)) : -1;
}

void HandlesFocus::setOrigin(int index, const Point &p) {
  if (index >= 0 && index < orig.size()) orig[index] = p;
}

void HandlesFocus::moveHandle(int index, const Point &p) {
  if (index >= 0 && index < handles.size())
    handles[index]->setPos(item->mapToScene(QPointF(p.x, p.y)));
}

void HandlesFocus::clearGuide() {
  delete guide;
  guide = nullptr;
}

void HandlesFocus::refreshGuide() {
  QGraphicsScene *scene = interact.view->scene();
  if (item == nullptr || scene == nullptr) {
    clearGuide();
    return;
  }

  const SchItemBase::EditGuide shape = item->editGuide();

  // Most elements have no guide; drop any left over from one that did.
  if (shape.dashed.isEmpty() && shape.dots.isEmpty()) {
    clearGuide();
    return;
  }

  if (guide == nullptr) {
    guide = new SchEditGuide();
    scene->addItem(guide);
  }

  // The element hands over ITEM coordinates; the guide lives in the
  // scene, so it is mapped across here rather than asking every element
  // to know where it sits.
  QList<QPointF> dots;
  for (const QPointF &p : shape.dots) dots.append(item->mapToScene(p));

  guide->setGuide(item->mapToScene(shape.dashed), dots);
}
