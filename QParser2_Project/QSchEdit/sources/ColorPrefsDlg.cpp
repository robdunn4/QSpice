#include "ColorPrefsDlg.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGraphicsItem>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabBar>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cmath>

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
#include "SchColorDlg.h"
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

namespace themes = sch::app::themes;

namespace {

// Theme keys of the colors a click can answer with.
const QString kBackground  = QStringLiteral("Background");
const QString kAnnotation  = QStringLiteral("GraphicAnnotation");
const QString kSolidFill   = QStringLiteral("SolidAnnotationFill");
const QString kCompText    = QStringLiteral("ComponentText");
const QString kSchText     = QStringLiteral("SchematicText");
const QString kCommentText = QStringLiteral("CommentText");
const QString kNetLabel    = QStringLiteral("NetLabel");
const QString kWire        = QStringLiteral("Wire");
const QString kPin         = QStringLiteral("Pin");
const QString kHierBox     = QStringLiteral("HierarchicalBox");
const QString kHierFill    = QStringLiteral("HierarchicalFill");

// The table's columns.
enum Column { LabelCol, ValueCol, StateCol, ColumnCount };

// Stroke tolerance for picking, in screen pixels -- as for any click.
constexpr double kPickTolerancePx = 4.0;

bool isColorKind(themes::Kind kind) { return kind != themes::Kind::Number; }

// "10, 170, 0"; "None"; "Automatic"; or the number.
QString shownText(const themes::Entry &entry, const QString &value) {
  if (!isColorKind(entry.kind)) return value.trimmed();

  const QColor color = themes::colorOf(value);
  if (color.isValid())
    return QStringLiteral("%1, %2, %3")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue());
  return themes::isAuto(value) ? QObject::tr("Automatic") : QObject::tr("None");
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

ColorPrefsDlg::ColorPrefsDlg(const Prefs *live, QWidget *parent)
    : QDialog(parent), entries(Prefs::themeEntries()),
      screen(live != nullptr ? live->screenTheme() : Theme::Light) {
  setWindowTitle(tr("Themes"));
  setSizeGripEnabled(true);

  for (const Theme theme : themes::allThemes()) {
    original[static_cast<int>(theme)] = Prefs::readTheme(theme);
    working[static_cast<int>(theme)]  = original[static_cast<int>(theme)];
  }

  QVBoxLayout *layout = new QVBoxLayout(this);

  introLbl = new QLabel(
      tr("The screen shows the %1 theme: Changes to it show at once. Select "
         "an entry in the list, or click an object on the schematic, to edit "
         "it. Which theme the screen shows is set in General Settings.")
          .arg(themes::displayName(screen)),
      this);
  introLbl->setWordWrap(true);
  layout->addWidget(introLbl);

  // --- A tab per theme, over one table ---
  tabs = new QTabBar(this);
  tabs->setExpanding(false);
  for (const Theme theme : themes::allThemes()) {
    const int index = tabs->addTab(themes::displayName(theme));
    if (theme == screen)
      tabs->setTabToolTip(index, tr("The theme on screen now"));
  }
  tabs->setTabToolTip(static_cast<int>(Theme::Print),
                      tr("Printing and exporting: Only what prints is "
                         "listed"));
  layout->addWidget(tabs);

  table = new QTableWidget(static_cast<int>(entries.size()), ColumnCount, this);
  table->setHorizontalHeaderLabels({tr("Name"), tr("Value"), tr("State")});
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->verticalHeader()->setVisible(false);
  table->setIconSize(QSize(28, 14));
  table->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 8);
  table->horizontalHeader()->setSectionResizeMode(
      QHeaderView::ResizeToContents);
  table->horizontalHeader()->setSectionResizeMode(LabelCol,
                                                  QHeaderView::Stretch);
  for (int row = 0; row < entries.size(); ++row) {
    for (int col = 0; col < ColumnCount; ++col)
      table->setItem(row, col, new QTableWidgetItem);
    table->item(row, LabelCol)->setText(entries.at(row).label);
    table->item(row, LabelCol)->setToolTip(entries.at(row).tip);
  }
  layout->addWidget(table, 1);

  // --- The selected entry ---
  QHBoxLayout *valueRow = new QHBoxLayout();
  swatch                = new QLabel(this);
  swatch->setFixedSize(56, 40);
  valueRow->addWidget(swatch);
  colorCtls.append(swatch);

  redBox   = addRgbBox(valueRow, tr("Red:"));
  greenBox = addRgbBox(valueRow, tr("Green:"));
  blueBox  = addRgbBox(valueRow, tr("Blue:"));

  chooseBtn = new QPushButton(tr("Choose Color..."), this);
  valueRow->addSpacing(8);
  valueRow->addWidget(chooseBtn);
  colorCtls.append(chooseBtn);
  alsoBox = new QCheckBox(this);
  valueRow->addSpacing(8);
  valueRow->addWidget(alsoBox);

  QLabel *numberLbl = new QLabel(tr("Value:"), this);
  numberBox         = new QDoubleSpinBox(this);
  valueRow->addWidget(numberLbl);
  valueRow->addWidget(numberBox);
  numberCtls = {numberLbl, numberBox};
  valueRow->addStretch(1);
  layout->addLayout(valueRow);

  noteLbl = new QLabel(this);
  noteLbl->setWordWrap(true);
  layout->addWidget(noteLbl);

  // --- Shipped values and theme files ---
  QHBoxLayout *resetRow   = new QHBoxLayout();
  QPushButton *defaultBtn = new QPushButton(tr("Default"), this);
  QPushButton *resetBtn   = new QPushButton(tr("Reset Theme"), this);
  QPushButton *importBtn  = new QPushButton(tr("Import Theme..."), this);
  QPushButton *exportBtn  = new QPushButton(tr("Export Theme..."), this);
  defaultBtn->setToolTip(tr("This entry back to the theme as shipped"));
  resetBtn->setToolTip(tr("Every entry of this theme back as shipped"));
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

  connect(tabs, &QTabBar::currentChanged, this, [this](int) { showTheme(); });
  connect(table, &QTableWidget::currentCellChanged, this,
          [this]() { showCurrent(); });
  for (QSpinBox *box : {redBox, greenBox, blueBox})
    connect(box, &QSpinBox::valueChanged, this,
            [this](int) { onRgbChanged(); });
  connect(numberBox, &QDoubleSpinBox::valueChanged, this,
          [this](double value) { onNumberChanged(value); });
  connect(alsoBox, &QCheckBox::toggled, this,
          [this](bool on) { onAlsoToggled(on); });
  connect(chooseBtn, &QPushButton::clicked, this,
          [this]() { onChooseColor(); });
  connect(defaultBtn, &QPushButton::clicked, this, [this]() { onDefault(); });
  connect(resetBtn, &QPushButton::clicked, this, [this]() { onResetTheme(); });
  connect(importBtn, &QPushButton::clicked, this,
          [this]() { notImplemented(tr("Import Theme")); });
  connect(exportBtn, &QPushButton::clicked, this,
          [this]() { notImplemented(tr("Export Theme")); });
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, [this]() { reject(); });

  // The screen's theme first.
  {
    const QSignalBlocker quiet(tabs);
    tabs->setCurrentIndex(static_cast<int>(screen));
  }
  showTheme();
  resize(660, 760);
}

void ColorPrefsDlg::selectColor(const QString &key) {
  if (shownTheme() != screen) tabs->setCurrentIndex(static_cast<int>(screen));

  for (int row = 0; row < entries.size(); ++row) {
    if (entries.at(row).key != key || table->isRowHidden(row)) continue;
    table->setCurrentCell(row, LabelCol);
    table->scrollToItem(table->item(row, LabelCol));
    raise();
    return;
  }
}

QSpinBox *ColorPrefsDlg::addRgbBox(QHBoxLayout *row, const QString &caption) {
  QLabel *label = new QLabel(caption, this);
  row->addWidget(label);

  QSpinBox *box = new QSpinBox(this);
  box->setRange(0, 255);
  box->setToolTip(tr("Turn the mouse wheel over the number to see the color "
                     "change on the schematic."));
  row->addWidget(box);
  colorCtls.append(label);
  colorCtls.append(box);
  return box;
}

ColorPrefsDlg::Theme ColorPrefsDlg::shownTheme() const {
  return themes::allThemes()[shownIndex()];
}

int ColorPrefsDlg::shownIndex() const {
  const int index = tabs->currentIndex();
  return (index >= 0 && index < themes::kThemeCount) ? index : 0;
}

int ColorPrefsDlg::current() const {
  const int row = table->currentRow();
  return (row >= 0 && row < entries.size() && !table->isRowHidden(row)) ? row
                                                                        : -1;
}

bool ColorPrefsDlg::isChanged(int row) const {
  const Entry &entry = entries.at(row);
  return !themes::same(working[shownIndex()].value(entry.key),
                       entry.shipped[shownIndex()]);
}

void ColorPrefsDlg::setWorking(const Values &values) {
  Values &tab     = working[shownIndex()];
  bool    changed = false;

  for (int row = 0; row < entries.size(); ++row) {
    const Entry &entry = entries.at(row);
    if (!values.contains(entry.key)) continue;

    const QString value = values.value(entry.key);
    if (themes::same(tab.value(entry.key), value)) continue;

    tab.insert(entry.key, value);
    showRow(row);
    changed = true;
  }

  if (!changed) return;

  showCurrent();
  if (shownTheme() == screen && previewHandler) previewHandler(tab);
}

void ColorPrefsDlg::showTheme() {
  // Print: Only what prints.
  const bool print = (shownTheme() == Theme::Print);
  for (int row = 0; row < entries.size(); ++row) {
    table->setRowHidden(row, print && !entries.at(row).printed);
    showRow(row);
  }

  if (current() < 0) {
    for (int row = 0; row < entries.size(); ++row) {
      if (table->isRowHidden(row)) continue;
      table->setCurrentCell(row, LabelCol);
      break;
    }
  }
  showCurrent();
}

void ColorPrefsDlg::showRow(int row) {
  const Entry  &entry = entries.at(row);
  const QString value = working[shownIndex()].value(entry.key);

  QTableWidgetItem *cell = table->item(row, ValueCol);
  cell->setText(shownText(entry, value));
  cell->setIcon(
      isColorKind(entry.kind)
          ? QIcon(swatchPixmap(themes::colorOf(value), table->iconSize()))
          : QIcon());

  // Changed in bold, so the changes stand out down the list.
  const bool        changed   = isChanged(row);
  QTableWidgetItem *stateCell = table->item(row, StateCol);
  stateCell->setText(changed ? tr("Changed") : tr("Default"));
  QFont font = table->font();
  font.setBold(changed);
  stateCell->setFont(font);
}

void ColorPrefsDlg::showCurrent() {
  const int row = current();
  if (row < 0) return;

  const Entry  &entry   = entries.at(row);
  const QString value   = working[shownIndex()].value(entry.key);
  const bool    isColor = isColorKind(entry.kind);

  for (QWidget *widget : colorCtls) widget->setVisible(isColor);
  for (QWidget *widget : numberCtls) widget->setVisible(!isColor);

  updating = true;
  if (isColor) {
    const QColor color = themes::colorOf(value);
    const bool   also  = !color.isValid();
    redBox->setValue(color.isValid() ? color.red() : 0);
    greenBox->setValue(color.isValid() ? color.green() : 0);
    blueBox->setValue(color.isValid() ? color.blue() : 0);
    for (QSpinBox *box : {redBox, greenBox, blueBox}) box->setEnabled(!also);

    const bool allowed = entry.kind != themes::Kind::Color;
    alsoBox->setVisible(allowed);
    alsoBox->setText(entry.kind == themes::Kind::ColorOrAuto ? tr("Automatic")
                                                             : tr("None"));
    alsoBox->setChecked(allowed && also);
    swatch->setPixmap(swatchPixmap(color, swatch->size()));
  } else {
    alsoBox->setVisible(false);
    numberBox->setRange(entry.min, entry.max);
    numberBox->setDecimals(entry.decimals);
    numberBox->setSingleStep(0.1);
    numberBox->setValue(value.toDouble());
  }
  updating = false;

  const QString shipped = shownText(entry, entry.shipped[shownIndex()]);
  const QString tip =
      entry.tip.isEmpty() ? QString() : entry.tip + QLatin1Char(' ');
  noteLbl->setText(tr("%1Shipped value in the %2 theme: %3.")
                       .arg(tip, themes::displayName(shownTheme()), shipped));
}

void ColorPrefsDlg::onRgbChanged() {
  const int row = current();
  if (updating || row < 0) return;

  const QColor color(redBox->value(), greenBox->value(), blueBox->value());
  setWorking({{entries.at(row).key, themes::textOf(color)}});
}

void ColorPrefsDlg::onNumberChanged(double value) {
  const int row = current();
  if (updating || row < 0) return;

  setWorking({{entries.at(row).key, QString::number(value, 'g', 6)}});
}

void ColorPrefsDlg::onAlsoToggled(bool on) {
  const int row = current();
  if (updating || row < 0) return;

  const Entry &entry = entries.at(row);
  if (on) {
    setWorking({{entry.key, entry.kind == themes::Kind::ColorOrAuto
                                ? themes::autoText()
                                : themes::noneText()}});
    return;
  }

  // Off: The color the boxes show.
  const QColor color(redBox->value(), greenBox->value(), blueBox->value());
  setWorking({{entry.key, themes::textOf(color)}});
}

void ColorPrefsDlg::onChooseColor() {
  const int row = current();
  if (row < 0) return;

  // QSchEdit's own picker, with its tabs and Recent row, as for an
  // element's color (Robert, 2026-12-24); Default Color there is the
  // shipped value.
  const Entry  &entry     = entries.at(row);
  const QString value     = working[shownIndex()].value(entry.key);
  const QString def       = entry.shipped[shownIndex()];
  const bool    atDefault = themes::same(value, def);

  QColor color;
  bool   toDefault = false;
  if (!SchColorDlg::chooseSetting(this, entry.label, themes::colorOf(value),
                                  atDefault, themes::colorOf(def), color,
                                  toDefault))
    return;

  setWorking({{entry.key, toDefault ? def : themes::textOf(color)}});
}

void ColorPrefsDlg::onDefault() {
  const int row = current();
  if (row < 0) return;

  setWorking({{entries.at(row).key, entries.at(row).shipped[shownIndex()]}});
}

void ColorPrefsDlg::onResetTheme() {
  const QString                     name   = themes::displayName(shownTheme());
  const QMessageBox::StandardButton answer = QMessageBox::question(
      this, tr("Reset Theme"),
      tr("Set every entry of the %1 theme back as shipped?").arg(name),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  if (answer != QMessageBox::Yes) return;

  setWorking(themes::shipped(entries, shownTheme()));
}

void ColorPrefsDlg::notImplemented(const QString &what) {
  QMessageBox::information(this, what,
                           tr("%1 is not implemented yet.").arg(what));
}

bool ColorPrefsDlg::unsaved() const {
  for (int index = 0; index < themes::kThemeCount; ++index)
    for (const Entry &entry : entries)
      if (!themes::same(working[index].value(entry.key),
                        original[index].value(entry.key)))
        return true;
  return false;
}

void ColorPrefsDlg::reject() {
  if (unsaved() && !dlghelp::confirmDiscard(this, windowTitle())) return;
  done(QDialog::Rejected);
}

void ColorPrefsDlg::done(int result) {
  committed = 0;

  if (result == QDialog::Accepted) {
    // Kept: Every theme with a change written whole.
    QSettings file(Prefs::filePath(Prefs::SettingsFile::Themes),
                   QSettings::IniFormat);
    for (const Theme theme : themes::allThemes()) {
      const int index   = static_cast<int>(theme);
      int       changes = 0;
      for (const Entry &entry : entries)
        if (!themes::same(working[index].value(entry.key),
                          original[index].value(entry.key)))
          ++changes;
      if (changes == 0) continue;

      themes::write(file, entries, theme, working[index]);
      committed += changes;
    }
    file.sync();

    QDialog::done(result);
    return;
  }

  // Canceled: The screen as it was.
  const int index    = static_cast<int>(screen);
  bool      restored = false;
  for (const Entry &entry : entries)
    if (!themes::same(working[index].value(entry.key),
                      original[index].value(entry.key)))
      restored = true;
  working = original;
  if (restored && previewHandler) previewHandler(original[index]);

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
