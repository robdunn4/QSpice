#include "InteractActivity.h"

#include <QApplication>
#include <QCursor>
#include <QGraphicsLineItem>
#include <QGraphicsView>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QList>
#include <QMouseEvent>
#include <QPolygonF>
#include <QScrollBar>

#include <cmath>

#include <SchItemPin.h>

#include "CursorClip.h"
#include "InputPrefs.h"
#include "InteractController.h"
#include "InteractGesture.h"
#include "PlaceIcons.h"
#include "SchViewInteract.h"

// ---------------------------------------------------------------------------
// SelectActivity
// ---------------------------------------------------------------------------

bool SelectActivity::mousePress(QMouseEvent *event) {
  return interact.handleMousePress(event);
}

bool SelectActivity::mouseMove(QMouseEvent *event) {
  return interact.handleMouseMove(event);
}

bool SelectActivity::mouseRelease(QMouseEvent *event) {
  return interact.handleMouseRelease(event);
}

bool SelectActivity::mouseDoubleClick(QMouseEvent *event) {
  return interact.handleMouseDoubleClick(event);
}

bool SelectActivity::keyPress(QKeyEvent *event) {
  return interact.handleKeyPress(event);
}

void SelectActivity::restoreCursor() {
  interact.view->viewport()->unsetCursor();
}

// ---------------------------------------------------------------------------
// ColorPickActivity
// ---------------------------------------------------------------------------

void ColorPickActivity::enter() {
  // A cross-hair says "click something".
  interact.view->viewport()->setCursor(Qt::CrossCursor);
}

void ColorPickActivity::end() { interact.view->viewport()->unsetCursor(); }

bool ColorPickActivity::mousePress(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton && pickCb)
    pickCb(interact.view->mapToScene(event->pos()));
  event->accept();
  return true;
}

bool ColorPickActivity::mouseMove(QMouseEvent *event) {
  event->accept();
  return true;
}

bool ColorPickActivity::mouseRelease(QMouseEvent *event) {
  event->accept();
  return true;
}

bool ColorPickActivity::mouseDoubleClick(QMouseEvent *event) {
  event->accept();
  return true;
}

bool ColorPickActivity::keyPress(QKeyEvent *event) {
  // The scrolling keys come back unhandled, to the view's own scrolling;
  // nothing else does anything.
  static const QList<int> kScrollKeys = {
      Qt::Key_Left,   Qt::Key_Right,    Qt::Key_Up,   Qt::Key_Down,
      Qt::Key_PageUp, Qt::Key_PageDown, Qt::Key_Home, Qt::Key_End};
  if (kScrollKeys.contains(event->key())) return false;

  event->accept();
  return true;
}

void ColorPickActivity::restoreCursor() {
  interact.view->viewport()->setCursor(Qt::CrossCursor);
}

// ---------------------------------------------------------------------------
// Placement keys -- shared by the two placement activities
// ---------------------------------------------------------------------------

namespace {

// Escape ends placing; the scrolling keys go on to the view, as for
// ColorPick; nothing else does anything.
bool placementKey(SchViewInteract &interact, QKeyEvent *event) {
  if (event->key() == Qt::Key_Escape) {
    if (interact.controller != nullptr) interact.controller->stop();
    event->accept();
    return true;
  }

  static const QList<int> kScrollKeys = {
      Qt::Key_Left,   Qt::Key_Right,    Qt::Key_Up,   Qt::Key_Down,
      Qt::Key_PageUp, Qt::Key_PageDown, Qt::Key_Home, Qt::Key_End};
  if (kScrollKeys.contains(event->key())) return false;

  event->accept();
  return true;
}

// Where the pointer is over `view`'s viewport, in the scene; false when
// it is outside.
bool pointerInView(const QGraphicsView *view, QPointF &scenePos) {
  const QPoint at = view->viewport()->mapFromGlobal(QCursor::pos());
  if (!view->viewport()->rect().contains(at)) return false;

  scenePos = view->mapToScene(at);
  return true;
}

} // namespace

// ---------------------------------------------------------------------------
// PinPlaceActivity
// ---------------------------------------------------------------------------

PinPlaceActivity::~PinPlaceActivity() {
  // Never left holding the pointer, however this ends.
  freePointer();
}

void PinPlaceActivity::enter() {
  restoreCursor();

  // A pin with no label: the marker alone. Never in the document -- each
  // click adds a pin of its own.
  ItemPinPtr rec = ItemPin::makePtr();
  if (!rec->parseItem("(0,0) (0,0) 0.681 7 0 0x0 -1 \"\"")) return;

  marker = new sch::render::SchItemPin(rec, comp);
  marker->setVisible(false); // until the pointer is over the view

  // A SYMBOL's pin (no block): a marker of the scene's own, never picked
  // or dragged, and the pointer left free -- the whole canvas is the
  // symbol's.
  if (comp == nullptr) {
    marker->setFlag(QGraphicsItem::ItemIsSelectable, false);
    marker->setFlag(QGraphicsItem::ItemIsMovable, false);
    if (interact.view->scene() != nullptr)
      interact.view->scene()->addItem(marker);
    marker->setHighlighted(true);

    QPointF scenePos;
    if (pointerInView(interact.view, scenePos)) follow(scenePos);
    return;
  }

  // Lit, as a pin is when its row is chosen in Symbol Properties: plain
  // to see against the block's own pins. (The pane leaves a pin with no
  // record alone -- see MainWin::onHighlightPart().)
  marker->setHighlighted(true);

  // Re-confined whenever what is shown moves -- a scroll, a zoom (which
  // scrolls), an edge pan -- and freed while the application is not in
  // front: the clip is system-wide.
  QWidget *viewport = interact.view->viewport();
  watches.append(QObject::connect(interact.view->horizontalScrollBar(),
                                  &QScrollBar::valueChanged, viewport,
                                  [this]() { confine(); }));
  watches.append(QObject::connect(interact.view->verticalScrollBar(),
                                  &QScrollBar::valueChanged, viewport,
                                  [this]() { confine(); }));
  watches.append(QObject::connect(qApp,
                                  &QGuiApplication::applicationStateChanged,
                                  viewport, [this](Qt::ApplicationState state) {
                                    if (state == Qt::ApplicationActive)
                                      confine();
                                    else cursorclip::release();
                                  }));

  // Onto the block first, if the pointer is elsewhere: the menu that
  // started this may have been well away from it.
  const QRect area = pointerArea();
  if (area.isEmpty()) return;

  const QPoint at = viewport->mapFromGlobal(QCursor::pos());
  if (!area.contains(at)) QCursor::setPos(viewport->mapToGlobal(keptIn(at)));

  confine();
  follow(interact.view->mapToScene(
      keptIn(viewport->mapFromGlobal(QCursor::pos()))));
}

void PinPlaceActivity::end() {
  freePointer();
  interact.view->viewport()->unsetCursor();

  if (marker == nullptr) return;

  // The block's box takes in its children: told before one goes.
  if (sch::render::SchItemBase *owner =
          dynamic_cast<sch::render::SchItemBase *>(comp))
    owner->displayChanged();

  if (marker->scene() != nullptr) marker->scene()->removeItem(marker);
  delete marker;
  marker = nullptr;
}

QList<QGraphicsItem *> PinPlaceActivity::items() const {
  if (marker == nullptr) return {};
  return {marker};
}

QRect PinPlaceActivity::pointerArea() const {
  // A symbol's pin: anywhere in the view.
  if (comp == nullptr) return interact.view->viewport()->rect();

  const QRectF box = blockpin::blockBox(comp);
  if (box.isNull()) return QRect();

  // Half a grid step beyond the box: room to come at an edge from either
  // side. As SHOWN -- the block may be turned or mirrored.
  constexpr double kHalfStep = 50.0;
  const QPolygonF  shown     = comp->mapToScene(
      box.adjusted(-kHalfStep, -kHalfStep, kHalfStep, kHalfStep));

  const QRect area = interact.view->mapFromScene(shown).boundingRect();
  return area.intersected(interact.view->viewport()->rect());
}

QPoint PinPlaceActivity::keptIn(const QPoint &pos) const {
  const QRect area = pointerArea();
  if (area.isEmpty()) return pos;

  return QPoint(qBound(area.left(), pos.x(), area.right()),
                qBound(area.top(), pos.y(), area.bottom()));
}

void PinPlaceActivity::confine() {
  // Never while another application is in front: the clip is
  // system-wide. Coming back to the front confines it again.
  if (QGuiApplication::applicationState() != Qt::ApplicationActive) return;

  QWidget    *viewport = interact.view->viewport();
  const QRect area     = pointerArea();

  // Out of sight: nothing to hold the pointer to -- it is let go rather
  // than trapped somewhere that shows nothing.
  if (area.isEmpty()) {
    cursorclip::release();
    return;
  }

  cursorclip::confine(viewport,
                      QRect(viewport->mapToGlobal(area.topLeft()),
                            viewport->mapToGlobal(area.bottomRight())));
}

void PinPlaceActivity::freePointer() {
  for (const QMetaObject::Connection &watch : watches)
    QObject::disconnect(watch);
  watches.clear();

  cursorclip::release();
}

void PinPlaceActivity::follow(const QPointF &scenePos) {
  if (marker == nullptr) return;

  if (comp == nullptr) {
    marker->setControlPoint(0, interact.newSymPinPoint(scenePos));
    marker->setVisible(true);
    return;
  }

  const Point at = interact.newPortPoint(comp, scenePos);

  if (sch::render::SchItemBase *owner =
          dynamic_cast<sch::render::SchItemBase *>(comp))
    owner->displayChanged();

  marker->setControlPoint(0, at);
  marker->setVisible(true);
}

bool PinPlaceActivity::mousePress(QMouseEvent *event) {
  event->accept();

  // A right click ends placing, as it does for every tool.
  if (event->button() == Qt::RightButton) {
    if (interact.controller != nullptr) interact.controller->stop();
    return true;
  }

  if (event->button() != Qt::LeftButton) return true;

  const QPointF scenePos = interact.view->mapToScene(keptIn(event->pos()));
  follow(scenePos);

  if (comp == nullptr) {
    if (!interact.addSymPinAt(interact.newSymPinPoint(scenePos)))
      QApplication::beep();
    return true;
  }

  if (!interact.addPortAt(comp, interact.newPortPoint(comp, scenePos)))
    QApplication::beep();
  return true;
}

bool PinPlaceActivity::mouseMove(QMouseEvent *event) {
  event->accept();

  // Where the system cannot hold the pointer (anywhere but Windows), it
  // is pulled back onto the block when it strays.
  const QPoint at = keptIn(event->pos());
  if (at != event->pos())
    QCursor::setPos(interact.view->viewport()->mapToGlobal(at));

  follow(interact.view->mapToScene(at));
  return true;
}

bool PinPlaceActivity::mouseRelease(QMouseEvent *event) {
  event->accept();
  return true;
}

bool PinPlaceActivity::mouseDoubleClick(QMouseEvent *event) {
  event->accept();
  return true;
}

bool PinPlaceActivity::keyPress(QKeyEvent *event) {
  return placementKey(interact, event);
}

void PinPlaceActivity::restoreCursor() {
  interact.view->viewport()->setCursor(
      placeicons::pinCursor(interact.view->devicePixelRatioF()));
}

// ---------------------------------------------------------------------------
// AttrPlaceActivity
// ---------------------------------------------------------------------------

void AttrPlaceActivity::enter() {
  restoreCursor();

  // The dashed tether, as an attribute being dragged has.
  const Prefs *prefs = interact.prefs;
  QPen         pen((prefs != nullptr) ? prefs->tetherColor()
                                      : Prefs::kDefaultTetherColor);
  pen.setCosmetic(true);
  pen.setStyle(Qt::DashLine);

  tether = new QGraphicsLineItem();
  tether->setPen(pen);
  tether->setZValue(sch::render::SchItemBase::kZDecoration);
  tether->setVisible(false); // until the pointer is over the view
  if (interact.view->scene() != nullptr)
    interact.view->scene()->addItem(tether);

  QPointF scenePos;
  if (pointerInView(interact.view, scenePos)) follow(scenePos, Qt::NoModifier);
}

void AttrPlaceActivity::end() {
  interact.view->viewport()->unsetCursor();

  if (tether == nullptr) return;

  if (tether->scene() != nullptr) tether->scene()->removeItem(tether);
  delete tether;
  tether = nullptr;
}

QList<QGraphicsItem *> AttrPlaceActivity::items() const {
  if (tether == nullptr) return {};
  return {tether};
}

QPointF AttrPlaceActivity::snapped(const QPointF        &scenePos,
                                   Qt::KeyboardModifiers mods) const {
  // As the Text tool snaps.
  const Point at = interact.snapGraphicPoint(scenePos, mods);
  return QPointF(at.x, at.y);
}

void AttrPlaceActivity::follow(const QPointF        &scenePos,
                               Qt::KeyboardModifiers mods) {
  if (tether == nullptr || comp == nullptr) return;

  // From the middle of the SYMBOL BODY, which excludes its labels, as
  // the active label's tether runs.
  const sch::render::SchItemBase *owner =
      dynamic_cast<const sch::render::SchItemBase *>(comp);
  const QRectF body = (owner != nullptr)
                          ? comp->mapRectToScene(owner->elementRect())
                          : comp->mapRectToScene(comp->boundingRect());

  tether->setLine(QLineF(body.center(), snapped(scenePos, mods)));
  tether->setVisible(true);
}

bool AttrPlaceActivity::mousePress(QMouseEvent *event) {
  event->accept();

  if (event->button() == Qt::RightButton) {
    if (interact.controller != nullptr) interact.controller->stop();
    return true;
  }

  if (event->button() != Qt::LeftButton || comp == nullptr) return true;

  const QPointF scenePos = interact.view->mapToScene(event->pos());
  follow(scenePos, event->modifiers());

  // Stored in the component's own frame.
  const QPointF local =
      comp->mapFromScene(snapped(scenePos, event->modifiers()));
  const Point at(static_cast<int>(std::lround(local.x())),
                 static_cast<int>(std::lround(local.y())));

  if (!interact.addAttributeAt(comp, at)) QApplication::beep();
  return true;
}

bool AttrPlaceActivity::mouseMove(QMouseEvent *event) {
  event->accept();
  follow(interact.view->mapToScene(event->pos()), event->modifiers());
  return true;
}

bool AttrPlaceActivity::mouseRelease(QMouseEvent *event) {
  event->accept();
  return true;
}

bool AttrPlaceActivity::mouseDoubleClick(QMouseEvent *event) {
  event->accept();
  return true;
}

bool AttrPlaceActivity::keyPress(QKeyEvent *event) {
  return placementKey(interact, event);
}

void AttrPlaceActivity::restoreCursor() {
  interact.view->viewport()->setCursor(placeicons::attrCursor(
      interact.view->devicePixelRatioF(), interact.view->font()));
}
