#include "SchColorDlg.h"

#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPair>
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
#include <SchItemRect.h>

#include "AppInstances.h"
#include "ColorPickers.h"
#include "DlgHelp.h"
#include "InputPrefs.h"

#include <LogDetail.h>
#include <algorithm>
#include <cmath>
#include <functional>

// SchRender names used in this file.
using sch::render::RenderStyle;
using sch::render::SchItemRect;
namespace SchColorDecode = sch::render::SchColorDecode;

namespace {

constexpr int kModeCustom     = 0x00;
constexpr int kModeDefault    = 0x01;
constexpr int kModeBackground = 0x02;
constexpr int kModeForeground = 0x03;
constexpr int kModeSolidFill  = 0x04;
constexpr int kModePicture    = 0x05; // SRCCOPY; the button's id for all 7

// QSpice's raster ops, as its Raster OP list shows them: a picture's fill
// mode byte, and the name.
const QList<QPair<int, const char *>> kRasterOps = {
    {0x05, "SRCCOPY (source)"},
    {0x06, "SRCPAINT (source OR dest)"},
    {0x07, "SRCAND (source AND dest)"},
    {0x08, "SRCINVERT (source XOR dest)"},
    {0x09, "SRCERASE (source AND NOT dest)"},
    {0x0A, "NOTSRCERASE (NOT (source OR dest))"},
    {0x0B, "MERGEPAINT (NOT source OR dest)"},
};

bool isPictureMode(int mode) { return mode >= 0x05 && mode <= 0x0B; }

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
  const QString title = field == Field::Fill      ? tr("Fill Color")
                        : field == Field::Picture ? tr("Image Properties")
                        : field == Field::Text    ? tr("Text Color")
                        : field == Field::Setting ? tr("Color")
                                                  : tr("Line Color");
  setWindowTitle(count > 1 ? tr("%1 [%2 items]").arg(title).arg(count) : title);
  openDlgs.append(this);

  // The pickers START from the color the element draws in now -- never
  // black, on which Qt's picker ignores every hue until its brightness
  // is raised. A fill that is not filled starts from the solid fill.
  const int startMode = SchColorDecode::colorMode(raw);
  if (startMode == kModeCustom) custom = SchColorDecode::rgbFromArgColor(raw);
  else if ((startMode == kModeDefault || isPictureMode(startMode)) &&
           (field == Field::Fill || field == Field::Picture))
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

  if (field == Field::Picture)
    blurbText = tr("Picture draws the picture, combined with what is under "
                   "it by the Raster OP. A color option draws the box in "
                   "that color instead; the picture is kept, and Picture "
                   "brings it back.");

  QLabel *blurb = new QLabel(blurbText, this);
  blurb->setWordWrap(true);

  // No wider than the rows below it: a wrapped label otherwise asks for
  // all the width it can get, and the dialog grows to give it.
  blurb->setMaximumWidth(440);
  layout->addWidget(blurb);

  // A Preferences color is not an object's: The Colors dialog says what
  // it is.
  if (field == Field::Setting) blurb->hide();

  group = new QButtonGroup(this);

  // A FILL has the registry references and calls the default "Not
  // Filled"; a line or text color is default-or-custom.
  if (field == Field::Picture) addPictureOption();
  if (field == Field::Fill || field == Field::Picture) {
    addOption(kModeDefault, tr("Not Filled"));
    addOption(kModeBackground, tr("Background Color"));
    addOption(kModeForeground, tr("Foreground Color"));
    addOption(kModeSolidFill, tr("Solid Fill Color"));
  } else if (field == Field::Setting) {
    addOption(kModeDefault, tr("Default Color"));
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

  if (field == Field::Picture) addPictureRows(layout);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons,
                   field == Field::Picture   ? QStringLiteral("image.props")
                   : field == Field::Setting ? QStringLiteral("color.prefs")
                                             : QStringLiteral("fill.color"));
  okBtn = buttons->button(QDialogButtonBox::Ok);
  layout->addWidget(buttons);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  connect(group, &QButtonGroup::idClicked, this, [this](int mode) {
    // Picture: the raster op its list shows.
    if (mode == kModePicture && ropCombo != nullptr) {
      raw = ropCombo->currentData().toInt() << 24;
      ropCombo->setEnabled(true);
      updtSwatches();
      updtPickState();
      return;
    }
    if (ropCombo != nullptr) ropCombo->setEnabled(false);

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

  // Select whichever option the element currently uses -- for a picture
  // drawn, Picture, with its raster op in the list.
  if (isPictureMode(startMode) && ropCombo != nullptr) {
    if (QAbstractButton *btn = group->button(kModePicture))
      btn->setChecked(true);
    ropCombo->setCurrentIndex(std::max(0, ropCombo->findData(startMode)));
    ropCombo->setEnabled(true);
  } else if (QAbstractButton *btn = group->button(startMode)) {
    btn->setChecked(true);
  }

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
    QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                       QSettings::IniFormat);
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

  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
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
      QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                         QSettings::IniFormat);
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
  QSettings         settings(Prefs::filePath(Prefs::SettingsFile::State),
                             QSettings::IniFormat);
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

void SchColorDlg::addPictureOption() {
  QWidget     *row    = new QWidget(this);
  QHBoxLayout *rowLay = new QHBoxLayout(row);
  rowLay->setContentsMargins(0, 0, 0, 0);

  QRadioButton *btn = new QRadioButton(tr("Picture"), row);
  group->addButton(btn, kModePicture);
  rowLay->addWidget(btn);
  rowLay->addStretch(1);

  rowLay->addWidget(new QLabel(tr("Raster OP:"), row));
  ropCombo = new QComboBox(row);
  for (const QPair<int, const char *> &op : kRasterOps)
    ropCombo->addItem(QString::fromLatin1(op.second), op.first);
  ropCombo->setEnabled(false); // until Picture is chosen
  rowLay->addWidget(ropCombo);

  connect(ropCombo, &QComboBox::currentIndexChanged, this, [this]() {
    if (group->checkedId() == kModePicture)
      raw = ropCombo->currentData().toInt() << 24;
  });

  layout()->addWidget(row);
}

void SchColorDlg::addPictureRows(QVBoxLayout *layout) {
  picInfo = new QLabel(this);
  picInfo->setTextFormat(Qt::RichText);
  picInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(picInfo);

  QHBoxLayout *row = new QHBoxLayout();
  row->addStretch(1);

  // Image... keeps the place and width; the height follows the new
  // picture's proportions, so a different shape is not squashed.
  QPushButton *imageBtn = new QPushButton(tr("&Image..."), this);
  imageBtn->setToolTip(tr("Put a picture from a file in this one's place"));
  row->addWidget(imageBtn);
  connect(imageBtn, &QPushButton::clicked, this, [this]() {
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Image"), QString(),
        tr("Images (*.png *.bmp *.jpg *.jpeg *.gif *.tif *.tiff *.ico "
           "*.svg);;All Files (*)"));
    if (path.isEmpty()) return;

    QByteArray bytes;
    QSize      pixels;
    QString    error;
    if (!SchItemRect::loadImageFile(path, bytes, pixels, error) ||
        pixels.isEmpty()) {
      qWarning().noquote() << "Canvas picture:" << error << "|"
                           << sch::app::logdetail::file(path, 16);
      QMessageBox::critical(this, tr("Image"),
                            tr("This file could not be read as an image:\n\n"
                               "%1\n\n%2")
                                .arg(QDir::toNativeSeparators(path), error));
      return;
    }

    // Converted and blended as Insert Image does ([Files] ConvertToPng
    // and BlendWithCanvas).
    Prefs prefs;
    prefs.load();
    if (prefs.convertToPng()) {
      const QByteArray png = SchItemRect::toPng(bytes);
      if (!png.isEmpty()) bytes = png;
    }
    if (prefs.blendWithCanvas() && SchItemRect::svgInPng(bytes).isEmpty() &&
        SchItemRect::hasTransparency(QImage::fromData(bytes))) {
      const QByteArray blended =
          SchItemRect::blendedPng(bytes, SchItemRect::matteColor());
      if (!blended.isEmpty()) bytes = blended;
    }

    picBytes        = bytes;
    picPixels       = pixels;
    const int width = std::max(1, picPlaced.width());
    picPlaced =
        QSize(width, std::max(1, static_cast<int>(std::lround(
                                     static_cast<double>(width) *
                                     pixels.height() / pixels.width()))));
    updtPictureInfo();
  });

  // Back to one unit per pixel, as the picture was placed.
  QPushButton *resetBtn = new QPushButton(tr("&Reset Size"), this);
  resetBtn->setToolTip(tr("One unit per pixel, as a picture is placed"));
  row->addWidget(resetBtn);
  connect(resetBtn, &QPushButton::clicked, this, [this]() {
    picPlaced = picPixels;
    updtPictureInfo();
  });

  // BMP, which QSpice stores for a pasted picture, or TIFF, as PNG: The
  // same pixels in a fraction of the bytes.
  convertBtn = new QPushButton(tr("Convert to &PNG"), this);
  convertBtn->setToolTip(tr("The same pixels as a PNG, much smaller"));
  row->addWidget(convertBtn);
  connect(convertBtn, &QPushButton::clicked, this, [this]() {
    const QByteArray png = SchItemRect::toPng(picBytes);
    if (png.isEmpty()) return;
    picBytes = png;
    updtPictureInfo();
  });

  // QSpice ignores transparency and shows the colors stored in clear
  // pixels.  Blended with its canvas color, the picture looks clear there.
  blendBtn = new QPushButton(tr("&Blend with Canvas Color"), this);
  blendBtn->setToolTip(
      tr("Make clear areas show QSpice's canvas color in QSpice"));
  row->addWidget(blendBtn);
  connect(blendBtn, &QPushButton::clicked, this, [this]() {
    const QByteArray png =
        SchItemRect::blendedPng(picBytes, SchItemRect::matteColor());
    if (png.isEmpty()) return;
    picBytes = png;
    updtPictureInfo();
  });

  layout->addLayout(row);
}

void SchColorDlg::setPicture(const QByteArray &bytes, QSize pixels,
                             QSize placed) {
  picBytes  = bytes;
  picPixels = pixels;
  picPlaced = placed;
  updtPictureInfo();
}

QByteArray SchColorDlg::pictureBytes() const {
  // An SVG picture's PNG follows the size it is placed at.
  const QByteArray redrawn = SchItemRect::svgPngFor(picBytes, picPlaced);
  return redrawn.isEmpty() ? picBytes : redrawn;
}

namespace {

QString bytesText(qsizetype bytes) {
  return QLocale().toString(static_cast<qlonglong>(bytes));
}

QString percent(int part, int whole) {
  if (whole <= 0) return QStringLiteral("?");
  return QLocale().toString(100.0 * part / whole, 'f', 0) + QLatin1Char('%');
}

} // namespace

void SchColorDlg::updtPictureInfo() {
  if (picInfo == nullptr) return;

  const QByteArray             bytes = pictureBytes();
  const SchItemRect::ImageInfo info  = SchItemRect::imageInfo(bytes);
  const bool                   isSvg = info.svgBytes > 0;

  QList<QPair<QString, QString>> rows;

  QString stored = info.format.isEmpty() ? tr("Unreadable") : info.format;
  if (isSvg) stored = tr("PNG drawn from an SVG");
  if (!info.pixels.isEmpty())
    stored += tr(", %1 x %2 pixels")
                  .arg(info.pixels.width())
                  .arg(info.pixels.height());
  if (info.depth > 0) stored += tr(", %1-bit").arg(info.depth);
  if (info.transparent) stored += tr(", with transparency");
  rows.append({tr("Stored as:"), stored});

  rows.append({tr("Size:"),
               tr("%1 bytes; %2 in the file as hex text")
                   .arg(bytesText(info.bytes), bytesText(info.bytes * 2))});

  if (isSvg) {
    rows.append(
        {tr("SVG:"),
         tr("%1 bytes (%2 compressed in the PNG); its own size "
            "%3 x %4")
             .arg(bytesText(info.svgBytes), bytesText(info.svgStoredBytes))
             .arg(info.svgSize.width())
             .arg(info.svgSize.height())});
    rows.append({tr("PNG for QSpice:"),
                 tr("%1 bytes, one pixel per unit at the size placed")
                     .arg(bytesText(info.bytes - info.svgStoredBytes))});
  }

  QString placed =
      tr("%1 x %2 units").arg(picPlaced.width()).arg(picPlaced.height());
  if (!picPixels.isEmpty())
    placed += tr("; %1 x %2 of its own size")
                  .arg(percent(picPlaced.width(), picPixels.width()),
                       percent(picPlaced.height(), picPixels.height()));
  rows.append({tr("Placed at:"), placed});

  if (info.matte.isValid())
    rows.append(
        {tr("Blended with:"),
         info.matte.rgb() == SchItemRect::matteColor().rgb()
             ? tr("%1, QSpice's canvas color").arg(info.matte.name())
             : tr("%1, not QSpice's canvas color now").arg(info.matte.name())});

  QString html = QStringLiteral("<table>");
  for (const QPair<QString, QString> &row : rows)
    html += QStringLiteral("<tr><td>%1</td><td style=\"padding-left:8px\">"
                           "%2</td></tr>")
                .arg(row.first.toHtmlEscaped(), row.second.toHtmlEscaped());
  html += QStringLiteral("</table>");
  picInfo->setText(html);

  if (convertBtn != nullptr)
    convertBtn->setEnabled(SchItemRect::needsPng(bytes));
  if (blendBtn != nullptr)
    blendBtn->setEnabled(
        !isSvg && info.transparent &&
        !(info.matte.isValid() &&
          info.matte.rgb() == SchItemRect::matteColor().rgb()));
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
    if (mode == kModeDefault &&
        (field == Field::Fill || field == Field::Picture)) {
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

bool SchColorDlg::chooseSetting(QWidget *parent, const QString &title,
                                const QColor &current, bool atDefault,
                                const QColor &defaultColor, QColor &chosen,
                                bool &toDefault) {
  // In QSpice's raw form: Custom is 0x00BBGGRR.  Never black to start
  // from where there is a choice -- see the constructor.
  QColor start = current.isValid() ? current : defaultColor;
  if (!start.isValid()) start = Qt::gray;
  const int raw =
      atDefault ? (kModeDefault << 24)
                : ((start.blue() << 16) | (start.green() << 8) | start.red());

  SchColorDlg dlg(Field::Setting, raw, defaultColor, 1, parent);
  dlg.setWindowTitle(title);
  if (dlg.exec() != QDialog::Accepted) return false;

  const int chosenRaw = dlg.rawColor();
  toDefault           = SchColorDecode::colorMode(chosenRaw) == kModeDefault;
  if (!toDefault) chosen = SchColorDecode::rgbFromArgColor(chosenRaw);
  return true;
}
