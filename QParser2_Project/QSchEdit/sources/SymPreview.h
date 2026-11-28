#pragma once

#include <QGraphicsView>
#include <QPointer>
#include <QRectF>

#include <ItemTree.h>

// The lower half of the Symbols & IP browser: one symbol, on its own.
//
// A QGraphicsView rather than a rendered image, so the symbol can be
// zoomed and panned exactly as the schematic is -- and so it is drawn
// by the SAME item classes, which means it cannot drift out of step
// with how the symbol will actually look once placed.
// Deliberately has NO Qt meta-object macro: the class declares no
// signals, no slots and no translated strings, so it needs none -- and
// without it the header does not have to be registered for moc in the
// .vcxproj, a step whose only symptom when missed is three unresolved
// externals at link time.
//
// If it ever needs a signal, add the macro AND the header to the
// project in the same breath.
//
// (The macro name is spelled out nowhere above on purpose: Qt's build
// integration decides what to moc by scanning header text, so even a
// mention in a comment can make it try.)
class QAction;

class SymPreview : public QGraphicsView {
public:
  explicit SymPreview(QWidget *parent = nullptr);

  // Shows a copy of the given component subtree, replacing whatever was
  // shown before. A null node clears the view.
  void showComponent(const NodePtr &component);

  void clearPreview();

  // The View menu's zoom commands, for when the mouse is over the
  // preview (MainWin routes them here). In and out step as the wheel
  // does, about the point under the mouse, within the same zoom-out
  // limit; to-fit returns to the initial fit and lets a resize refit
  // again.
  void zoomIn();
  void zoomOut();
  void zoomToFit();

  // The window's Zoom to Fit / In / Out commands, for the right-click
  // menu: it shows their names and their CURRENT shortcuts (read each
  // time it opens, so the Shortcuts dialog's changes show), but acts on
  // the preview itself.
  void setZoomActions(QAction *fit, QAction *in, QAction *out);

  // The wheel zooms the other way, as in the schematic -- Prefs::
  // reverseMouseWheel(), set once at startup.
  static inline bool reverseWheel = false;

protected:
  void wheelEvent(QWheelEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void drawBackground(QPainter *painter, const QRectF &rect) override;
  void contextMenuEvent(QContextMenuEvent *event) override;

private:
  void   zoomToContent();
  double currentScale() const;

  // One zoom step, in or out -- the wheel's and zoomIn()/zoomOut()'s.
  void zoomStep(bool in);

  // One step about a given viewport point -- the right-click menu's,
  // about where the menu was opened (the mouse is on the menu by then,
  // so the usual under-the-mouse anchor would not do).
  void zoomStepAt(bool in, const QPoint &viewPos);

  // The tree behind what is displayed. Held because the scene items
  // reference its nodes.
  ItemTree tree_;

  bool   panning_ = false;
  QPoint panOrigin_;

  // The rect the content was fitted to, and the scale that fit
  // produced.
  //
  // Kept because the fit has to be REDONE on resize: the panel is laid
  // out after the preview is built, so the first fit happens against a
  // size the widget does not end up having, and the symbol would sit
  // wrongly scaled until something else forced a refit.
  QRectF fitRect_;
  double fitScale_ = 0.0;

  // Set once the user zooms or pans. A resize then leaves their view
  // alone rather than yanking it back to the fit.
  bool userAdjusted_ = false;

  QPointer<QAction> fitAct_;
  QPointer<QAction> inAct_;
  QPointer<QAction> outAct_;
};
