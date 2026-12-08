#include "SchColorDlg.h"

#include <QButtonGroup>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSpinBox>
#include <QStyle>
#include <QStyleOptionTabWidgetFrame>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <RenderStyle.h>
#include <SchColorDecode.h>

#include "AppInstances.h"
#include "ColorPickers.h"
#include "DlgHelp.h"
#include "InputPrefs.h"

#include <algorithm>
#include <functional>

// SchRender names used in this file.
using sch::render::RenderStyle;
namespace SchColorDecode = sch::render::SchColorDecode;

namespace {

constexpr int kModeCustom     = 0x00;
constexpr int kModeDefault    = 0x01;
constexpr int kModeBackground = 0x02;
constexpr int kModeForeground = 0x03;
constexpr int kModeSolidFill  = 0x04;

// How many colors the Recent row keeps, in one row.
constexpr int kRecentCount = 16;

// Where the tab last used, and Recent, are kept.
constexpr const char *kTabKey    = "ColorDialog/Tab";
constexpr const char *kRecentKey = "ColorDialog/Recent";

int rawFor(int mode, const QColor &color) {
  if (mode != kModeCustom) return mode << 24;

  // BBGGRR, as QSpice stores it -- not RGB.
  return (color.blue() << 16) | (color.green() << 8) | color.red();
}

// A tab widget sized by the page SHOWN. A plain QTabWidget takes the size
// of its LARGEST page, and the Spectrum page is far larger than the
// honeycomb -- the dialog would be Spectrum-sized on every tab.
class FitTabWidget : public QTabWidget {
public:
  using QTabWidget::QTabWidget;

  QSize sizeHint() const override { return fit(false); }
  QSize minimumSizeHint() const override { return fit(true); }

  // Its height is its size hint's, whatever the width: QTabWidget would
  // otherwise answer the layout's height-for-width question from ITS
  // pages -- all of them -- and the layout would squeeze the page shown.
  bool hasHeightForWidth() const override { return false; }

protected:
  // As QTabWidget sizes itself -- the page and the tab bar, then the
  // style's frame around them (sizeFromContents) -- but with the CURRENT
  // page only. Never less than the page's own minimum: Qt's picker fixes
  // its size, and its size hint can fall short of it.
  QSize fit(bool minimum) const {
    const QWidget *page = currentWidget();
    if (page == nullptr) return QTabWidget::sizeHint();

    const QSize inner = (minimum ? page->minimumSizeHint() : page->sizeHint())
                            .expandedTo(page->minimumSize());
    const QSize bar =
        minimum ? tabBar()->minimumSizeHint() : tabBar()->sizeHint();

    const QSize contents(std::max(inner.width(), bar.width()),
                         inner.height() + bar.height());

    QStyleOptionTabWidgetFrame opt;
    initStyleOption(&opt);
    opt.state = QStyle::State_None;
    return style()->sizeFromContents(QStyle::CT_TabWidget, &opt, contents,
                                     this);
  }
};

// The swatch of no color -- a default that differs between the elements,
// or Custom with nothing picked: hatched. Inside the chip's one-pixel frame.
QPixmap hatchedChip(const QSize &size) {
  QPixmap pixmap(size - QSize(2, 2));
  pixmap.fill(Qt::white);

  QPainter painter(&pixmap);
  painter.fillRect(pixmap.rect(), QBrush(Qt::gray, Qt::BDiagPattern));
  return pixmap;
}

} // namespace

SchColorDlg::SchColorDlg(Field which, int rawColor, const QColor &defaultColor,
                         int count, QWidget *parent)
    : QDialog(parent), field(which), raw(rawColor), typeDefault(defaultColor) {
  // The title says how many elements it goes to, as the menu entry did.
  const QString title = field == Field::Fill   ? tr("Fill Color")
                        : field == Field::Text ? tr("Text Color")
                                               : tr("Line Color");
  setWindowTitle(count > 1 ? tr("%1 [%2 items]").arg(title).arg(count) : title);
  openDlgs.append(this);

  // The pickers START from the color the element draws in now -- never
  // black, on which Qt's picker ignores every hue until its brightness
  // is raised. A fill that is not filled starts from the solid fill.
  const int startMode = SchColorDecode::colorMode(raw);
  if (startMode == kModeCustom) custom = SchColorDecode::rgbFromArgColor(raw);
  else if (startMode == kModeDefault && field == Field::Fill)
    custom = RenderStyle::current().solidAnnotationFill;
  else custom = colorForMode(startMode);

  QVBoxLayout *layout = new QVBoxLayout(this);

  // Resizable, never smaller than its contents need (the layout's
  // minimum); switching tabs fits it to the page shown -- see
  // onTabChanged().
  setSizeGripEnabled(true);

  // Worded for one element or several. With several, the dialog can show
  // only one of them, and says so.
  QString blurbText =
      (count > 1)
          ? tr("This sets the color of these %1 objects instead of taking it "
               "from the defaults.")
                .arg(count)
          : tr("This sets the color of this object instead of taking it from "
               "the defaults.");
  blurbText += tr(" It is usually best to keep the default, since colors are "
                  "adjusted for light and dark backgrounds.");
  // Nothing picked (mixed defaults): there is no first color to speak of.
  if (count > 1 && custom.isValid())
    blurbText +=
        tr("\n\nThe dialog opens on the first object's color. Choosing "
           "Default gives each object its own.");
  else if (count > 1)
    blurbText += tr("\n\nChoosing Default gives each object its own.");

  QLabel *blurb = new QLabel(blurbText, this);
  blurb->setWordWrap(true);

  // No wider than the rows below it: a wrapped label otherwise asks for
  // all the width it can get, and the dialog grows to give it.
  blurb->setMaximumWidth(440);
  layout->addWidget(blurb);

  group = new QButtonGroup(this);

  // A FILL has the registry references and calls the default "Not
  // Filled"; a line or text color is default-or-custom.
  if (field == Field::Fill) {
    addOption(kModeDefault, tr("Not Filled"));
    addOption(kModeBackground, tr("Background Color"));
    addOption(kModeForeground, tr("Foreground Color"));
    addOption(kModeSolidFill, tr("Solid Fill Color"));
  } else {
    // Elements whose defaults differ have no one color to show.
    addOption(kModeDefault, typeDefault.isValid()
                                ? tr("Default Color (Recommended)")
                                : tr("Default Color (Recommended) (mixed)"));
  }

  addOption(kModeCustom, tr("Custom Color"));

  // --- The pickers, one style per tab ---
  //
  // Never disabled: picking from any of them IS choosing a custom color,
  // as clicking a cell is in QSpice, so they stay live whichever option
  // is selected.
  //
  tabs = new FitTabWidget(this);
  tabs->tabBar()->setExpanding(false); // natural width, as Windows tabs are

  honeycomb             = new ColorHoneycomb(tabs);
  QWidget     *combPage = new QWidget(tabs);
  QHBoxLayout *combLay  = new QHBoxLayout(combPage);
  combLay->addStretch(1);
  combLay->addWidget(honeycomb);
  combLay->addStretch(1);
  tabs->addTab(combPage, tr("Honeycomb"));

  // Qt's picker, EMBEDDED: its own buttons left off, since this dialog's
  // OK and Cancel decide.
  spectrum = new QColorDialog(custom, tabs);
  spectrum->setWindowFlags(Qt::Widget);
  spectrum->setOptions(QColorDialog::NoButtons |
                       QColorDialog::DontUseNativeDialog);
  tabs->addTab(spectrum, tr("Spectrum"));

  layout->addWidget(tabs);

  // --- Recent: the last 16 custom colors, newest first, in one row ---
  QHBoxLayout *recentLay = new QHBoxLayout();
  recentLay->addWidget(new QLabel(tr("Recent:"), this));

  recentRow = new ColorSwatches(QList<QColor>(), kRecentCount, this);
  loadRecent();
  recentLay->addWidget(recentRow);
  recentLay->addStretch(1);
  layout->addLayout(recentLay);

  // --- The custom color as numbers, and its preview ---
  QHBoxLayout *rgbRow = new QHBoxLayout();

  const std::function<QSpinBox *(const QString &)> makeField =
      [this, rgbRow](const QString &label) {
        rgbRow->addWidget(new QLabel(label, this));

        QSpinBox *box = new QSpinBox(this);
        box->setRange(0, 255);
        box->setAccelerated(true);
        rgbRow->addWidget(box);
        return box;
      };

  redFld = makeField(tr("Red:"));
  grnFld = makeField(tr("Green:"));
  bluFld = makeField(tr("Blue:"));

  rgbRow->addWidget(new QLabel(tr("Hex:"), this));
  hexFld = new QLineEdit(this);
  hexFld->setMaxLength(7);
  hexFld->setMaximumWidth(72);
  hexFld->setValidator(new QRegularExpressionValidator(
      QRegularExpression(QStringLiteral("#?[0-9A-Fa-f]{0,6}")), hexFld));
  rgbRow->addWidget(hexFld);

  preview = new QLabel(this);
  preview->setFixedSize(44, 22);
  preview->setFrameShape(QFrame::Box);
  rgbRow->addWidget(preview);

  pickHint = new QLabel(tr("Pick a color above, or enter one here."), this);
  pickHint->setWordWrap(true); // fits the width the dialog already has
  pickHint->hide();
  rgbRow->addWidget(pickHint);
  rgbRow->addStretch(1);

  layout->addLayout(rgbRow);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("fill.color"));
  okBtn = buttons->button(QDialogButtonBox::Ok);
  layout->addWidget(buttons);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  connect(group, &QButtonGroup::idClicked, this, [this](int mode) {
    // Custom with no color yet keeps the value it had: OK is off until a
    // color is picked (updtPickState()).
    if (mode != kModeCustom || custom.isValid()) raw = rawFor(mode, custom);
    updtSwatches();
    updtPickState();
  });

  connect(honeycomb, &ColorHoneycomb::picked, this,
          [this](const QColor &color) { setCustom(color, honeycomb); });
  connect(recentRow, &ColorSwatches::picked, this,
          [this](const QColor &color) { setCustom(color, recentRow); });
  connect(spectrum, &QColorDialog::currentColorChanged, this,
          [this](const QColor &color) {
            if (!syncing) setCustom(color, spectrum);
          });

  for (QSpinBox *box : {redFld, grnFld, bluFld})
    connect(box, &QSpinBox::valueChanged, this, [this, box]() {
      if (syncing) return;

      // A field still blank (nothing picked yet) counts as 0.
      setCustom(QColor(std::max(0, redFld->value()),
                       std::max(0, grnFld->value()),
                       std::max(0, bluFld->value())),
                box);
    });

  connect(hexFld, &QLineEdit::textEdited, this, [this](const QString &text) {
    QString digits = text;
    digits.remove(QLatin1Char('#'));
    if (digits.size() != 6) return; // not a color until all six are in

    setCustom(QColor(QStringLiteral("#") + digits), hexFld);
  });

  // Select whichever option the element currently uses.
  if (QAbstractButton *btn = group->button(startMode)) btn->setChecked(true);

  // NOTHING PICKED: a group on mixed defaults has no color to start the
  // pickers from. The fields stay blank until a color is picked.
  if (!custom.isValid())
    for (QSpinBox *box : {redFld, grnFld, bluFld}) {
      box->setMinimum(-1);
      box->setSpecialValueText(QStringLiteral(" "));
    }

  showCustom(nullptr);
  updtSwatches();
  updtPickState();

  // The tab used last time.
  {
    QSettings settings(Prefs::iniFilePath(), QSettings::IniFormat);
    const int tab = settings.value(QString::fromLatin1(kTabKey), 0).toInt();
    tabs->setCurrentIndex(qBound(0, tab, tabs->count() - 1));
  }
  connect(tabs, &QTabWidget::currentChanged, this, &SchColorDlg::onTabChanged);
}

SchColorDlg::~SchColorDlg() { openDlgs.removeAll(this); }

void SchColorDlg::showEvent(QShowEvent *event) {
  QDialog::showEvent(event);

  // Opened on the Spectrum tab, the picker only knows its size once shown.
  QTimer::singleShot(0, this, &SchColorDlg::fitToPage);
}

void SchColorDlg::fitToPage() {
  // Run once the page has been shown and laid itself out -- not before,
  // when Qt's picker does not yet know its size.
  if (layout() == nullptr) return;

  tabs->updateGeometry();
  layout()->invalidate();

  // The natural size for this page first...
  setMinimumSize(0, 0);
  layout()->activate();
  resize(sizeHint());
  layout()->activate();

  // ...then whatever the tabs still lack, added: the dialog's own size
  // hint can fall short of the picker's fixed size, and a page cut off
  // is what this is here to prevent.
  const QSize need = tabs->minimumSizeHint();
  const QSize have = tabs->size();
  const QSize lack(std::max(0, need.width() - have.width()),
                   std::max(0, need.height() - have.height()));
  if (!lack.isNull()) resize(size() + lack);

  // Never smaller than that: it may be made larger by hand, and back.
  setMinimumSize(size());
}

void SchColorDlg::onTabChanged(int index) {
  // The tab widget is sized by the page shown (FitTabWidget); the dialog
  // is fitted to it -- growing for Spectrum, back down for the honeycomb.
  // Never below what the page needs, whatever size it was left at.
  QTimer::singleShot(0, this, &SchColorDlg::fitToPage);

  QSettings settings(Prefs::iniFilePath(), QSettings::IniFormat);
  settings.setValue(QString::fromLatin1(kTabKey), index);
}

void SchColorDlg::setCustom(const QColor &color, const QObject *source) {
  if (!color.isValid()) return;

  custom = QColor(color.red(), color.green(), color.blue());
  raw    = rawFor(kModeCustom, custom);

  // Picking a color MEANS choosing custom: having to pick one and then
  // select the radio as well would be a step that serves nothing.
  if (QAbstractButton *btn = group->button(kModeCustom)) btn->setChecked(true);

  showCustom(source);
  updtSwatches();
  updtPickState();
}

void SchColorDlg::updtPickState() {
  // Custom chosen, but no color to be custom with: nothing to accept
  // yet, and the hint says what is missing. Default with nothing picked
  // is a choice (each element keeps its own), so OK stays on for it.
  const bool waiting = group->checkedId() == kModeCustom && !custom.isValid();

  okBtn->setEnabled(!waiting);
  preview->setVisible(!waiting);
  pickHint->setVisible(waiting);
}

void SchColorDlg::showCustom(const QObject *source) {
  // Guarded: a field set here would otherwise report its own change and
  // come straight back in.
  syncing = true;

  // Nothing picked yet: everything blank.
  if (!custom.isValid()) {
    for (QSpinBox *box : {redFld, grnFld, bluFld}) box->setValue(-1);
    hexFld->clear();
    honeycomb->setCurrent(custom);
    recentRow->setCurrent(custom);
    preview->setStyleSheet(QString());

    syncing = false;
    return;
  }

  // Picked: the fields' blank value is no longer offered.
  for (QSpinBox *box : {redFld, grnFld, bluFld}) {
    box->setSpecialValueText(QString());
    box->setMinimum(0);
  }

  if (source != redFld) redFld->setValue(custom.red());
  if (source != grnFld) grnFld->setValue(custom.green());
  if (source != bluFld) bluFld->setValue(custom.blue());
  if (source != hexFld) hexFld->setText(custom.name().toUpper());
  if (source != spectrum) spectrum->setCurrentColor(custom);

  honeycomb->setCurrent(custom);
  recentRow->setCurrent(custom);

  preview->setStyleSheet(
      QStringLiteral("QLabel { background-color: %1; }").arg(custom.name()));

  syncing = false;
}

void SchColorDlg::accept() {
  if (SchColorDecode::colorMode(raw) == kModeCustom) {
    // RE-READ first: another QSchEdit may have added colors since this
    // dialog opened, and writing back an old copy would lose them.
    QList<QColor> latest = readRecent();
    latest.removeIf(
        [this](const QColor &color) { return color.rgb() == custom.rgb(); });
    latest.prepend(custom);
    while (latest.size() > kRecentCount) latest.removeLast();

    QStringList names;
    for (const QColor &color : latest) names.append(color.name().toUpper());

    {
      QSettings settings(Prefs::iniFilePath(), QSettings::IniFormat);
      settings.setValue(QString::fromLatin1(kRecentKey), names);
    }

    // Any other color dialog open -- here or in another QSchEdit -- shows
    // it at once.
    reloadRecent();
    const QWidget *owner =
        (parentWidget() != nullptr) ? parentWidget()->window() : nullptr;
    AppInstances::broadcastRecentColorsChanged(owner);
  }

  QDialog::accept();
}

QList<QColor> SchColorDlg::readRecent() {
  QSettings         settings(Prefs::iniFilePath(), QSettings::IniFormat);
  const QStringList names =
      settings.value(QString::fromLatin1(kRecentKey)).toStringList();

  QList<QColor> colors;
  for (const QString &name : names) {
    const QColor color(name.trimmed());
    if (color.isValid() && colors.size() < kRecentCount) colors.append(color);
  }
  return colors;
}

void SchColorDlg::loadRecent() {
  // Padded to a full row: the empty slots show where the next ones go.
  QList<QColor> colors = readRecent();
  while (colors.size() < kRecentCount) colors.append(QColor());

  recentRow->setColors(colors);
  recentRow->setCurrent(custom);
}

void SchColorDlg::reloadRecent() {
  for (SchColorDlg *dlg : openDlgs) dlg->loadRecent();
}

QColor SchColorDlg::colorForMode(int mode) const {
  switch (mode) {
  case kModeCustom:
    return custom;
  case kModeBackground:
    return RenderStyle::current().background;
  case kModeForeground:
    return RenderStyle::current().graphicAnnotation;
  case kModeSolidFill:
    return RenderStyle::current().solidAnnotationFill;
  default:
    return typeDefault; // kModeDefault
  }
}

void SchColorDlg::addOption(int mode, const QString &label) {
  QWidget     *row    = new QWidget(this);
  QHBoxLayout *rowLay = new QHBoxLayout(row);
  rowLay->setContentsMargins(0, 0, 0, 0);

  QRadioButton *btn = new QRadioButton(label, row);
  group->addButton(btn, mode);
  rowLay->addWidget(btn);
  rowLay->addStretch(1);

  QLabel *chip = new QLabel(row);
  chip->setFixedSize(44, 18);
  chip->setFrameShape(QFrame::Box);
  chip->setAlignment(Qt::AlignCenter);
  swatches.insert(mode, chip);
  rowLay->addWidget(chip);

  layout()->addWidget(row);
}

void SchColorDlg::updtSwatches() {
  for (QMap<int, QLabel *>::const_iterator it = swatches.constBegin();
       it != swatches.constEnd(); ++it) {
    const int     mode = it.key();
    QLabel *const chip = it.value();

    // A FILL's "default" is NOT a color -- it is no fill at all, so
    // there is nothing to show but the word.
    if (mode == kModeDefault && field == Field::Fill) {
      chip->setStyleSheet(QString());
      chip->setText(tr("none"));
      continue;
    }

    const QColor color = colorForMode(mode);

    chip->setText(QString());
    chip->setPixmap(QPixmap());

    // No color -- a default that differs between the elements
    // ("mixed"), or Custom with nothing picked yet: HATCHED.
    if (!color.isValid()) {
      chip->setStyleSheet(QString());
      chip->setPixmap(hatchedChip(chip->size()));
      continue;
    }

    chip->setStyleSheet(
        QStringLiteral("QLabel { background-color: %1; }").arg(color.name()));
  }
}

bool SchColorDlg::choose(QWidget *parent, Field which, int current,
                         const QColor &defaultColor, int &chosen, int count) {
  SchColorDlg dlg(which, current, defaultColor, count, parent);
  if (dlg.exec() != QDialog::Accepted) return false;

  chosen = dlg.rawColor();
  return true;
}
