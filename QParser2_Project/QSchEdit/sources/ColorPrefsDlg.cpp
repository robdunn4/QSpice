#include "ColorPrefsDlg.h"

#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGraphicsItem>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>

#include <QSpicePrefs.h>
#include <SchItemBase.h>
#include <SchItemComp.h>
#include <SchItemJunction.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchItemTap.h>
#include <SchItemText.h>
#include <SchItemWire.h>

#include "DlgHelp.h"
#include "QSpiceShadow.h"
#include "SchView.h"

using sch::render::SchItemBase;
using sch::render::SchItemComp;
using sch::render::SchItemJunction;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemRect;
using sch::render::SchItemTap;
using sch::render::SchItemText;
using sch::render::SchItemWire;

namespace {

namespace prefs = sch::link::prefs;

// Registry names of the colors a click can answer with.
const QString kBackground  = QStringLiteral("CADBackgroundColor");
const QString kAnnotation  = QStringLiteral("CADgrapicAnnotation");
const QString kSolidFill   = QStringLiteral("CADsolidAnnotation");
const QString kCompText    = QStringLiteral("CADnormalText");
const QString kSchText     = QStringLiteral("CADnormalSchText");
const QString kCommentText = QStringLiteral("CADcommentText");
const QString kNetLabel    = QStringLiteral("CADnetLabelText");
const QString kWire        = QStringLiteral("CADwireColor");
const QString kPin         = QStringLiteral("CADpinColor");
const QString kHierBox     = QStringLiteral("CADhierarchalBlock");
const QString kHierFill    = QStringLiteral("CADhierarchalFill");

// Stroke tolerance for picking, in screen pixels -- as for any click.
constexpr double kPickTolerancePx = 4.0;

// QSpice's text for a color ("0xBBGGRR") and back.
QColor colorOf(const QString &text) {
  quint32 bgr = 0;
  if (!prefs::bgrFromString(text, bgr)) return QColor();
  return QColor(static_cast<int>(bgr & 0xFFu),
                static_cast<int>((bgr >> 8) & 0xFFu),
                static_cast<int>((bgr >> 16) & 0xFFu));
}

QString textOf(const QColor &color) {
  const quint32 bgr = static_cast<quint32>(color.red()) |
                      (static_cast<quint32>(color.green()) << 8) |
                      (static_cast<quint32>(color.blue()) << 16);
  return QStringLiteral("0x%1").arg(bgr, 6, 16, QLatin1Char('0'));
}

bool sameText(const QString &a, const QString &b) {
  return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0;
}

QPixmap swatchPixmap(const QColor &color, const QSize &size) {
  QPixmap pixmap(size);
  pixmap.fill(color.isValid() ? color : QColor(Qt::transparent));

  QPainter painter(&pixmap);
  painter.setPen(QColor(0, 0, 0, 128));
  painter.drawRect(0, 0, size.width() - 1, size.height() - 1);
  return pixmap;
}

// How `item` is hit at `scenePos`, its tolerance converted from the
// view's to the item's own scale.
SchItemBase::HitLevel levelAt(const QGraphicsItem *item,
                              const QPointF &scenePos, double viewTolerance) {
  const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
  if (schItem == nullptr) return SchItemBase::HitLevel::None;

  const double itemScale =
      std::sqrt(std::abs(item->sceneTransform().determinant()));
  const double tolerance =
      (itemScale > 0.0) ? viewTolerance / itemScale : viewTolerance;

  return schItem->hitLevel(item->mapFromScene(scenePos), tolerance);
}

// A drawn shape's color: its outline, or -- clicked inside a filled one --
// its fill. A hierarchical block takes its own two.
QString shapeColor(const QGraphicsItem *item, SchItemBase::HitLevel level) {
  const bool inside = (level == SchItemBase::HitLevel::Weak);

  const SchItemRect *rect = dynamic_cast<const SchItemRect *>(item);
  if (rect != nullptr && rect->isHierarchicalBlock())
    return inside ? kHierFill : kHierBox;

  return inside ? kSolidFill : kAnnotation;
}

// The part of a component under the point: text first, then pins, then
// the rest; the strongest hit in each.
QString componentColor(const QGraphicsItem *comp, const QPointF &scenePos,
                       double viewTolerance) {
  const QGraphicsItem  *best      = nullptr;
  SchItemBase::HitLevel bestLevel = SchItemBase::HitLevel::None;
  int                   bestRank  = -1;

  QList<const QGraphicsItem *> pending;
  for (const QGraphicsItem *child : comp->childItems()) pending.append(child);

  while (!pending.isEmpty()) {
    const QGraphicsItem *item = pending.takeFirst();
    for (const QGraphicsItem *child : item->childItems()) pending.append(child);
    if (!item->isVisible()) continue;

    const SchItemBase::HitLevel level = levelAt(item, scenePos, viewTolerance);
    if (level < SchItemBase::HitLevel::Weak) continue;

    const int rank = (dynamic_cast<const SchItemText *>(item) != nullptr)  ? 2
                     : (dynamic_cast<const SchItemPin *>(item) != nullptr) ? 1
                                                                           : 0;

    if (level < bestLevel) continue;
    if (level == bestLevel && rank <= bestRank) continue;

    best      = item;
    bestLevel = level;
    bestRank  = rank;
  }

  if (best == nullptr) return kAnnotation; // the body, between its parts

  if (const SchItemText *text = dynamic_cast<const SchItemText *>(best))
    return text->isComment() ? kCommentText : kCompText;

  if (dynamic_cast<const SchItemPin *>(best) != nullptr) return kPin;

  return shapeColor(best, bestLevel);
}

} // namespace

ColorPrefsDlg::ColorPrefsDlg(QWidget *parent) : QDialog(parent) {
  setWindowTitle(tr("Color Preferences"));

  names = QSpiceShadow::colorNames();
  for (const QString &name : names) {
    original.insert(name, prefs::valueText(name));
    qspice.insert(name, QSpiceShadow::qspiceValue(name));
  }
  working = original;

  QVBoxLayout *layout = new QVBoxLayout(this);

  QLabel *intro = new QLabel(
      tr("Click an object on the schematic, or choose from the list, to "
         "edit its color."),
      this);
  intro->setWordWrap(true);
  layout->addWidget(intro);

  // --- Which color ---
  QHBoxLayout *pickRow = new QHBoxLayout();
  pickRow->addWidget(new QLabel(tr("Color:"), this));
  colorCombo = new QComboBox(this);
  colorCombo->setIconSize(QSize(16, 16));
  for (const QString &name : names)
    colorCombo->addItem(QSpiceShadow::label(name), name);
  for (int row = 0; row < names.size(); ++row) updateSwatch(row);
  pickRow->addWidget(colorCombo, 1);
  layout->addLayout(pickRow);

  // --- Its value ---
  QHBoxLayout *valueRow = new QHBoxLayout();
  swatch                = new QLabel(this);
  swatch->setFixedSize(56, 40);
  valueRow->addWidget(swatch);

  redBox   = addRgbBox(valueRow, tr("Red:"));
  greenBox = addRgbBox(valueRow, tr("Green:"));
  blueBox  = addRgbBox(valueRow, tr("Blue:"));

  QPushButton *chooseBtn = new QPushButton(tr("Choose Color..."), this);
  valueRow->addSpacing(8);
  valueRow->addWidget(chooseBtn);
  valueRow->addStretch(1);
  layout->addLayout(valueRow);

  noteLbl = new QLabel(this);
  layout->addWidget(noteLbl);

  // --- Defaults and themes ---
  QHBoxLayout *resetRow   = new QHBoxLayout();
  QPushButton *defaultBtn = new QPushButton(tr("Default Color"), this);
  QPushButton *resetBtn   = new QPushButton(tr("Reset Colors"), this);
  QPushButton *importBtn  = new QPushButton(tr("Import Theme..."), this);
  QPushButton *exportBtn  = new QPushButton(tr("Export Theme..."), this);
  defaultBtn->setToolTip(tr("This color back to QSpice's current color"));
  resetBtn->setToolTip(tr("All colors back to QSpice's current colors"));
  resetRow->addWidget(defaultBtn);
  resetRow->addWidget(resetBtn);
  resetRow->addStretch(1);
  resetRow->addWidget(importBtn);
  resetRow->addWidget(exportBtn);
  layout->addLayout(resetRow);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("color.prefs"));
  layout->addWidget(buttons);

  connect(colorCombo, &QComboBox::currentIndexChanged, this,
          [this](int) { showCurrent(); });
  for (QSpinBox *box : {redBox, greenBox, blueBox})
    connect(box, &QSpinBox::valueChanged, this,
            [this](int) { onRgbChanged(); });
  connect(chooseBtn, &QPushButton::clicked, this,
          [this]() { onChooseColor(); });
  connect(defaultBtn, &QPushButton::clicked, this,
          [this]() { onDefaultColor(); });
  connect(resetBtn, &QPushButton::clicked, this, [this]() { onResetColors(); });
  connect(importBtn, &QPushButton::clicked, this,
          [this]() { notImplemented(tr("Import Theme")); });
  connect(exportBtn, &QPushButton::clicked, this,
          [this]() { notImplemented(tr("Export Theme")); });
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  showCurrent();
}

void ColorPrefsDlg::selectColor(const QString &name) {
  const int row = static_cast<int>(names.indexOf(name));
  if (row < 0) return;

  colorCombo->setCurrentIndex(row);
  raise();
}

QSpinBox *ColorPrefsDlg::addRgbBox(QHBoxLayout *row, const QString &caption) {
  row->addWidget(new QLabel(caption, this));

  QSpinBox *box = new QSpinBox(this);
  box->setRange(0, 255);
  box->setToolTip(tr("Turn the mouse wheel over the number to see the color "
                     "change on the schematic."));
  row->addWidget(box);
  return box;
}

QString ColorPrefsDlg::current() const {
  return colorCombo->currentData().toString();
}

void ColorPrefsDlg::setWorking(const QHash<QString, QString> &values) {
  QStringList changed;
  for (QHash<QString, QString>::const_iterator it = values.constBegin();
       it != values.constEnd(); ++it) {
    if (sameText(working.value(it.key()), it.value())) continue;

    working.insert(it.key(), it.value());
    prefs::useValue(it.key(), it.value());
    changed.append(it.key());

    updateSwatch(static_cast<int>(names.indexOf(it.key())));
  }

  if (changed.isEmpty()) return;

  showCurrent();
  if (previewHandler) previewHandler(changed);
}

void ColorPrefsDlg::showCurrent() {
  const QString name  = current();
  const QColor  color = colorOf(working.value(name));

  updating = true;
  redBox->setValue(color.red());
  greenBox->setValue(color.green());
  blueBox->setValue(color.blue());
  updating = false;

  swatch->setPixmap(swatchPixmap(color, swatch->size()));

  const QColor theirs = colorOf(qspice.value(name));
  if (sameText(working.value(name), qspice.value(name))) {
    noteLbl->setText(tr("Same as QSpice."));
    return;
  }

  noteLbl->setText(tr("QSchEdit's own color. QSpice has %1, %2, %3.")
                       .arg(theirs.red())
                       .arg(theirs.green())
                       .arg(theirs.blue()));
}

void ColorPrefsDlg::updateSwatch(int row) {
  if (row < 0 || row >= names.size()) return;

  colorCombo->setItemIcon(
      row, QIcon(swatchPixmap(colorOf(working.value(names.at(row))),
                              colorCombo->iconSize())));
}

void ColorPrefsDlg::onRgbChanged() {
  if (updating) return;

  const QColor color(redBox->value(), greenBox->value(), blueBox->value());
  setWorking({{current(), textOf(color)}});
}

void ColorPrefsDlg::onChooseColor() {
  const QString name  = current();
  const QColor  color = QColorDialog::getColor(colorOf(working.value(name)),
                                               this, QSpiceShadow::label(name));
  if (!color.isValid()) return;

  setWorking({{name, textOf(color)}});
}

void ColorPrefsDlg::onDefaultColor() {
  const QString name = current();
  setWorking({{name, qspice.value(name)}});
}

void ColorPrefsDlg::onResetColors() {
  const QMessageBox::StandardButton answer = QMessageBox::question(
      this, tr("Reset Colors"),
      tr("Set all %1 colors back to QSpice's current colors?")
          .arg(names.size()),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  if (answer != QMessageBox::Yes) return;

  setWorking(qspice);
}

void ColorPrefsDlg::notImplemented(const QString &what) {
  QMessageBox::information(this, what,
                           tr("%1 is not implemented yet.").arg(what));
}

void ColorPrefsDlg::done(int result) {
  committedNames.clear();

  if (result == QDialog::Accepted) {
    // Kept. A color equal to QSpice's follows QSpice again; any other is
    // QSchEdit's own. QSpice's registry is not touched.
    QStringList following;
    for (const QString &name : names) {
      if (sameText(working.value(name), original.value(name))) continue;

      committedNames.append(name);
      if (sameText(working.value(name), qspice.value(name))) {
        following.append(name);
        continue;
      }
      QSpiceShadow::setOurs(name, working.value(name));
    }
    QSpiceShadow::useQSpice(following);

    QDialog::done(result);
    return;
  }

  // Canceled: every color as it was, and shown so.
  QStringList restored;
  for (const QString &name : names) {
    if (sameText(working.value(name), original.value(name))) continue;

    prefs::useValue(name, original.value(name));
    restored.append(name);
  }
  working = original;
  if (!restored.isEmpty() && previewHandler) previewHandler(restored);

  QDialog::done(result);
}

QString ColorPrefsDlg::colorNameAt(const SchView *view,
                                   const QPointF &scenePos) {
  if (view == nullptr) return QString();

  const QList<QGraphicsItem *> hits = view->elementsAt(scenePos);
  if (hits.isEmpty()) return kBackground;

  const double viewScale = std::sqrt(std::abs(view->transform().determinant()));
  const double tolerance =
      (viewScale > 0.0) ? kPickTolerancePx / viewScale : kPickTolerancePx;

  const QGraphicsItem        *item  = hits.first();
  const SchItemBase::HitLevel level = levelAt(item, scenePos, tolerance);

  if (dynamic_cast<const SchItemComp *>(item) != nullptr)
    return componentColor(item, scenePos, tolerance);

  if (const SchItemText *text = dynamic_cast<const SchItemText *>(item))
    return text->isComment() ? kCommentText : kSchText;

  if (dynamic_cast<const SchItemNet *>(item) != nullptr) return kNetLabel;

  if (dynamic_cast<const SchItemWire *>(item) != nullptr ||
      dynamic_cast<const SchItemJunction *>(item) != nullptr ||
      dynamic_cast<const SchItemTap *>(item) != nullptr)
    return kWire;

  if (dynamic_cast<const SchItemPin *>(item) != nullptr) return kPin;

  return shapeColor(item, level);
}
