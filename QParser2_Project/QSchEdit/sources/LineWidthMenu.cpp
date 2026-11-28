#include "LineWidthMenu.h"

#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QRegion>
#include <QWidget>
#include <QWidgetAction>

#include <SchPen.h>

namespace {

namespace SchPen = sch::render::SchPen;

constexpr int kRowHeight   = 22; // tall enough for width 7 (8 px) and air
constexpr int kCheckWidth  = 24; // the tick's column
constexpr int kSampleWidth = 96; // the example line's length
constexpr int kRightPad    = 12;
constexpr int kLabelPad    = 4; // line left out either side of a label

// One row: a tick column and the example line, with an optional label
// (the Default row's) centered ON the line, the line left out behind it.
// `value` is what choosing the row reports -- the width in the Width
// menu, the style in the Style menu.
//
// Deliberately has no Qt meta-object macro: no signals, slots or
// translated strings here (the label comes in already translated), so
// the file needs no moc step.
class SampleRow : public QWidget {
public:
  SampleRow(int value, int width, int lineType, bool checked,
            const QString &label, std::function<void(int)> apply,
            QWidget *parent)
      : QWidget(parent), value_(value), width_(width), lineType_(lineType),
        checked_(checked), label_(label), apply_(std::move(apply)) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
  }

  QSize sizeHint() const override {
    return QSize(kCheckWidth + kSampleWidth + kRightPad, kRowHeight);
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter painter(this);

    const bool active = underMouse() || hasFocus();
    if (active) painter.fillRect(rect(), palette().color(QPalette::Highlight));

    const QColor ink =
        palette().color(active ? QPalette::HighlightedText : QPalette::Text);

    // The tick, drawn here: the styles' own menu check mark is drawn as
    // part of a whole menu item, and on its own does not appear in every
    // style.
    if (checked_) {
      painter.setRenderHint(QPainter::Antialiasing, true);
      QPen tickPen(ink, 1.6);
      tickPen.setCapStyle(Qt::RoundCap);
      tickPen.setJoinStyle(Qt::RoundJoin);
      painter.setPen(tickPen);

      const double  cx     = kCheckWidth / 2.0;
      const double  cy     = lineY();
      const QPointF tick[] = {QPointF(cx - 4.5, cy + 0.5),
                              QPointF(cx - 1.5, cy + 3.5),
                              QPointF(cx + 4.5, cy - 3.5)};
      painter.drawPolyline(tick, 3);
    }

    // The example: the schematic's own pen for this width and style, at
    // one schematic unit to the pixel -- so the width rows step 2, 3 ... 8
    // px, and Default shows CADlineWidth + 1, half steps included.
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QPen pen = SchPen::forElement(nullptr, ink, width_,
                                        (lineType_ < 0) ? 0 : lineType_);
    painter.setPen(pen);

    // Round caps (the patterned styles) reach half a pen width past each
    // end, flat ones (solid) stop at it -- so the ends are pulled in by
    // that much, and every row spans exactly the same width.
    const double inset =
        (pen.capStyle() == Qt::RoundCap) ? pen.widthF() / 2.0 : 0.0;

    // The pattern runs on to the right edge and is CUT there, so every
    // row is the same length whatever its pattern: drawn well past the
    // edge, clipped at it. The left end keeps its cap.
    const double left  = kCheckWidth + 2.0;
    const double right = kCheckWidth + kSampleWidth - 2.0;
    const double y     = lineY();

    // A label sits ON the line, centered; the line is left out under it,
    // so the row's own background -- menu or highlight, whatever the
    // style draws -- shows behind the text and the line does not.
    const QFontMetrics metrics = fontMetrics();
    const int textW = label_.isEmpty() ? 0 : metrics.horizontalAdvance(label_);
    const QRectF box((left + right - textW) / 2.0 - kLabelPad,
                     y - metrics.height() / 2.0, textW + 2.0 * kLabelPad,
                     metrics.height());

    QRegion clip(QRectF(left, 0.0, right - left, height()).toAlignedRect());
    if (!label_.isEmpty()) clip -= QRegion(box.toAlignedRect());

    painter.save();
    painter.setClipRegion(clip);
    painter.drawLine(QPointF(left + inset, y),
                     QPointF(right + 20.0 * pen.widthF() + 20.0, y));
    painter.restore();

    if (label_.isEmpty()) return;

    painter.setPen(ink);
    painter.drawText(box, Qt::AlignCenter, label_);
  }

  void enterEvent(QEnterEvent *event) override {
    QWidget::enterEvent(event);
    update();
  }

  void leaveEvent(QEvent *event) override {
    QWidget::leaveEvent(event);
    update();
  }

  void focusInEvent(QFocusEvent *event) override {
    QWidget::focusInEvent(event);
    update();
  }

  void focusOutEvent(QFocusEvent *event) override {
    QWidget::focusOutEvent(event);
    update();
  }

  void mouseReleaseEvent(QMouseEvent *event) override {
    if (event->button() != Qt::LeftButton || !rect().contains(event->pos())) {
      QWidget::mouseReleaseEvent(event);
      return;
    }

    event->accept();
    choose();
  }

  void keyPressEvent(QKeyEvent *event) override {
    const int key = event->key();
    if (key != Qt::Key_Return && key != Qt::Key_Enter && key != Qt::Key_Space) {
      // Up, Down, Escape and the rest go on to the menu.
      QWidget::keyPressEvent(event);
      return;
    }

    event->accept();
    choose();
  }

private:
  // Where the line runs: the row's middle.
  double lineY() const { return height() / 2.0; }

  void choose() {
    // Closed first, as an ordinary entry closes its menus before its
    // command runs: the whole chain, this submenu and every menu above.
    QWidget *w = parentWidget();
    while (QMenu *menu = qobject_cast<QMenu *>(w)) {
      w = menu->parentWidget();
      menu->hide();
    }

    if (apply_) apply_(value_);
  }

  int                      value_;
  int                      width_;
  int                      lineType_;
  bool                     checked_;
  QString                  label_;
  std::function<void(int)> apply_;
};

} // namespace

namespace LineWidthMenu {

void addSamples(QMenu *menu, int currentWidth, int lineType,
                const QString &defaultLabel, std::function<void(int)> apply) {
  if (menu == nullptr) return;

  for (int w = 0; w <= 7; ++w) {
    QWidgetAction *action = new QWidgetAction(menu);
    action->setDefaultWidget(new SampleRow(w, w, lineType, w == currentWidth,
                                           (w == 0) ? defaultLabel : QString(),
                                           apply, menu));
    menu->addAction(action);
  }
}

void addStyleSamples(QMenu *menu, int currentType, int lineWidth,
                     std::function<void(int)> apply) {
  if (menu == nullptr) return;

  // A mixed width (-1) draws at Default.
  const int width = (lineWidth < 0) ? 0 : lineWidth;

  for (int t = 0; t < kStyleCount; ++t) {
    QWidgetAction *action = new QWidgetAction(menu);
    action->setDefaultWidget(
        new SampleRow(t, width, t, t == currentType, QString(), apply, menu));
    menu->addAction(action);
  }
}

} // namespace LineWidthMenu
