#include <SchItemBase.h>
#include <SchItemComp.h>
#include <SchItemJunction.h>
#include <SchItemText.h>
#include <SchTreeBuilder.h>
#include <SelHiLiteItem.h>

#include "SchView.h"
#include "InputPrefs.h"
#include "SchClpbrd.h"
#include "SchEditAnchor.h"
#include "SchEditGuide.h"
#include "SchEditHandle.h"

#include <QCursor>
#include <QDebug>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QFocusEvent>
#include <QGraphicsScene>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QTimer>
#include <QToolTip>
#include <QUndoStack>
#include <QUrl>

#include <ContextHelp.h>

#include <QApplication>
#include <QGuiApplication>
#include <QScrollBar>

#include <RenderStyle.h>
#include <SchScene.h>
#include <SchTextLayout.h>

#include "SchProbe.h"

#include <algorithm>
#include <cmath>

#include <SchRecordRules.h>

#include "SchOmittedDlg.h"
#include "SymFolders.h"
#include "SymOriginAxes.h"

// SchRender names used in this file.
using sch::render::SchItemBase;
using sch::render::SchItemJunction;
namespace SchTreeBuilder = sch::render::SchTreeBuilder;

SchView::SchView(DocType docType, const Prefs *prefs, QWidget *parent)
    : SchViewBase(parent), docType_(docType), prefs(prefs),
      undoStack_(new QUndoStack(this)), interact(this, prefs, undoStack_),
      controller(this, interact) {
  interact.setController(&controller);
  interact.setSymbolDocument(docType == DocType::Sym);

  // F1 on the canvas: Editing Schematics, or Editing Symbols (MainWin::
  // helpPage()).
  setProperty(sch::app::kHelpIdProperty,
              docType == DocType::Sym ? QStringLiteral("symbol.canvas")
                                      : QStringLiteral("schematic.canvas"));

  // A symbol's hidden parts are drawn, faded -- see SchScene.
  if (sch::render::SchScene *sc = schScene())
    sc->setSymbolDocument(docType == DocType::Sym);

  // The canvas, the Y-flip, the scene, the background, the update mode
  // and the deferred first fit are SchViewBase's.

  // Display options painting needs but cannot reach the Prefs object
  // for. Set here because this is where the view and the preferences
  // first meet.
  //
  // BRACED: the guard used to cover only the first of these, so a null
  // prefs would have crashed on the second.
  if (prefs != nullptr) {
    SchItemBase::setShowResistorOrient(prefs->showResistorOrient());
    SchItemBase::setDoNotStuffColor(prefs->doNotStuffColor());
    SchItemBase::setJumperWidthPx(prefs->jumperWidthPx());
    SchItemJunction::setRadiusLineWidths(prefs->junctionLineWidths());
  }

  // Symbols can be dragged in from the browser.
  setAcceptDrops(true);

  // The pointer guard -- see SchView.h.
  edgePanTimer = new QTimer(this);
  edgePanTimer->setInterval(16);
  connect(edgePanTimer, &QTimer::timeout, this, &SchView::edgePanStep);
  connect(qApp, &QGuiApplication::applicationStateChanged, this,
          &SchView::onAppStateChanged);

  // Selecting a wire shows handles on its endpoints; deselecting takes
  // them away. Driven from the scene rather than from the interaction
  // class, which isn't a QObject and has no signals of its own.
  //
  // Disconnected again in the destructor -- see the note there.
  connect(scene(), &QGraphicsScene::selectionChanged, this, [this]() {
    interact.updtSelHandles();
    interact.selectionTouched();
  });

  // Undo and redo move elements without touching the selection, so the
  // handles on a selected wire have to be repositioned from here too --
  // otherwise they stay at the pre-undo location until the wire is
  // deselected.
  //
  // The whole scene repaints as well: a bus TAP's appearance depends on
  // what its ends touch, so an edit to a wire or label elsewhere can
  // change how a tap -- which itself did not change -- must be drawn.
  //
  // Connected BEFORE any other subscriber (MainWin's come later), so the
  // connectivity model is already out of date when they ask for it.
  connect(undoStack_, &QUndoStack::indexChanged, this, [this](int index) {
    invalidateNetModel();

    // An UNDO or REDO steps over commands already there: the stack holds
    // as many, and its last is the one it was. A new command becomes the
    // last (compared only, never dereferenced). The same index, stepped:
    // the top command took in another (a merge).
    const int           count = undoStack_->count();
    const QUndoCommand *last =
        (count > 0) ? undoStack_->command(count - 1) : nullptr;
    const bool stepped = (count == lastUndoCount_ && last == lastUndoCmd_);
    const int  from    = lastUndoIndex_;
    lastUndoCount_     = count;
    lastUndoCmd_       = last;
    lastUndoIndex_     = index;

    // The selection that goes with each step -- see SchViewInteract's
    // selectionTouched().
    const QUndoCommand *top =
        (index > 0) ? undoStack_->command(index - 1) : nullptr;
    if (!stepped) {
      QSet<const QUndoCommand *> live;
      for (int i = 0; i < count; ++i) live.insert(undoStack_->command(i));
      interact.commandPushed(top, live);
      interact.updtSelHandles();
    } else if (index == from) {
      interact.commandMerged(top);
      interact.updtSelHandles();
    } else if (index < from) {
      // Undone: what came before the command now first undone.
      interact.undoStepped(undoStack_->command(index), false);
    } else {
      // Redone: what the last command redone left.
      interact.undoStepped(top, true);
    }
    interact.updtNetHighlight();
    if (scene() != nullptr) scene()->update();
  });

  // SchViewInteract isn't a QObject and deliberately knows nothing
  // about this class, so it reports edit-state changes through a
  // callback that this turns into an ordinary signal.
  interact.setEditStateChangedCb([this]() {
    interact.selectionTouched();
    emit editStateChanged();
  });
}

sch::render::ViewOptions SchView::viewOptions() const {
  sch::render::ViewOptions opts;

  // No Prefs: no grid, and the default zoom limits and width -- as
  // before the view was shared.
  if (prefs == nullptr) {
    opts.gridVisible = false;
    return opts;
  }

  opts.gridVisible         = prefs->gridVisible();
  opts.gridMinDevicePixels = prefs->gridMinDevicePixels();
  opts.minZoomScale        = prefs->minZoomScale();
  opts.maxZoomScale        = prefs->maxZoomScale();
  opts.newViewWidth        = prefs->newSchViewWidth();
  opts.reverseWheel        = prefs->reverseMouseWheel();
  opts.wheelScrolls        = prefs->wheelScrolls();
  opts.shiftWheelPans      = prefs->shiftWheelPans();
  opts.zoomStepPercent     = prefs->zoomStepPercent();
  opts.zoomAtPointer       = prefs->zoomAtPointer();
  return opts;
}

namespace {

// Whether a drag carries something this view can place.
bool hasSchematicPayload(const QMimeData *mime) {
  return (mime != nullptr) &&
         mime->hasFormat(QString::fromLatin1(SchClpbrd::mimeType()));
}

} // namespace

bool SchView::isUntitledUnused() const {
  return filePath_.isEmpty() && undoStack_->isClean() &&
         undoStack_->count() == 0;
}

SchView::FileDrop SchView::classifyFileDrop(const QMimeData *mime,
                                            QStringList     &paths) const {
  paths.clear();
  if (mime == nullptr || !mime->hasUrls()) return FileDrop::None;

  int schCount   = 0;
  int symCount   = 0;
  int otherCount = 0;

  for (const QUrl &url : mime->urls()) {
    if (!url.isLocalFile()) return FileDrop::Refused;

    const QString   path = url.toLocalFile();
    const QFileInfo info(path);
    if (!info.isFile()) return FileDrop::Refused; // a folder, or gone

    // Case-insensitive, as the Windows file system is.
    const QString suffix = info.suffix();
    if (suffix.compare(QLatin1String("qsch"), Qt::CaseInsensitive) == 0)
      ++schCount;
    else if (suffix.compare(QLatin1String("qsym"), Qt::CaseInsensitive) == 0)
      ++symCount;
    else ++otherCount;

    paths.append(path);
  }

  if (paths.isEmpty() || interact.isBusy()) return FileDrop::Refused;

  // Other files: Pictures or model text, by their contents, read now so
  // the cursor says at once whether the drop is taken
  // (SchClpbrd::filesUse()).  Not mixed with documents, which are
  // opened.
  if (otherCount > 0) {
    if (schCount + symCount > 0) return FileDrop::Refused;
    return (SchClpbrd::filesUse(paths) == SchClpbrd::FilesUse::None)
               ? FileDrop::Refused
               : FileDrop::Content;
  }

  // One symbol onto a schematic: placed. Anything else: opened.
  if (schCount == 0 && symCount == 1 && docType_ == DocType::Sch)
    return FileDrop::PlaceSymbol;
  return FileDrop::Open;
}

bool SchView::beginSymbolFileDrop(const QString &path, const QPoint &viewPos) {
  QString       error;
  const NodePtr compNode =
      SymFolders::componentFromFile(path, error, fileDropOmitted_);
  if (compNode == nullptr) {
    qWarning().noquote()
        << QStringLiteral("Dropped symbol refused: %1").arg(error);
    return false;
  }

  // The browser's own path: the component is cloned, built and floated.
  if (!interact.placeComponent(compNode)) {
    qWarning().noquote()
        << QStringLiteral("Dropped symbol refused: nothing to place from %1")
               .arg(QDir::toNativeSeparators(path));
    return false;
  }

  interact.updtPlacement(mapToScene(viewPos));
  return true;
}

namespace {

// Marks the connectivity model out of date when an input handler
// returns, however it returns. A gesture changes records directly --
// a drag moves them on every mouse move -- long before anything reaches
// the undo stack, so every handled event counts as a possible change.
// Cheap: the model is only rebuilt when next asked for.
class NetModelTouch {
public:
  explicit NetModelTouch(SchView *owner) : view(owner) {}
  ~NetModelTouch() { view->invalidateNetModel(); }

  NetModelTouch(const NetModelTouch &)            = delete;
  NetModelTouch &operator=(const NetModelTouch &) = delete;

protected:
  SchView *view;
};

} // namespace

void SchView::drawBackground(QPainter *painter, const QRectF &rect) {
  sch::render::SchViewBase::drawBackground(painter, rect);
  if (docType_ == DocType::Sym) symorigin::draw(painter, rect);
}

void SchView::renderUnderlay(QPainter *painter, const QRectF &sceneRect) const {
  if (docType_ == DocType::Sym) symorigin::draw(painter, sceneRect);
}

QRectF SchView::underlayExtent() const {
  return (docType_ == DocType::Sym) ? symorigin::extent() : QRectF();
}

void SchView::drawForeground(QPainter *painter, const QRectF &rect) {
  QGraphicsView::drawForeground(painter, rect);

  const sch::render::SchScene *schScene =
      dynamic_cast<const sch::render::SchScene *>(scene());
  if (schScene == nullptr || !schScene->textAnchorsMarked()) return;

  // The same mark as in output (SchItemText::paintAnchorMark()): scaled
  // with zoom, never below a few pixels.
  const double scale = std::abs(transform().m11());
  if (scale <= 0.0) return;
  const double radius = sch::render::SchItemText::anchorMarkRadius(scale);

  // Only what is in the exposed area -- with the mark's own reach.
  const QRectF area = rect.adjusted(-radius, -radius, radius, radius);
  for (QGraphicsItem *item : scene()->items(area)) {
    const sch::render::SchItemText *text =
        dynamic_cast<const sch::render::SchItemText *>(item);
    if (text == nullptr || !text->anchorMarked()) continue;

    sch::render::SchItemText::paintAnchorMark(
        painter, text->mapToScene(text->anchorPoint()));
  }
}

void SchView::treeChanged() { interact.setTreeRootNode(tree_.root()); }

void SchView::dragEnterEvent(QDragEnterEvent *event) {
  const NetModelTouch touch(this);

  // Nothing is dropped while colors are being picked.
  if (controller.colorPicking()) {
    event->ignore();
    return;
  }

  // Decided once, here: Qt sends move and drop events only for a drag
  // whose enter was accepted.
  fileDrop_ = classifyFileDrop(event->mimeData(), fileDropPaths_);
  fileDropOmitted_.clear();

  if (fileDrop_ == FileDrop::PlaceSymbol &&
      !beginSymbolFileDrop(fileDropPaths_.first(), event->position().toPoint()))
    fileDrop_ = FileDrop::Refused;

  if (fileDrop_ == FileDrop::Refused) {
    event->ignore();
    return;
  }

  if (fileDrop_ != FileDrop::None) {
    event->acceptProposedAction();
    return;
  }

  if (!hasSchematicPayload(event->mimeData())) {
    QGraphicsView::dragEnterEvent(event);
    return;
  }

  // Not into the middle of something else.
  if (interact.isBusy()) {
    event->ignore();
    return;
  }

  const ItemTree tree = SchClpbrd::treeFromPayload(
      event->mimeData()->data(QString::fromLatin1(SchClpbrd::mimeType())));

  // A drag cannot stop for a dialog. Library symbols were already
  // checked when they loaded, so anything omitted here is about the
  // DESTINATION -- a component dragged into a symbol -- and the drag is
  // refused outright: the no-entry cursor is the answer (SchRecordRules).
  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          tree.root(), docType_ == DocType::Sym
                           ? sch::core::recordrules::Dest::Symbol
                           : sch::core::recordrules::Dest::Schematic);
  if (!omitted.isEmpty()) {
    event->ignore();
    return;
  }

  const QList<QGraphicsItem *> items = SchTreeBuilder::buildTopLevelItems(tree);
  if (items.isEmpty()) {
    QGraphicsView::dragEnterEvent(event);
    return;
  }

  // The symbol appears under the cursor the moment the drag crosses
  // into the view, and follows it from there -- the ordinary placement
  // gesture, so it snaps and previews exactly as a hotkey insertion
  // does.
  // A schematic snippet from the browser keeps its free designators.
  interact.beginPlacement(
      items, event->mimeData()->hasFormat(
                 QString::fromLatin1(SchClpbrd::snippetMimeType())));
  interact.updtPlacement(mapToScene(event->position().toPoint()));

  event->acceptProposedAction();
}

void SchView::dragMoveEvent(QDragMoveEvent *event) {
  const NetModelTouch touch(this);

  if (fileDrop_ == FileDrop::Open || fileDrop_ == FileDrop::Content) {
    event->acceptProposedAction();
    return;
  }

  if (fileDrop_ != FileDrop::PlaceSymbol &&
      !hasSchematicPayload(event->mimeData())) {
    QGraphicsView::dragMoveEvent(event);
    return;
  }

  // Qt sends dragMove instead of mouseMove during a drag, so the
  // placement has to be driven from here.
  interact.updtPlacement(mapToScene(event->position().toPoint()));
  event->acceptProposedAction();
}

void SchView::dragLeaveEvent(QDragLeaveEvent *event) {
  const NetModelTouch touch(this);

  // Left the view without dropping: the symbol goes with it rather than
  // being left stranded on the schematic. (Only a drag this view
  // accepted gets here, so any placement is the drag's own.)
  interact.cancelPlacement();

  fileDrop_ = FileDrop::None;
  fileDropPaths_.clear();
  fileDropOmitted_.clear();

  QGraphicsView::dragLeaveEvent(event);
}

void SchView::dropEvent(QDropEvent *event) {
  const NetModelTouch touch(this);

  const FileDrop                               kind    = fileDrop_;
  const QStringList                            paths   = fileDropPaths_;
  const QList<sch::core::recordrules::Omitted> omitted = fileDropOmitted_;
  fileDrop_                                            = FileDrop::None;
  fileDropPaths_.clear();
  fileDropOmitted_.clear();

  if (kind == FileDrop::Open) {
    event->acceptProposedAction();
    emit filesDropped(paths);
    return;
  }

  if (kind == FileDrop::Content) {
    event->acceptProposedAction();
    setFocus();
    emit contentDropped(paths);
    return;
  }

  if (kind != FileDrop::PlaceSymbol &&
      !hasSchematicPayload(event->mimeData())) {
    QGraphicsView::dropEvent(event);
    return;
  }

  interact.updtPlacement(mapToScene(event->position().toPoint()));
  interact.finishPlacement();

  // The view takes focus so the dropped symbol can be rotated, moved or
  // deleted straight away without clicking first.
  setFocus();

  event->acceptProposedAction();

  // Records the dropped .qsym's symbol may not hold were left out. Told
  // AFTER the drop has finished: a dialog cannot interrupt a drag.
  if (!omitted.isEmpty()) {
    const QString fileName = QFileInfo(paths.value(0)).fileName();
    sch::core::recordrules::log(fileName, omitted);
    QTimer::singleShot(0, this, [this, fileName, omitted]() {
      SchOmittedDlg::warn(
          this, tr("Records Omitted"),
          tr("%1 contains records a symbol may not hold. They were "
             "left out of the placed component:")
              .arg(fileName),
          omitted, tr("The file itself is unchanged."));
    });
  }
}

SchView::~SchView() {
  // CONFIRMED crash on application exit: this destructor's BODY runs
  // first, destroying the SchViewInteract member -- and only afterwards
  // does ~QGraphicsView tear down the scene. Deleting the scene removes
  // its items, and removing a SELECTED item makes the scene emit
  // selectionChanged, which reached the lambda above and called into
  // the interaction object that had just been destroyed. Access
  // violation reading 0xFFFFFFFFFFFFFFFF, deep inside
  // QGraphicsScene::clear().
  //
  // Disconnecting here closes that window, while `this` is still fully
  // a SchView. Exactly the hazard MainWin's destructor already guards
  // against for its own per-tab connections -- the same trap one level
  // down, and worth recognizing as a pattern: any signal from an object
  // this one OWNS, connected back to this one, needs disconnecting
  // before the owner starts tearing down.
  if (QGraphicsScene *sc = scene()) sc->disconnect(this);

  // The undo stack, from EVERY receiver -- not just from this view.
  //
  // CONFIRMED crash on closing a tab: the stack is a child QObject, so
  // ~QWidget deletes it while tearing this view down, and
  // ~QUndoStack calls clear(), which emits indexChanged(). Subscribers
  // then ran against a half-destroyed SchView -- MainWin's per-tab
  // lambda dereferenced view->tree() and took an access violation deep
  // in TreeNode's destructor.
  //
  // MainWin's own destructor already disconnects these, but only for
  // application exit: its connections use MainWin as the context
  // object, and MainWin is perfectly alive during a tab close, so
  // nothing there fires. The object being destroyed is this one, so
  // this is where the disconnect belongs.
  //
  // disconnect() with no arguments, because the subscribers are not all
  // ours to name -- anything that connected to this view's stack must
  // stop hearing from it once the view is going away.
  if (undoStack_ != nullptr) undoStack_->disconnect();
}

// The mouse and wheel handlers below pass what the interaction code does
// not take straight to QGraphicsView, SKIPPING SchViewBase's: its
// middle-drag pan is the viewer's, and here the interaction code pans
// (it has to restore a tool's cursor afterwards).
void SchView::setColorPickCb(std::function<void(const QPointF &)> pick) {
  if (pick) hideProbeTip();
  controller.setColorPick(std::move(pick));
}

void SchView::mousePressEvent(QMouseEvent *event) {
  const NetModelTouch touch(this);

  // Before the gesture starts, so a pan beginning at the current zoom
  // always has somewhere to go.
  ensurePanRoom();

  // A plain click may probe -- decided, and what it would probe taken,
  // BEFORE the press is handled: it may start a drag, or change what is
  // selected.
  probeArmed   = false;
  probePressed = QStringList();
  if (probeClickCb && event->button() == Qt::LeftButton &&
      event->modifiers() == Qt::NoModifier && probeIdle()) {
    probePressed  = probeCandidatesAt(event->pos());
    probePressPos = event->pos();
    probeArmed    = !probePressed.isEmpty();
  }

  hideProbeTip();

  // A new press: whatever release was owed went elsewhere.
  swallowUntilRelease = false;

  if (controller.mousePress(event)) return;
  QGraphicsView::mousePressEvent(event);
}

void SchView::mouseMoveEvent(QMouseEvent *event) {
  const NetModelTouch touch(this);

  // What was canceled on losing focus stays canceled while its button is
  // still down.
  if (swallowUntilRelease) {
    if (event->buttons() != Qt::NoButton) return;
    swallowUntilRelease = false;
  }

  emit cursorPosChanged(mapToScene(event->pos()));
  updtHoverWarning(mapToScene(event->pos()), true);
  updtHoverInfo(mapToScene(event->pos()), true, event->buttons());

  // Also during the drag: a long pan can reach the edge of the room
  // reserved at press time.
  ensurePanRoom();

  // Kept inside the visible area while something follows the pointer.
  bool handled = false;
  if (guarding()) {
    const QPoint pos = guardedPos(event->pos());
    QMouseEvent  guarded(event->type(), QPointF(pos),
                         QPointF(viewport()->mapToGlobal(pos)), event->button(),
                         event->buttons(), event->modifiers(),
                         event->pointingDevice());
    handled = controller.mouseMove(&guarded);
  } else {
    handled = controller.mouseMove(event);
  }

  updtEdgePan();

  // No operating-point tips while picking colors.
  if (event->buttons() == Qt::NoButton && !controller.colorPicking())
    probeMoved(event->pos(), event->globalPosition().toPoint());

  if (handled) return;
  QGraphicsView::mouseMoveEvent(event);
}

void SchView::mouseReleaseEvent(QMouseEvent *event) {
  const NetModelTouch touch(this);

  // The release of a gesture canceled on losing focus.
  if (swallowUntilRelease) {
    swallowUntilRelease = false;
    probeArmed          = false;
    return;
  }

  // Released outside the view: the gesture finishes where it is shown.
  bool handled = false;
  if (guarding()) {
    const QPoint pos = guardedPos(event->pos());
    QMouseEvent  guarded(event->type(), QPointF(pos),
                         QPointF(viewport()->mapToGlobal(pos)), event->button(),
                         event->buttons(), event->modifiers(),
                         event->pointingDevice());
    handled = controller.mouseRelease(&guarded);
  } else {
    handled = controller.mouseRelease(event);
  }

  updtEdgePan();

  // A plain click -- pressed and released in place -- probes, once the
  // click has selected what it selects.
  if (probeArmed && event->button() == Qt::LeftButton) {
    probeArmed = false;

    const bool inPlace = (event->pos() - probePressPos).manhattanLength() <
                         QApplication::startDragDistance();
    if (inPlace && probeClickCb) probeClickCb(probePressed);
  }

  if (handled) return;
  QGraphicsView::mouseReleaseEvent(event);
}

void SchView::updtHoverWarning(const QPointF &scenePos, bool inside) {
  QString warning;

  // The bounding-rect query uses the scene's index, so this costs little
  // per move. The first component found, its children counting as it.
  if (inside && scene() != nullptr)
    for (QGraphicsItem *item :
         scene()->items(scenePos, Qt::IntersectsItemBoundingRect)) {
      for (QGraphicsItem *up = item; up != nullptr; up = up->parentItem()) {
        const sch::render::SchItemComp *comp =
            dynamic_cast<const sch::render::SchItemComp *>(up);
        if (comp == nullptr) continue;
        warning = comp->lookupWarning();
        break;
      }
      if (!warning.isEmpty()) break;
    }

  if (warning == hoverWarning) return;
  hoverWarning = warning;
  emit hoverWarningChanged(warning);
}

void SchView::updtHoverInfo(const QPointF &scenePos, bool inside,
                            Qt::MouseButtons buttons) {
  QString info;

  // Only while nothing else is going on: During a drag or a placement
  // the item under the pointer is usually the one being moved.
  const bool idle = inside && scene() != nullptr && buttons == Qt::NoButton &&
                    !interact.isBusy() &&
                    interact.currTool() == SchTool::None &&
                    !controller.colorPicking();

  if (idle) {
    // A pin is "under" the pointer within a few pixels of its connection
    // point, at any zoom -- as for probing.
    constexpr double kPinPx = 6.0;
    const double     scale  = std::abs(transform().m11());
    const double     tol    = (scale > 0.0) ? kPinPx / scale : kPinPx;

    info = SchProbe::describeAt(interact.elementsAt(scenePos), scenePos, tol);
  }

  if (info == hoverInfo) return;
  hoverInfo = info;
  emit hoverInfoChanged(info);
}

void SchView::leaveEvent(QEvent *event) {
  hideProbeTip();
  updtHoverWarning(QPointF(), false);
  updtHoverInfo(QPointF(), false, Qt::NoButton);

  // Gone to a panel or the toolbar: what follows the pointer waits just
  // inside the edge, rather than wherever the last move left it.
  refollowPointer();
  updtEdgePan();

  SchViewBase::leaveEvent(event);
}

namespace {

// The edge pan's speed for a pointer `distance` pixels from an edge: none
// outside the band, then from a tenth of `maxSpeed` at the band's inner
// side to all of it at the edge -- slow enough to stop where wanted.
double edgePanSpeed(int distance, double band, double maxSpeed) {
  if (distance >= band) return 0.0;
  const double depth = (band - distance) / band;
  return maxSpeed * (0.1 + 0.9 * depth);
}

} // namespace

bool SchView::guarding() const {
  return !controller.colorPicking() && interact.followsPointer();
}

QPoint SchView::guardedPos(const QPoint &viewPos) const {
  // A couple of pixels in, so what waits at the edge is still seen.
  constexpr int kInset = 2;
  const QRect   inside =
      viewport()->rect().adjusted(kInset, kInset, -kInset, -kInset);
  if (inside.isEmpty()) return viewPos;

  return QPoint(std::clamp(viewPos.x(), inside.left(), inside.right()),
                std::clamp(viewPos.y(), inside.top(), inside.bottom()));
}

QPointF SchView::edgePanVelocity() const {
  const QRect  port = viewport()->rect();
  const QPoint pos  = viewport()->mapFromGlobal(QCursor::pos());

  // Outside the view, panning stops: the pointer has gone to something
  // else -- a panel, the toolbar -- and the view must not run away.
  if (!port.contains(pos)) return QPointF();

  const double band =
      (prefs != nullptr) ? prefs->edgePanBand() : Prefs::kDefaultEdgePanBand;
  const double maxSpeed =
      (prefs != nullptr) ? prefs->edgePanSpeed() : Prefs::kDefaultEdgePanSpeed;

  const double left   = edgePanSpeed(pos.x() - port.left(), band, maxSpeed);
  const double right  = edgePanSpeed(port.right() - pos.x(), band, maxSpeed);
  const double top    = edgePanSpeed(pos.y() - port.top(), band, maxSpeed);
  const double bottom = edgePanSpeed(port.bottom() - pos.y(), band, maxSpeed);

  return QPointF(right - left, bottom - top);
}

void SchView::updtEdgePan() {
  if (edgePanTimer == nullptr) return;

  const bool wanted =
      guarding() && !interact.panning() &&
      QGuiApplication::applicationState() == Qt::ApplicationActive &&
      !edgePanVelocity().isNull();

  if (wanted == edgePanTimer->isActive()) return;

  if (wanted) {
    edgePanCarry = QPointF();
    edgePanClock.start();
    edgePanTimer->start();
    return;
  }

  edgePanTimer->stop();
}

void SchView::edgePanStep() {
  const QPointF velocity = edgePanVelocity();
  if (!guarding() || interact.panning() || velocity.isNull()) {
    edgePanTimer->stop();
    return;
  }

  // Time-based, so a late tick pans no faster; a long stall (a busy
  // repaint) is capped rather than made up in one jump.
  const double seconds = std::min<qint64>(edgePanClock.restart(), 100) / 1000.0;
  edgePanCarry += velocity * seconds;

  const int dx = static_cast<int>(edgePanCarry.x());
  const int dy = static_cast<int>(edgePanCarry.y());
  if (dx == 0 && dy == 0) return;
  edgePanCarry -= QPointF(dx, dy);

  ensurePanRoom();
  horizontalScrollBar()->setValue(horizontalScrollBar()->value() + dx);
  verticalScrollBar()->setValue(verticalScrollBar()->value() + dy);

  // The drawing moved under the pointer: what follows it catches up.
  refollowPointer();
}

void SchView::refollowPointer() {
  if (!guarding()) return;

  const QPoint global = QCursor::pos();
  QMouseEvent  move(QEvent::MouseMove,
                    QPointF(viewport()->mapFromGlobal(global)), QPointF(global),
                    Qt::NoButton, QGuiApplication::mouseButtons(),
                    QGuiApplication::keyboardModifiers());
  mouseMoveEvent(&move);
}

void SchView::onAppStateChanged(Qt::ApplicationState state) {
  if (state == Qt::ApplicationActive) return;

  if (edgePanTimer != nullptr) edgePanTimer->stop();

  // A button still down belongs to what is canceled here: its release,
  // and moves until then, are not acted on.
  const bool held = interact.gestureActive() ||
                    QGuiApplication::mouseButtons() != Qt::NoButton;

  const NetModelTouch touch(this);
  interact.cancelForFocusLoss();

  if (held) swallowUntilRelease = true;
  probeArmed = false;
  viewport()->update();
}

void SchView::resetProbeTip() { hideProbeTip(); }

void SchView::hideProbeTip() {
  if (probeRestTimer != nullptr) probeRestTimer->stop();
  if (probeTipLbl != nullptr) probeTipLbl->hide();
}

bool SchView::probeIdle() const {
  return docType_ == DocType::Sch && !interact.isBusy() &&
         interact.currTool() == SchTool::None && !controller.colorPicking();
}

QStringList SchView::probeCandidatesAt(const QPoint &viewPos) const {
  if (scene() == nullptr) return {};

  // A pin is "under" the cursor within a few pixels of its connection
  // point, at any zoom.
  constexpr double kPinPx = 6.0;
  const double     scale  = std::abs(transform().m11());
  const double     tol    = (scale > 0.0) ? kPinPx / scale : kPinPx;

  const QPointF at = mapToScene(viewPos);
  return SchProbe::candidatesAt(interact.elementsAt(at), at, tol);
}

void SchView::probeMoved(const QPoint &viewPos, const QPoint &globalPos) {
  if (!probeHoverCb) return;

  const int tolerance = static_cast<int>(
      std::lround(prefs != nullptr ? prefs->probeTipMovePixels()
                                   : Prefs::kDefaultProbeTipMovePixels));

  // A tooltip showing stays put through a small drift -- a hand on the
  // mouse is never quite still.
  if (probeTipLbl != nullptr && probeTipLbl->isVisible()) {
    if ((globalPos - probeTipAt).manhattanLength() <= tolerance) return;
    probeTipLbl->hide();
  }

  // Otherwise: wait for the cursor to rest.
  if (probeRestTimer == nullptr) {
    probeRestTimer = new QTimer(this);
    probeRestTimer->setSingleShot(true);
    connect(probeRestTimer, &QTimer::timeout, this,
            [this]() { showProbeTip(); });
  }

  const double delay = (prefs != nullptr) ? prefs->probeTipDelayMs()
                                          : Prefs::kDefaultProbeTipDelayMs;

  probeRestPos = viewPos;
  probeRestTimer->start(static_cast<int>(std::lround(delay)));
}

void SchView::showProbeTip() {
  if (!probeHoverCb || !probeIdle()) return;
  if (!viewport()->underMouse()) return;
  if (QApplication::mouseButtons() != Qt::NoButton) return;

  const QStringList candidates = probeCandidatesAt(probeRestPos);
  if (candidates.isEmpty()) return;

  const QString text = probeHoverCb(candidates);
  if (text.isEmpty()) return;

  if (probeTipLbl == nullptr) {
    // A window of its own rather than QToolTip: QToolTip hides itself on
    // a timer, and QGraphicsView hides it again whenever the cursor
    // rests over an item with no tooltip of its own.
    probeTipLbl = new QLabel(this, Qt::ToolTip | Qt::FramelessWindowHint);
    probeTipLbl->setAttribute(Qt::WA_ShowWithoutActivating);
    probeTipLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
    probeTipLbl->setForegroundRole(QPalette::WindowText);
    probeTipLbl->setBackgroundRole(QPalette::Window);
    probeTipLbl->setAutoFillBackground(true);
    probeTipLbl->setFrameStyle(QFrame::Box | QFrame::Plain);
  }

  // As a net label is drawn: QSpice's net-label color on the sheet's
  // background, unless the settings name others.
  const sch::render::RenderStyle &style = sch::render::RenderStyle::current();

  QColor textColor(prefs != nullptr ? prefs->probeTipTextColor() : QString());
  if (!textColor.isValid()) textColor = style.netLabelText;

  QColor backColor(prefs != nullptr ? prefs->probeTipBackColor() : QString());
  if (!backColor.isValid()) backColor = style.background;

  QPalette palette = probeTipLbl->palette();
  palette.setColor(QPalette::WindowText, textColor);
  palette.setColor(QPalette::Window, backColor);
  probeTipLbl->setPalette(palette);

  // The size of a default net label (fontSize 1) at the current zoom, so
  // the value reads like the labels around it -- never so small it
  // cannot be read, nor larger than Prefs::probeTipMaxPoints().
  const double scale = (prefs != nullptr) ? prefs->probeTipFontScale()
                                          : Prefs::kDefaultProbeTipFontScale;
  const double maxPt = (prefs != nullptr) ? prefs->probeTipMaxPoints()
                                          : Prefs::kDefaultProbeTipMaxPoints;

  constexpr double kMinPx = 9.0;
  const double     maxPx  = std::max(kMinPx, maxPt * logicalDpiY() / 72.0);

  const double zoom = std::abs(transform().m11());
  const double px =
      std::clamp(sch::render::fontPixelSize(1.0) * zoom * scale, kMinPx, maxPx);

  QFont font = sch::render::schematicFontFamily();
  font.setPixelSize(static_cast<int>(std::lround(px)));
  probeTipLbl->setFont(font);
  probeTipLbl->setMargin(std::max(2, static_cast<int>(std::lround(px / 5.0))));

  probeTipLbl->setText(text);
  probeTipLbl->adjustSize();

  // Below and to the right of the cursor, as a tooltip sits.
  probeTipAt = QCursor::pos();
  probeTipLbl->move(probeTipAt + QPoint(12, 18));
  probeTipLbl->show();
  probeTipLbl->raise();
}

void SchView::mouseDoubleClickEvent(QMouseEvent *event) {
  const NetModelTouch touch(this);

  if (controller.mouseDoubleClick(event)) return;
  QGraphicsView::mouseDoubleClickEvent(event);
}

void SchView::focusOutEvent(QFocusEvent *event) {
  const NetModelTouch touch(this);

  // Popups and window deactivation are deliberately excluded: opening a
  // menu or alt-tabbing away isn't the user leaving the edit, and
  // committing there would end a session they expect to come back to.
  const Qt::FocusReason reason = event->reason();
  if (reason != Qt::PopupFocusReason && reason != Qt::ActiveWindowFocusReason)
    interact.endLiveEdit(/*commitText=*/true);

  QGraphicsView::focusOutEvent(event);
}

void SchView::keyPressEvent(QKeyEvent *event) {
  const NetModelTouch touch(this);

  // Color picking: the scrolling keys come back unhandled and scroll.
  if (controller.keyPress(event)) return;
  QGraphicsView::keyPressEvent(event);
}

void SchView::wheelEvent(QWheelEvent *event) {
  // A zoom or scroll moves the drawing out from under the tooltip.
  hideProbeTip();

  // The zoom tops up the pan room itself (SchViewBase::zoomBy()). What
  // follows the pointer catches up with wherever the drawing went.
  if (interact.handleWheel(event)) {
    refollowPointer();
    return;
  }
  QGraphicsView::wheelEvent(event);
  refollowPointer();
}

bool SchView::isPrintExcluded(const QGraphicsItem *item) const {
  const QList<QGraphicsItem *> transient = interact.transientItems();

  // The item or any ancestor: edit handles hang from the element being
  // edited, and placement content from its own top-level item.
  for (const QGraphicsItem *at = item; at != nullptr; at = at->parentItem()) {
    if (transient.contains(const_cast<QGraphicsItem *>(at))) return true;
    if (dynamic_cast<const SchEditHandle *>(at) != nullptr ||
        dynamic_cast<const SchEditAnchor *>(at) != nullptr ||
        dynamic_cast<const SchEditGuide *>(at) != nullptr)
      return true;
  }
  return false;
}
