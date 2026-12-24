#include "SymPreview.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>

#include <cmath>

#include <RenderStyle.h>
#include <SchTreeBuilder.h>

#include "SchClpbrd.h"

// SchRender names used in this file.
using sch::render::RenderStyle;
namespace SchTreeBuilder = sch::render::SchTreeBuilder;

namespace {

constexpr double kZoomStep   = 1.15;
constexpr double kFitMargin  = 1.25; // a little air around the symbol
constexpr double kMinFitSpan = 400.0;

// How far out the view may zoom, as a multiple of the fitted bounds.
constexpr double kMaxZoomOutFactor = 2.0;

} // namespace

SymPreview::SymPreview(QWidget *parent) : QGraphicsView(parent) {
  setScene(new QGraphicsScene(this));

  setRenderHint(QPainter::Antialiasing, true);
  setDragMode(QGraphicsView::NoDrag);
  setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

  // The SAME Y-flip the schematic uses. Without it every symbol would
  // preview upside down relative to how it will be placed, which is
  // worse than no preview at all.
  scale(1.0, -1.0);
}

void SymPreview::clearPreview() {
  scene()->clear();
  tree_ = ItemTree();
}

void SymPreview::showComponent(const NodePtr &component) {
  clearPreview();

  if (component == nullptr) return;

  // A COPY, like every other use of the library: the browser must not
  // consume the entry it is showing.
  const NodePtr copy = SchClpbrd::cloneSubtree(component);
  if (copy == nullptr) return;

  // A whole schematic (a .sch from a symbol folder) is shown as it is,
  // shrunk to fit like any symbol.
  if (copy->getEnumID() == QPI::SCH) {
    tree_.setRoot(copy);
  } else {
    tree_.setRoot(ItemBase::makeItem(QPI::SCH));

    const NodePtr root = tree_.root();
    if (root == nullptr) return;

    root->addLast(copy);
  }

  for (QGraphicsItem *item : SchTreeBuilder::buildTopLevelItems(tree_)) {
    // Nothing here is selectable or movable: this is a picture of a
    // symbol, not an editor.
    item->setFlag(QGraphicsItem::ItemIsSelectable, false);
    item->setFlag(QGraphicsItem::ItemIsMovable, false);
    scene()->addItem(item);
  }

  zoomToContent();
}

void SymPreview::zoomToContent() {
  userAdjusted_ = false;

  QRectF bounds = scene()->itemsBoundingRect();
  if (bounds.isEmpty()) {
    fitRect_  = QRectF();
    fitScale_ = 0.0;
    return;
  }

  // Widened before fitting: a symbol only a few units across would
  // otherwise be magnified until its line work filled the pane.
  if (bounds.width() < kMinFitSpan || bounds.height() < kMinFitSpan) {
    const QPointF center = bounds.center();
    const double  w      = qMax(bounds.width(), kMinFitSpan);
    const double  h      = qMax(bounds.height(), kMinFitSpan);
    bounds               = QRectF(center.x() - w / 2, center.y() - h / 2, w, h);
  }

  const QPointF center = bounds.center();
  bounds.setWidth(bounds.width() * kFitMargin);
  bounds.setHeight(bounds.height() * kFitMargin);
  bounds.moveCenter(center);

  fitRect_ = bounds;

  // The scene rect is set to the fit rect so the view has somewhere
  // definite to scroll within; without it Qt derives one from the
  // items and panning behaves oddly at the edges.
  setSceneRect(bounds);
  fitInView(bounds, Qt::KeepAspectRatio);

  fitScale_ = currentScale();
}

double SymPreview::currentScale() const {
  // hypot of the first row, not m11: the view carries a Y-flip, and m11
  // alone would not survive any rotation either.
  const QTransform xform = transform();
  return std::hypot(xform.m11(), xform.m12());
}

void SymPreview::resizeEvent(QResizeEvent *event) {
  QGraphicsView::resizeEvent(event);

  // Refit unless the user has taken over. This is what makes the
  // initial display correct: the first fit runs before the splitter has
  // given the preview its real size.
  if (!userAdjusted_ && fitRect_.isValid() && !fitRect_.isEmpty()) {
    fitInView(fitRect_, Qt::KeepAspectRatio);
    fitScale_ = currentScale();
  }
}

void SymPreview::drawBackground(QPainter *painter, const QRectF &rect) {
  painter->fillRect(rect, RenderStyle::current().background);
}

void SymPreview::wheelEvent(QWheelEvent *event) {
  // Zoom, as in the schematic -- the wheel scrolls nothing here, so it
  // does not need a modifier.
  const bool away = event->angleDelta().y() > 0;
  zoomStep(reverseWheel ? !away : away);
  event->accept();
}

void SymPreview::zoomIn() { zoomStep(true); }

void SymPreview::zoomOut() { zoomStep(false); }

void SymPreview::zoomToFit() {
  if (!fitRect_.isValid() || fitRect_.isEmpty()) return;

  // Back to the fit, and back under the resize rule: until the user
  // zooms or pans again, a resize refits.
  userAdjusted_ = false;
  fitInView(fitRect_, Qt::KeepAspectRatio);
  fitScale_ = currentScale();
}

void SymPreview::setZoomActions(QAction *fit, QAction *in, QAction *out) {
  fitAct_ = fit;
  inAct_  = in;
  outAct_ = out;
}

void SymPreview::zoomStepAt(bool in, const QPoint &viewPos) {
  // Scaled with no anchor, then scrolled so the scene point that was at
  // viewPos is there again.
  const QPointF                       scenePt = mapToScene(viewPos);
  const QGraphicsView::ViewportAnchor anchor  = transformationAnchor();
  setTransformationAnchor(QGraphicsView::NoAnchor);
  zoomStep(in);
  setTransformationAnchor(anchor);

  const QPoint delta = mapFromScene(scenePt) - viewPos;
  horizontalScrollBar()->setValue(horizontalScrollBar()->value() + delta.x());
  verticalScrollBar()->setValue(verticalScrollBar()->value() + delta.y());
}

void SymPreview::contextMenuEvent(QContextMenuEvent *event) {
  const QPoint viewPos    = viewport()->mapFromGlobal(event->globalPos());
  const bool   hasContent = fitRect_.isValid() && !fitRect_.isEmpty();

  // Each entry named as the window's command and carrying its shortcuts
  // as display text after a tab -- not as a real shortcut, which would
  // compete with the window's own.
  QMenu menu(this);
  struct Entry {
    QAction *source;
    int      which; // 0 fit, 1 in, 2 out
  };
  const Entry entries[] = {{fitAct_, 0}, {inAct_, 1}, {outAct_, 2}};

  for (const Entry &entry : entries) {
    if (entry.source == nullptr) continue;

    QStringList keys;
    for (const QKeySequence &seq : entry.source->shortcuts())
      if (!seq.isEmpty()) keys.append(seq.toString(QKeySequence::NativeText));

    QString text = entry.source->text();
    if (!keys.isEmpty())
      text += QLatin1Char('\t') + keys.join(QStringLiteral(", "));

    QAction *act = menu.addAction(entry.source->icon(), text);
    act->setEnabled(hasContent);
    act->setData(entry.which);
  }

  if (menu.isEmpty()) return;

  const QAction *chosen = menu.exec(event->globalPos());
  if (chosen == nullptr) return;

  const int which = chosen->data().toInt();
  if (which == 0) {
    zoomToFit();
    return;
  }
  zoomStepAt(which == 1, viewPos);
}

void SymPreview::zoomStep(bool in) {
  const double factor = in ? kZoomStep : (1.0 / kZoomStep);

  // Zooming OUT stops at twice the symbol's own bounds.
  //
  // There is nothing else in this scene, so zooming further just shrinks
  // the symbol into a speck in an empty pane -- and with no other
  // landmark the user cannot easily tell how far out they have gone or
  // how to get back.
  if (!in && fitScale_ > 0.0) {
    const double minScale = fitScale_ / kMaxZoomOutFactor;
    if (currentScale() * factor < minScale) {
      // Snap to the limit rather than refusing, so the last step out
      // still does something.
      const double allowed = minScale / currentScale();
      if (allowed < 1.0) {
        scale(allowed, allowed);
        userAdjusted_ = true;
      }
      return;
    }
  }

  scale(factor, factor);
  userAdjusted_ = true;
}

void SymPreview::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::MiddleButton ||
      event->button() == Qt::LeftButton) {
    panning_   = true;
    panOrigin_ = event->pos();
    viewport()->setCursor(Qt::ClosedHandCursor);
    event->accept();
    return;
  }

  QGraphicsView::mousePressEvent(event);
}

void SymPreview::mouseMoveEvent(QMouseEvent *event) {
  if (panning_) {
    // Moved through the SCROLL BARS rather than the transform, so the
    // zoom anchor and the scale are left alone -- the same approach the
    // schematic view takes.
    const QPoint delta = event->pos() - panOrigin_;
    panOrigin_         = event->pos();

    horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
    verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());

    userAdjusted_ = true;

    event->accept();
    return;
  }

  QGraphicsView::mouseMoveEvent(event);
}

void SymPreview::mouseReleaseEvent(QMouseEvent *event) {
  if (panning_) {
    panning_ = false;
    viewport()->unsetCursor();
    event->accept();
    return;
  }

  QGraphicsView::mouseReleaseEvent(event);
}
