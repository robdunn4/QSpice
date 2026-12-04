#include "InteractTools.h"

#include <QCursor>
#include <QGraphicsLineItem>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QPen>
#include <QUndoCommand>
#include <QUndoStack>
#include <QtGlobal>

#include <cmath>

#include <ItemArc3P.h>
#include <ItemArc4P.h>
#include <ItemCoil.h>
#include <ItemEllipse.h>
#include <ItemLine.h>
#include <ItemRect.h>
#include <ItemTap.h>
#include <ItemText.h>
#include <ItemTriangle.h>
#include <ItemZigzag.h>
#include <RenderStyle.h>
#include <SchAlign.h>
#include <SchItemArc3P.h>
#include <SchItemArc4P.h>
#include <SchItemBase.h>
#include <SchItemCoil.h>
#include <SchItemEllipse.h>
#include <SchItemLine.h>
#include <SchItemRect.h>
#include <SchItemTap.h>
#include <SchItemText.h>
#include <SchItemTriangle.h>
#include <SchItemWire.h>
#include <SchItemZigzag.h>
#include <SchPointKey.h>
#include <SelHiLiteItem.h>

#include "AddRemElemsCmd.h"
#include "InteractController.h"
#include "SchConnect.h"
#include "SchEditHandle.h"

using sch::render::RenderStyle;
using sch::render::SchItemArc3P;
using sch::render::SchItemArc4P;
using sch::render::SchItemBase;
using sch::render::SchItemCoil;
using sch::render::SchItemEllipse;
using sch::render::SchItemLine;
using sch::render::SchItemRect;
using sch::render::SchItemTap;
using sch::render::SchItemText;
using sch::render::SchItemTriangle;
using sch::render::SchItemWire;
using sch::render::SchItemZigzag;
using sch::render::SelHiLiteItem;

namespace {

// Creates a new element AND its document-tree node, together.
//
// A scene item without a node is drawn but never saved: AddRemElemsCmd
// attaches `node()` to the tree and silently skips an element that has
// none. Every shape tool, and the text drop, used to build items with
// `new SelHiLiteItem<...>(rec)` and nothing else -- so boxes, ellipses,
// arcs, triangles, coils, zigzags, directives and comments all rendered
// normally and then vanished on save. Creating both in one call is what
// stops them being separated again.
template <typename SchT, typename RecPtr> SchT *newElement(const RecPtr &rec) {
  SchT *item = new SelHiLiteItem<SchT>(rec);
  item->setNode(TreeNode::make(rec));
  return item;
}

// ArgColor modes, as documented in SchColorDecode.h.
constexpr int kColorTypeDefault = 0x01000000; // the element type's default
constexpr int kColorSolidFill   = 0x04000000; // CADsolidAnnotation

// Removes and deletes a scene item, if there is one.
void discardItem(QGraphicsView *view, QGraphicsItem *&item) {
  if (item == nullptr) return;
  if (view->scene() != nullptr) view->scene()->removeItem(item);
  delete item;
  item = nullptr;
}

void discardItems(QGraphicsView *view, QList<QGraphicsItem *> &items) {
  for (QGraphicsItem *item : items) {
    if (view->scene() != nullptr) view->scene()->removeItem(item);
    delete item;
  }
  items.clear();
}

// A ray just CLOCKWISE of `from` about `center`, far enough out that
// rounding to integer coordinates cannot put it back on the same ray.
//
// An arc from a ray to itself draws nothing -- measured -- so "show the
// whole ellipse" has to be spelled as "start here, end a hair before
// here", which the arc then draws almost all the way round.
Point rayJustClockwise(const Point &center, const Point &from) {
  // 20000 x 0.001 rad puts the end ray 20 units off the start ray --
  // invisible as a gap, but well clear of integer rounding.
  constexpr double kReach = 20000.0;
  constexpr double kNudge = 0.001;

  double dx = from.x - center.x;
  double dy = from.y - center.y;

  const double len = std::hypot(dx, dy);
  if (len < 1e-9) {
    dx = 1.0;
    dy = 0.0;
  } else {
    dx /= len;
    dy /= len;
  }

  const double c = std::cos(-kNudge);
  const double s = std::sin(-kNudge);

  return Point(
      center.x + static_cast<int>(std::lround((dx * c - dy * s) * kReach)),
      center.y + static_cast<int>(std::lround((dx * s + dy * c) * kReach)));
}

} // namespace

// ---------------------------------------------------------------------------
// ToolActivity
// ---------------------------------------------------------------------------

std::shared_ptr<ToolActivity> ToolActivity::make(SchViewInteract &owner,
                                                 SchTool          tool) {
  switch (tool) {
  case SchTool::Wire:
  case SchTool::Line:
    return std::make_shared<WireToolActivity>(owner, tool);

  case SchTool::Box:
  case SchTool::Ellipse:
  case SchTool::Coil:
  case SchTool::Zigzag:
  case SchTool::Arc3P:
  case SchTool::Arc4P:
  case SchTool::Triangle:
    return std::make_shared<ShapeToolActivity>(owner, tool);

  case SchTool::BusTap:
    return std::make_shared<TapToolActivity>(owner, tool);

  case SchTool::Text:
  case SchTool::Comment:
    return std::make_shared<TextDropActivity>(owner, tool);

  case SchTool::None:
    break;
  }

  return nullptr;
}

void ToolActivity::enter() {
  interact.view->viewport()->setCursor(SchViewInteract::cursorFor(tool));
}

void ToolActivity::end() {
  abandon();
  interact.view->viewport()->unsetCursor();
}

void ToolActivity::stop() {
  if (interact.controller != nullptr) interact.controller->stop();
}

bool ToolActivity::backspace() {
  stop();
  return true;
}

bool ToolActivity::escape() {
  stop();
  return true;
}

void ToolActivity::finish() {
  interact.view->viewport()->unsetCursor();
  if (interact.controller != nullptr) interact.controller->finished(this);
}

bool ToolActivity::mousePress(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton) {
    click(interact.view->mapToScene(event->pos()), event->modifiers());
    return true;
  }

  if (event->button() == Qt::RightButton) {
    stop();
    return true;
  }

  return false;
}

bool ToolActivity::mouseMove(QMouseEvent *event) {
  // Modifiers come from the EVENT, so Shift taking effect needs no key
  // handler and no state of its own: press or release it and the next
  // movement snaps on the other grid.
  return track(interact.view->mapToScene(event->pos()), event->modifiers());
}

bool ToolActivity::mouseRelease(QMouseEvent *event) {
  // The press was the tool's click; its release means nothing more.
  return event->button() == Qt::LeftButton;
}

bool ToolActivity::mouseDoubleClick(QMouseEvent *event) {
  // The second click of a quick pair is the tool's like any other: Qt
  // sends it as a double-click INSTEAD of a press.
  return mousePress(event);
}

bool ToolActivity::keyPress(QKeyEvent *event) {
  if (event->key() == Qt::Key_Escape) return escape();

  // Backspace steps back one click; with nothing left to step back
  // through, it means Escape.
  if (event->key() == Qt::Key_Backspace) return backspace();

  // A built-in symbol hotkey -- only with no modifier: Ctrl+R is rotate,
  // not a resistor. It starts a placement, which disarms the tool.
  if (event->modifiers() == Qt::NoModifier && !event->text().isEmpty()) {
    const QChar key = event->text().at(0).toUpper();
    if (key.isLetter() && interact.beginBuiltInInsert(key)) return true;
  }

  return false;
}

void ToolActivity::restoreCursor() {
  interact.view->viewport()->setCursor(SchViewInteract::cursorFor(tool));
}

// ---------------------------------------------------------------------------
// WireToolActivity
// ---------------------------------------------------------------------------

Point WireToolActivity::constrainEnd(const Point   &start,
                                     const QPointF &scenePos) const {
  const double dx = scenePos.x() - start.x;
  const double dy = scenePos.y() - start.y;
  const double ax = std::fabs(dx);
  const double ay = std::fabs(dy);

  // The eight directions split the circle into 45-degree sectors, so the
  // boundaries sit 22.5 degrees either side of each axis. tan(22.5) is
  // sqrt(2) - 1.
  constexpr double kTan22_5 = 0.41421356237309503;

  const Point free = interact.snapWirePoint(scenePos);

  // Horizontal or vertical: the free coordinate snaps as usual, the
  // other is pinned to the start.
  if (ay <= kTan22_5 * ax) return Point(free.x, start.y);
  if (ax <= kTan22_5 * ay) return Point(start.x, free.y);

  // Diagonal: whole 100-unit steps along BOTH axes at once, which is
  // what keeps a 45-degree end on the electrical grid. The step count is
  // the cursor's distance along the diagonal, (|dx| + |dy|) / 2, rounded
  // -- projecting rather than taking either axis alone, so the end tracks
  // the cursor symmetrically whichever side of the diagonal it is on.
  const int grid  = sch::core::kElectricalGrid;
  const int steps = static_cast<int>(std::lround((ax + ay) / 2.0 / grid));
  const int sx    = (dx < 0.0) ? -1 : 1;
  const int sy    = (dy < 0.0) ? -1 : 1;

  return Point(start.x + sx * steps * grid, start.y + sy * steps * grid);
}

Point WireToolActivity::toolPoint(const QPointF        &scenePos,
                                  Qt::KeyboardModifiers mods) const {
  // A LINE is not electrical, so it snaps on the graphics grid, where
  // Shift means the 10-unit grid.
  if (tool == SchTool::Line) return interact.snapGraphicPoint(scenePos, mods);

  // A WIRE's first end goes anywhere on the electrical grid. Every later
  // end is held to horizontal, vertical or 45 degrees from the one
  // before -- unless Shift is held, which frees it to any grid point.
  if (!started || mods.testFlag(Qt::ShiftModifier))
    return interact.snapWirePoint(scenePos);

  return constrainEnd(from, scenePos);
}

void WireToolActivity::click(const QPointF        &scenePos,
                             Qt::KeyboardModifiers mods) {
  // One helper for the click and the preview, so what is committed is
  // always what was shown.
  const Point at = toolPoint(scenePos, mods);

  if (!started) {
    from    = at;
    started = true;

    // Where this run began on the undo stack. Backspace will not go
    // below it.
    chainStartIndex =
        (interact.undoStack != nullptr) ? interact.undoStack->index() : -1;
    chainPoints = {at};
    updtPreview(scenePos, mods);
    return;
  }

  // A click on the point we started from would make a zero-length wire;
  // treat it as still placing the first end rather than committing
  // nothing.
  if (at.x == from.x && at.y == from.y) return;

  commitSegment(from, at);

  // ...and the next segment begins where this one ended, so segments
  // chain without re-arming.
  from = at;
  chainPoints.append(at);
  updtPreview(scenePos, mods);
}

bool WireToolActivity::mouseDoubleClick(QMouseEvent *event) {
  if (event->button() != Qt::LeftButton)
    return ToolActivity::mouseDoubleClick(event);

  // The first click of the pair has already placed this point (or
  // committed the segment to it); this one adds nothing there -- a click
  // on the point a segment starts from is ignored -- unless the pointer
  // moved to another grid point in between.
  click(interact.view->mapToScene(event->pos()), event->modifiers());

  // Then the chain ends, with nothing live: the next click starts a new
  // wire.
  abandon();
  return true;
}

bool WireToolActivity::track(const QPointF        &scenePos,
                             Qt::KeyboardModifiers mods) {
  // Shift applies to the LINE tool's grid; a wire is electrical and
  // always snaps to 100 (Shift frees its direction instead).
  if (!started) return false;
  updtPreview(scenePos, mods);
  return true;
}

void WireToolActivity::updtPreview(const QPointF        &scenePos,
                                   Qt::KeyboardModifiers mods) {
  QGraphicsScene *scene = interact.view->scene();
  if (!started || scene == nullptr) return;

  const Point at = toolPoint(scenePos, mods);

  if (preview == nullptr) {
    // The SAME pen a finished wire uses, so the segment looks the same
    // before and after it is committed -- and so wire styling, when it
    // becomes configurable, applies here without a second code path.
    QGraphicsLineItem *line = new QGraphicsLineItem();

    // Wires preview in the wire pen; lines in the annotation color, so
    // the preview already shows which is being drawn.
    if (tool == SchTool::Line) {
      QPen pen(RenderStyle::current().graphicAnnotation);
      pen.setCosmetic(true);
      line->setPen(pen);
    } else {
      line->setPen(SchItemWire::wirePen());
    }

    // Where the wire or line it previews will draw.
    line->setZValue(SchItemBase::drawZ(tool == SchTool::Line
                                           ? SchItemBase::DrawKind::Line
                                           : SchItemBase::DrawKind::Wire,
                                       scene));
    scene->addItem(line);
    preview = line;

    // Handles on both ends of the segment being drawn, so it uses the
    // same vocabulary as an existing wire's endpoints -- and so the point
    // the next segment will chain from is visible rather than implied.
    for (int i = 0; i < 2; ++i) {
      SchEditHandle *handle = new SchEditHandle();
      scene->addItem(handle);
      previewHandles.append(handle);
    }
  }

  static_cast<QGraphicsLineItem *>(preview)->setLine(from.x, from.y, at.x,
                                                     at.y);

  if (previewHandles.size() >= 2) {
    previewHandles[0]->setPos(from.x, from.y);
    previewHandles[1]->setPos(at.x, at.y);
  }
}

void WireToolActivity::commitSegment(const Point &a, const Point &b) {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;
  if (scene == nullptr || undoStack == nullptr) return;

  // A LINE is annotation, not wiring: nothing connects to it, so it skips
  // the pin-crossing analysis and the connectivity passes entirely. It
  // still collapses with collinear neighbors, which is the one behavior
  // it shares with wires.
  //
  // Added at the SCHEMATIC level, like every annotation -- lines, shapes,
  // comments and directives are never part of a symbol.
  if (tool == SchTool::Line) {
    QUndoCommand *gesture = new QUndoCommand(QObject::tr("Add Line"));

    QGraphicsItem *line = SchConnect::makeLineLike(nullptr, a, b);
    scene->addItem(line);

    new AddRemElemsCmd(scene, {line}, AddRemElemsCmd::Mode::Add,
                       interact.treeRootNode(), gesture);

    SchConnect::normalizeAnnotations(scene, interact.treeRootNode(), gesture);

    undoStack->push(gesture);
    return;
  }

  // The segment may cross component pins: cut there, and drop the parts
  // that run through a component's body. See splitSegmentAtPins().
  const QList<QPair<Point, Point>> pieces =
      SchConnect::splitSegmentAtPins(scene, a, b);

  if (pieces.isEmpty()) return;

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Add Wire"));

  // Scene FIRST, then the commands -- the connectivity passes below read
  // the scene, and commands do not apply until push.
  QList<QGraphicsItem *> added;
  for (const QPair<Point, Point> &piece : pieces) {
    if (piece.first.x == piece.second.x && piece.first.y == piece.second.y)
      continue;

    QGraphicsItem *wire =
        SchConnect::makeWireLike(nullptr, piece.first, piece.second);
    scene->addItem(wire);
    added.append(wire);
  }

  if (added.isEmpty()) {
    delete gesture;
    return;
  }

  new AddRemElemsCmd(scene, added, AddRemElemsCmd::Mode::Add,
                     interact.treeRootNode(), gesture);

  // The new wire can land on existing geometry exactly as a dragged one
  // can, so the usual passes follow.
  SchConnect::normalizeConnectivity(scene, interact.treeRootNode(), gesture);

  undoStack->push(gesture);
}

void WireToolActivity::clearPreview() {
  discardItems(interact.view, previewHandles);
  discardItem(interact.view, preview);
}

void WireToolActivity::abandon() {
  clearPreview();
  started         = false;
  chainStartIndex = -1;
  chainPoints.clear();
}

bool WireToolActivity::backspace() {
  // Each finished segment has already been COMMITTED, so stepping back
  // means undoing that command -- not merely adjusting state, which is
  // what the shape tools need.
  //
  // No run started: the key is left alone, and the tool stays armed.
  if (!started) return false;

  QUndoStack *undoStack = interact.undoStack;
  if (undoStack != nullptr && chainStartIndex >= 0 &&
      undoStack->index() > chainStartIndex && chainPoints.size() >= 2) {
    interact.undoStep();

    // The run resumes from the vertex the undone segment STARTED at, so
    // the live segment is drawn from there to the pointer and the next
    // click continues the run rather than beginning a detached one.
    //
    // Taken from the recorded vertices rather than from the scene: the
    // undone segment no longer exists, and several wires may meet at the
    // point it began from, so the scene cannot say which one this run
    // was building.
    chainPoints.removeLast();
    from = chainPoints.last();

    // Redrawn immediately at the pointer, so the live segment follows
    // from the restored vertex without waiting for a mouse move.
    QWidget     *port    = interact.view->viewport();
    const QPoint viewPos = port->mapFromGlobal(QCursor::pos());
    updtPreview(interact.view->mapToScene(viewPos), Qt::NoModifier);

    return true;
  }

  // Only the run's first end left: dropped, and the tool stays armed.
  abandon();
  return true;
}

bool WireToolActivity::escape() {
  // No run: the tool goes.
  if (!started) return ToolActivity::escape();

  // A run ends, what it committed kept; the next click begins a new one.
  abandon();
  return true;
}

// ---------------------------------------------------------------------------
// ShapeToolActivity
// ---------------------------------------------------------------------------

QGraphicsItem *ShapeToolActivity::makeElement(const Point &at) const {
  // Every point starts collapsed onto the first click, so the element is
  // degenerate but valid until the pointer moves.
  switch (tool) {
  case SchTool::Line: {
    ItemLinePtr rec = ItemLine::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);
    return newElement<SchItemLine>(rec);
  }

  case SchTool::Box: {
    ItemRectPtr rec = ItemRect::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);

    // Colors come from the REGISTRY, not from hard-coded values: mode
    // 0x01 means "this element type's default", which resolves to
    // CADgrapicAnnotation for the outline, and 0x04 means the solid
    // annotation fill color. See SchColorDecode.
    //
    // Width and style stay at the record's defaults -- CADlineWidth is
    // read from the registry but nothing applies it yet, so setting it
    // here would have no visible effect.
    rec->lineColor.setValue(kColorTypeDefault);
    rec->fillColor.setValue(kColorSolidFill);

    return newElement<SchItemRect>(rec);
  }

  case SchTool::Ellipse: {
    ItemEllipsePtr rec = ItemEllipse::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);

    // As for a box: outline from the element type's default color, fill
    // from the solid annotation color. See SchColorDecode.
    rec->lineColor.setValue(kColorTypeDefault);
    rec->fillColor.setValue(kColorSolidFill);

    return newElement<SchItemEllipse>(rec);
  }

  case SchTool::Coil: {
    ItemCoilPtr rec = ItemCoil::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);
    rec->lineColor.setValue(kColorTypeDefault);
    return newElement<SchItemCoil>(rec);
  }

  case SchTool::Zigzag: {
    ItemZigzagPtr rec = ItemZigzag::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);
    rec->lineColor.setValue(kColorTypeDefault);
    return newElement<SchItemZigzag>(rec);
  }

  case SchTool::Arc3P: {
    ItemArc3pPtr rec = ItemArc3P::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);
    rec->pt3.setValue(at);
    return newElement<SchItemArc3P>(rec);
  }

  case SchTool::Arc4P: {
    // All four points start on the first click; the preview spreads them
    // out as the gesture proceeds -- see updtArc4P().
    ItemArc4pPtr rec = ItemArc4P::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);
    rec->pt3.setValue(at);
    rec->pt4.setValue(at);
    rec->lineColor.setValue(kColorTypeDefault);
    return newElement<SchItemArc4P>(rec);
  }

  case SchTool::Triangle: {
    // Unreachable in practice -- the triangle tool builds its element at
    // the SECOND click, once there is a segment to hang it on -- but kept
    // consistent so the two paths cannot drift.
    ItemTrianglePtr rec = ItemTriangle::makePtr();
    rec->pt1.setValue(at);
    rec->pt2.setValue(at);
    rec->pt3.setValue(at);
    rec->lineColor.setValue(kColorTypeDefault);
    rec->fillColor.setValue(kColorSolidFill);
    return newElement<SchItemTriangle>(rec);
  }

  default:
    break;
  }

  return nullptr;
}

void ShapeToolActivity::updtHandles() {
  QGraphicsScene *scene = interact.view->scene();
  if (element == nullptr || scene == nullptr) return;

  const QList<Point> pts = element->controlPoints();

  while (handles.size() < pts.size()) {
    SchEditHandle *handle = new SchEditHandle();
    scene->addItem(handle);
    handles.append(handle);
  }

  // The four-point arc parks its not-yet-placed ray points far out along
  // their rays -- only a ray's direction matters -- so their markers are
  // hidden. Visible ones would sit off-screen and, being scene items,
  // would stretch the scene rect and move the scroll bars.
  const int shown =
      (tool == SchTool::Arc4P) ? (placed + 1) : static_cast<int>(pts.size());

  for (int i = 0; i < pts.size() && i < handles.size(); ++i) {
    handles[i]->setPos(pts[i].x, pts[i].y);
    handles[i]->setVisible(i < shown);
  }
}

void ShapeToolActivity::updtFirstLine(const Point &a, const Point &b) {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr) return;

  if (firstLine == nullptr) {
    // The SAME pen a wire draws with: placing an arc's endpoints is meant
    // to look exactly like dragging a wire endpoint, markers and all, so
    // it uses the wire's own appearance rather than an approximation.
    QGraphicsLineItem *line = new QGraphicsLineItem();
    line->setPen(SchItemWire::wirePen());
    line->setZValue(SchItemBase::kZDecoration);
    scene->addItem(line);
    firstLine = line;

    for (int i = 0; i < 2; ++i) {
      SchEditHandle *handle = new SchEditHandle();
      scene->addItem(handle);
      firstLineHandles.append(handle);
    }
  }

  static_cast<QGraphicsLineItem *>(firstLine)->setLine(a.x, a.y, b.x, b.y);

  if (firstLineHandles.size() >= 2) {
    firstLineHandles[0]->setPos(a.x, a.y);
    firstLineHandles[1]->setPos(b.x, b.y);
  }
}

void ShapeToolActivity::clearFirstLine() {
  discardItems(interact.view, firstLineHandles);
  discardItem(interact.view, firstLine);
}

void ShapeToolActivity::click(const QPointF        &scenePos,
                              Qt::KeyboardModifiers mods) {
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr) return;

  const Point at    = interact.snapGraphicPoint(scenePos, mods);
  const int   total = schToolPointCount(tool);
  if (total <= 0) return;

  // An ARC places its two ENDPOINTS first, exactly as a wire does: a
  // handle at the first click, a rubber line to the pointer, a handle at
  // the second. Only then is there an arc to draw, and the third point
  // bends it.
  //
  // Creating the arc on the first click instead -- which is what the
  // other tools do -- would leave it collapsed to a point and then to a
  // line, which reads as nothing happening.
  if ((tool == SchTool::Arc3P || tool == SchTool::Triangle) &&
      element == nullptr) {
    if (firstLine == nullptr) {
      first = at;
      updtFirstLine(first, at);
      return;
    }

    // Second click: both endpoints are now fixed. The straight line and
    // its markers STAY until the pointer moves, so the moment of the
    // click looks like a finished wire rather than flicking to a
    // degenerate arc; the first movement swaps the line for the real
    // arc, which then bends live.
    //
    // A second point on top of the first is no segment at all, so the
    // click is ignored rather than advancing the gesture.
    if (at.x == first.x && at.y == first.y) return;

    updtFirstLine(first, at);

    QGraphicsItem *item = nullptr;

    if (tool == SchTool::Triangle) {
      ItemTrianglePtr rec = ItemTriangle::makePtr();
      rec->pt1.setValue(first);
      rec->pt2.setValue(at);
      rec->pt3.setValue(at);

      // Outline and fill from the registry, as for a box: mode 0x01 is
      // the element type's default color, 0x04 the solid annotation
      // fill. See SchColorDecode.
      rec->lineColor.setValue(kColorTypeDefault);
      rec->fillColor.setValue(kColorSolidFill);

      item = newElement<SchItemTriangle>(rec);
    } else {
      ItemArc3pPtr rec = ItemArc3P::makePtr();
      rec->pt1.setValue(first);
      rec->pt2.setValue(at);
      rec->pt3.setValue(at);
      rec->lineColor.setValue(kColorTypeDefault);

      item = newElement<SchItemArc3P>(rec);
    }

    element = dynamic_cast<SchItemBase *>(item);
    scene->addItem(item);
    placed = 2;
    return;
  }

  // First click: create the element with every point on the cursor.
  if (element == nullptr) {
    QGraphicsItem *item = makeElement(at);
    if (item == nullptr) return;

    element = dynamic_cast<SchItemBase *>(item);
    if (element == nullptr) {
      delete item;
      return;
    }

    scene->addItem(item);
    placed = 1;
    updtHandles();
    return;
  }

  // A TRIANGLE whose three points are collinear has no area: the two
  // segments lie on top of each other and collapse into one. The click is
  // ignored -- the count does not advance -- so the user goes on choosing
  // a third point until one makes a triangle.
  if (tool == SchTool::Triangle && placed == 2) {
    const QList<Point> pts = element->controlPoints();

    if (pts.size() >= 2) {
      const qint64 cross =
          static_cast<qint64>(pts[1].x - pts[0].x) * (at.y - pts[0].y) -
          static_cast<qint64>(pts[1].y - pts[0].y) * (at.x - pts[0].x);

      if (cross == 0) return;
    }
  }

  // Subsequent clicks fix the point the pointer has been dragging.
  element->setControlPoint(placed, at);
  ++placed;

  if (placed >= total) commit();
}

void ShapeToolActivity::updtArc4P(const Point &at) {
  if (element == nullptr) return;

  const QList<Point> pts = element->controlPoints();
  if (pts.size() < 4) return;

  switch (placed) {
  case 1: {
    // Sizing the box: show the WHOLE ellipse, so what is being sized is
    // visible rather than an empty box.
    const Point center((pts[0].x + at.x) / 2, (pts[0].y + at.y) / 2);
    const Point east(center.x + 20000, center.y);

    element->setControlPoint(1, at);
    element->setControlPoint(2, east);
    element->setControlPoint(3, rayJustClockwise(center, east));
    break;
  }

  case 2: {
    // Choosing the start ray: the whole ellipse again, starting at the
    // pointer -- the start has no visible effect until there is an end.
    const Point center((pts[0].x + pts[1].x) / 2, (pts[0].y + pts[1].y) / 2);

    element->setControlPoint(2, at);
    element->setControlPoint(3, rayJustClockwise(center, at));
    break;
  }

  case 3:
    // Choosing the end ray: the real arc, live, counter-clockwise from
    // the start ray to the pointer.
    element->setControlPoint(3, at);
    break;

  default:
    break;
  }
}

bool ShapeToolActivity::track(const QPointF        &scenePos,
                              Qt::KeyboardModifiers mods) {
  // firstLine counts as well as element: the arc and the triangle spend
  // their FIRST stage with only a rubber line on screen and no element
  // yet, and requiring an element here meant the pointer was ignored
  // until the second click created one.
  if (element == nullptr && firstLine == nullptr) return false;

  // Before the second click there is no arc yet, only the wire-like line
  // being dragged out.
  if (firstLine != nullptr && element == nullptr) {
    updtFirstLine(first, interact.snapGraphicPoint(scenePos, mods));
    return true;
  }

  // The first movement after the second click retires the straight line;
  // from here the element itself is the preview.
  clearFirstLine();

  const Point at    = interact.snapGraphicPoint(scenePos, mods);
  const int   total = schToolPointCount(tool);

  // The four-point arc previews stage by stage, because until the last
  // click its points do not describe a visible arc at all.
  if (tool == SchTool::Arc4P) {
    updtArc4P(at);
    updtHandles();
    return true;
  }

  // The point currently being placed follows the pointer. For a
  // three-point tool the yet-to-be-placed points follow it too, so the
  // element stays a sensible shape rather than collapsing to a line with
  // a stray corner at the origin.
  for (int i = placed; i < total; ++i) element->setControlPoint(i, at);

  updtHandles();
  return true;
}

void ShapeToolActivity::commit() {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;
  if (element == nullptr || scene == nullptr || undoStack == nullptr) return;

  // A shape drawn with all its points in one place is not a shape.
  // Discarded outright rather than added and then cleaned up, so it never
  // reaches the undo stack at all.
  const QList<Point> pts        = element->controlPoints();
  bool               degenerate = (pts.size() >= 2);

  for (int i = 1; i < pts.size(); ++i)
    if (pts[i].x != pts[0].x || pts[i].y != pts[0].y) degenerate = false;

  if (degenerate) {
    abandon();
    return;
  }

  QGraphicsItem *item = element;
  element             = nullptr;
  placed              = 0;

  // The markers belong to the placement; edit mode puts its own back.
  discardItems(interact.view, handles);

  // Already in the scene -- AddRemElemsCmd skips the scene half and takes
  // care of the document tree, the same arrangement paste and the wire
  // tool use.
  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Add Annotation"));
  new AddRemElemsCmd(scene, {item}, AddRemElemsCmd::Mode::Add,
                     interact.treeRootNode(), gesture);
  undoStack->push(gesture);

  // The tool DISARMS after one shape: drawing another means choosing it
  // again. That is what lets the finished element be edited straight
  // away -- an armed tool would take the next click for itself.
  //
  // The finished element is left in EDIT mode -- its control points shown
  // -- rather than merely selected, so the shape can be adjusted
  // immediately after drawing it.
  finish();

  scene->clearSelection();

  if (SchItemBase *schItem = dynamic_cast<SchItemBase *>(item))
    interact.enterLiveEdit(schItem);
}

void ShapeToolActivity::abandon() {
  clearFirstLine();
  discardItems(interact.view, handles);

  QGraphicsItem *item = element;
  element             = nullptr;
  placed              = 0;
  discardItem(interact.view, item);
}

bool ShapeToolActivity::backspace() {
  // Nothing is committed until the LAST click, so stepping back is
  // bookkeeping rather than an undo.
  //
  // Only two states can exist here, because a tool commits the moment its
  // last point is placed:
  //   - a 2-point shape with its first point fixed
  //   - a 3-point shape with its first two fixed
  // There is never a partially-placed element with more points still
  // outstanding, so there is no "release one point and keep the rest"
  // case to write.
  if (element != nullptr) {
    // The four-point arc steps back ONE click at a time: its element
    // exists from the first click, so there is no stage boundary to
    // cross, and releasing a point lets the preview take it over again.
    if (tool == SchTool::Arc4P && placed > 1) {
      --placed;

      QWidget     *port    = interact.view->viewport();
      const QPoint viewPos = port->mapFromGlobal(QCursor::pos());
      updtArc4P(interact.snapGraphicPoint(interact.view->mapToScene(viewPos),
                                          Qt::NoModifier));
      updtHandles();
      return true;
    }

    // A three-point tool goes back across its STAGE boundary: the element
    // only exists once two points are fixed, so stepping back to one
    // destroys it and restores the rubber line from the first point --
    // which is where the second click left off.
    if (tool == SchTool::Arc3P || tool == SchTool::Triangle) {
      abandon();
      updtFirstLine(first, first);
      return true;
    }

    // A two-point shape goes back to having no points placed. The tool
    // stays armed, so the next click starts it again.
    abandon();
    return true;
  }

  // Only the first point placed: back to none, the tool still armed.
  if (firstLine != nullptr) {
    abandon();
    return true;
  }

  // Nothing placed: Backspace is Escape.
  stop();
  return true;
}

// ---------------------------------------------------------------------------
// TapToolActivity
// ---------------------------------------------------------------------------

void TapToolActivity::enter() {
  ToolActivity::enter();

  // Shown at once under the pointer if it is in the view; armed from a
  // menu or the toolbar it is elsewhere, and the tap appears when the
  // pointer first arrives (the first track()).
  QWidget     *port    = interact.view->viewport();
  const QPoint viewPos = port->mapFromGlobal(QCursor::pos());
  if (!port->rect().contains(viewPos)) return;

  track(interact.view->mapToScene(viewPos), Qt::NoModifier);
}

void TapToolActivity::turn(SchViewInteract::Xform xform) {
  // Not yet in the view: not turned -- what appears is what was picked.
  if (preview == nullptr) return;

  const bool rotate = (xform == SchViewInteract::Xform::RotateCcw ||
                       xform == SchViewInteract::Xform::RotateCw);

  // The floating tap turns about its FIRST end, which is the one on the
  // cursor -- so it pivots where the user is pointing.
  dir = SchViewInteract::tapVectorAfter(
      dir, rotate, xform == SchViewInteract::Xform::RotateCcw,
      xform == SchViewInteract::Xform::MirrorX);

  if (SchItemTap *tap = dynamic_cast<SchItemTap *>(preview))
    tap->setControlPoint(1, Point(at.x + dir.x, at.y + dir.y));
}

bool TapToolActivity::track(const QPointF &scenePos, Qt::KeyboardModifiers) {
  // The floating tap follows the pointer, button or not.
  QGraphicsScene *scene = interact.view->scene();
  if (scene == nullptr) return true;

  at = interact.snapWirePoint(scenePos); // electrical: always the 100 grid
  const Point tip(at.x + dir.x, at.y + dir.y);

  if (preview == nullptr) {
    // A real tap, so it is drawn exactly as it will be -- and judges
    // itself valid or invalid against what it hovers over. It has no
    // document node and steps out of the scene whenever anything is
    // committed.
    ItemTapPtr record = ItemTap::makePtr();
    record->pt1.setValue(at);
    record->pt2.setValue(tip);

    SchItemTap *tap = new SchItemTap(record);
    tap->setFlag(QGraphicsItem::ItemIsSelectable, false);
    tap->setFlag(QGraphicsItem::ItemIsMovable, false);
    scene->addItem(tap);
    preview = tap;
    return true;
  }

  SchItemTap *tap = static_cast<SchItemTap *>(preview);
  tap->setControlPoint(0, at);
  tap->setControlPoint(1, tip);
  return true;
}

void TapToolActivity::click(const QPointF &scenePos, Qt::KeyboardModifiers) {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;
  if (scene == nullptr || undoStack == nullptr) return;

  track(scenePos, Qt::NoModifier);
  const Point tip(at.x + dir.x, at.y + dir.y);

  // The preview steps out while the passes run, so they see only the
  // committed tap, then comes back for the next drop.
  if (preview != nullptr) scene->removeItem(preview);

  ItemTapPtr record = ItemTap::makePtr();
  record->pt1.setValue(at);
  record->pt2.setValue(tip);

  SchItemTap *tap = new SelHiLiteItem<SchItemTap>(record);
  tap->setNode(TreeNode::make(record)); // attached by AddRemElemsCmd
  scene->addItem(tap);

  QUndoCommand *gesture = new QUndoCommand(QObject::tr("Add Bus Tap"));
  new AddRemElemsCmd(scene, {tap}, AddRemElemsCmd::Mode::Add,
                     interact.treeRootNode(), gesture);

  // A dropped tap can land on wires -- split them -- and its ends anchor
  // labels, exactly as a wire end would.
  SchConnect::normalizeConnectivity(scene, interact.treeRootNode(), gesture);
  undoStack->push(gesture);

  if (preview != nullptr) scene->addItem(preview);
}

void TapToolActivity::abandon() { discardItem(interact.view, preview); }

// ---------------------------------------------------------------------------
// TextDropActivity
// ---------------------------------------------------------------------------

void TextDropActivity::click(const QPointF        &scenePos,
                             Qt::KeyboardModifiers mods) {
  QGraphicsScene *scene     = interact.view->scene();
  QUndoStack     *undoStack = interact.undoStack;
  if (scene == nullptr || undoStack == nullptr) return;

  const bool  comment = (tool == SchTool::Comment);
  const Point at      = interact.snapGraphicPoint(scenePos, mods);

  ItemTextPtr rec = ItemText::makePtr();
  rec->pt1.setValue(at);
  // QSpice's DefaultTextSize, as QSchEdit has it (its own copy, or
  // QSpice's).
  rec->fontSize.setValue(
      static_cast<float>(RenderStyle::current().defaultTextSize));

  // Upright, anchored at its top-left -- the orientation QSpice calls
  // "Normal" (rotation 0, alignment WEST|NORTH).
  rec->rotateAlign.setValue(sch::core::kAlignHWest | sch::core::kAlignVNorth);

  // The comment flag is the ONLY difference between the two tools. It
  // also decides the color: CADcommentText rather than CADnormalSchText,
  // which SchItemText works out from this flag.
  if (comment) rec->textFlags.setValue(1);

  rec->textColor.setValue(kColorTypeDefault);

  QGraphicsItem *item = newElement<SchItemText>(rec);
  scene->addItem(item);

  // Disarmed BEFORE editing: the editor is an activity of its own, and
  // starts once this one is over.
  finish();

  // Straight into the editor -- an empty text element is invisible, so
  // dropping one and leaving the user to find it would be useless.
  //
  // NOT added to the document here: the editor adds it when it commits,
  // with its text, as ONE undo step, and a cancel discards it. Adding it
  // now made two steps, and Escape left an empty, invisible text behind.
  SchItemBase *schItem = dynamic_cast<SchItemBase *>(item);
  if (schItem != nullptr &&
      interact.beginNewTextEdit(schItem, comment ? QObject::tr("Add Comment")
                                                 : QObject::tr("Add Text")))
    return;

  scene->removeItem(item);
  delete item;
}
