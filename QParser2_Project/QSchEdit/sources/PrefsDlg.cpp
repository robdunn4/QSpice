#include "PrefsDlg.h"

#include "DlgHelp.h"
#include "SchColorDlg.h"

#include <SchPrintDefaultsDlg.h>

#include <SettingsCatalog.h>
#include <SettingsFiles.h>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <cmath>
#include <memory>

// SchApp names used in this file.
namespace settings = sch::app::settings;

namespace {

// How a setting is shown.
enum class Ctl {
  Check,       // a checkbox; the label is its text
  Number,      // a number box, with the unit after it
  Color,       // a swatch that opens the color dialog
  ColorOrNone, // the same, with None beside it
  AutoColor,   // Automatic beside a swatch; the unit is Automatic's text
  Folder,      // a path with Browse... and Reset
  FolderClear, // a path with Browse... and Clear
  Keys,        // a drop-down of modifier keys
  Choice       // a drop-down of Row::choices
};

// One setting on a page, in the order shown (Robert, 2026-12-21: the
// draft's revision 2).  Ranges come from the catalog.
struct Row {
  const char *page;
  const char *group;
  const char *section;
  const char *key;
  Ctl         ctl;
  const char *label;
  const char *unit;
  const char *tip;
  int         decimals = 0;
  double      step     = 1.0;

  // Choice: "Value=Shown|Value=Shown|...", the value being what the
  // file holds.
  const char *choices = nullptr;
};

// clang-format off
const Row kRows[] = {
  {"General", "Folders", "Files", "StartupFolder", Ctl::Folder,
   "Startup folder:", "",
   "Where each new window starts working: Open and Save As for a new file "
   "start here until the window opens or saves a file elsewhere. Reset "
   "returns to Documents\\QSchEdit\\Projects."},
  {"General", "Folders", "CodeGen", "UserTemplateDir", Ctl::FolderClear,
   "Your code templates:", "",
   "A folder of your own C++ templates, offered after QSchEdit's own. "
   "Empty: None."},
  // The panels come here -- see the Show defaults group below.
  {"General", "Show defaults", "Grid", "Visible", Ctl::Check, "Grid", "",
   "Whether new windows show the grid. View > Show Grid in a window changes "
   "this too."},
  {"General", "Theme and text", "Display", "ScreenTheme", Ctl::Choice,
   "Screen theme:", "",
   "Light or Dark: The schematic and QSchEdit's windows. Follow Windows: As "
   "Windows shows apps.", 0, 1.0,
   "FollowWindows=Follow Windows|Light=Light|Dark=Dark"},
  {"General", "Theme and text", "Display", "NewTextSize", Ctl::Number,
   "Size of new text:", "",
   "Given to new text and net labels. Text already placed keeps its size.",
   2, 0.1},
  {"General", "Files", "Files", "MaxRecentFiles", Ctl::Number,
   "Recent files listed:", "", "How many files File > Open Recent lists."},
  {"General", "Files", "Files", "DropConfirmCount", Ctl::Number,
   "Ask before opening more than:", "dropped files (0: never ask)",
   "Dropping more schematics than this from Explorer asks first, since each "
   "opens in a window of its own. 0: Never ask."},
  {"General", "Pictures pasted or inserted", "Files", "ConvertToPng",
   Ctl::Check,
   "Convert BMP and TIFF pictures to PNG", "",
   "The same pixels in a fraction of the bytes."},
  {"General", "Pictures pasted or inserted", "Files", "BlendWithCanvas",
   Ctl::Check, "Blend clear areas with QSpice's canvas color", "",
   "QSpice ignores transparency and shows its canvas color there."},
  {"General", "Simulation options", "Simulation", "FastMath", Ctl::Check,
   "Use Fast Math (64-bit)", "",
   "Checked: 64-bit math. Unchecked: 80-bit math."},
  {"General", "Simulation options", "Files", "AutoDeleteRawFiles", Ctl::Check,
   "Delete a window's simulation results (.qraw, .qopraw) when it closes", "",
   "Only files this window's own simulations wrote are deleted."},

  {"Display", "Schematic", "Display", "ShowResistorOrientation", Ctl::Check,
   "Show resistor polarity mark", "",
   "A + beside each resistor's first pin shows which way round it is. QSpice "
   "has no such mark."},
  {"Display", "Schematic", "Display", "JumperWidthPixels", Ctl::Number,
   "Jumper width:", "pixels",
   "The line drawn across a Stuff With Jumper part.", 1, 0.5},
  {"Display", "Schematic", "Display", "JunctionRadiusLineWidths", Ctl::Number,
   "Junction dot size:", "line widths",
   "The junction dot's radius in default line widths. It scales with the "
   "drawing.", 1, 0.5},
  {"Display", "Operating-point tooltip", "Display", "ProbeTipFontScale",
   Ctl::Number, "Text size:", "times a net label at the current zoom",
   "1 draws the value the size of the net labels around it.", 2, 0.1},
  {"Display", "Operating-point tooltip", "Display", "ProbeTipMaxPoints",
   Ctl::Number, "Largest text size:", "points",
   "The value stops growing at this size however far you zoom in.", 1, 0.5},
  {"Display", "Operating-point tooltip", "Display", "ProbeTipDelayMs",
   Ctl::Number, "Shown after:", "milliseconds at rest",
   "How long the pointer must rest over a net before the value shows.", 0,
   50.0},
  {"Display", "Operating-point tooltip", "Display", "ProbeTipMovePixels",
   Ctl::Number, "Hidden after moving:", "pixels",
   "How far the pointer may drift before the value goes."},
  {"Display", "Zoom", "Zoom", "MinScale", Ctl::Number, "Zoom out as far as:",
   "view scale (1: one unit per pixel)",
   "The smallest view scale. At 1, one schematic unit is one screen pixel.", 3,
   0.01},
  {"Display", "Zoom", "Zoom", "MaxScale", Ctl::Number, "Zoom in as far as:",
   "view scale", "The largest view scale.", 1, 1.0},
  {"Display", "Grid", "Grid", "MinDevicePixels", Ctl::Number,
   "Hide grid points closer than:", "pixels",
   "As you zoom out, each tier of grid points (10, 100, and 1000 units apart) "
   "disappears when its points are this close on screen."},

  {"Mouse", "Selection keys", "Mouse", "AddToSelectionModifiers", Ctl::Keys,
   "Add to selection:", "",
   "Hold these keys while clicking or dragging to add to the selection."},
  {"Mouse", "Selection keys", "Mouse", "RemoveFromSelectionModifiers",
   Ctl::Keys, "Remove from selection:", "",
   "Hold these keys while clicking or dragging to remove from the selection."},
  {"Mouse", "Band selection", "Mouse", "InclusiveBandDirection", Ctl::Choice,
   "Touching selects when dragged:", "",
   "A band dragged this way selects everything it touches and is drawn "
   "solid. Dragged the opposite way, it selects only what it encloses and "
   "is drawn dashed.", 0, 1.0,
   "Down=Down|Up=Up|Left=Left|Right=Right"},
  {"Mouse", "Wheel", "Mouse", "WheelAction", Ctl::Choice, "The wheel:", "",
   "Ctrl+wheel does the other.", 0, 1.0,
   "Zoom=Zooms (Ctrl+wheel scrolls)|Scroll=Scrolls (Ctrl+wheel zooms)"},
  {"Mouse", "Wheel", "Mouse", "ReverseMouseWheel", Ctl::Check,
   "Reverse the zoom: Roll toward you to zoom in", "",
   "Taken from QSpice's setting the first time QSchEdit starts."},
  {"Mouse", "Wheel", "Mouse", "ShiftWheelPans", Ctl::Check,
   "Shift+wheel scrolls sideways", "",
   "Off: Shift+wheel works as the wheel does."},
  {"Mouse", "Wheel", "Mouse", "ZoomStepPercent", Ctl::Number,
   "Zoom per notch:", "percent",
   "How much one notch of the wheel zooms. A touchpad or a free-spinning "
   "wheel zooms in smaller steps.", 0, 5.0},
  {"Mouse", "Wheel", "Mouse", "ZoomToward", Ctl::Choice, "Zoom toward:", "",
   "Where the wheel zooms in and out. The point there stays where it is.", 0,
   1.0, "Pointer=The pointer|Center=The window's center"},
  {"Mouse", "Pointer", "Selection", "PickRadiusPixels", Ctl::Number,
   "Pick distance:", "pixels",
   "How near a click must be to a wire end, net anchor, or junction to pick "
   "that point instead of what's under the pointer."},
  {"Mouse", "Pointer", "Mouse", "DragThreshold", Ctl::Number,
   "A drag starts after:", "pixels (0: Windows' setting)",
   "How far the pointer must move with a button down before a click becomes "
   "a drag."},
  {"Mouse", "Pointer", "Mouse", "RightDragPans", Ctl::Check,
   "Right-drag pans the view, as a middle-drag does", "",
   "A right-click without moving still works as before: It ends a tool, "
   "cancels a drag, or opens a menu."},
  {"Mouse", "Edge panning", "Display", "EdgePanBand", Ctl::Number,
   "Edge band:", "pixels",
   "While you drag or place something, the view scrolls when the pointer "
   "comes this near its edge."},
  {"Mouse", "Edge panning", "Display", "EdgePanSpeed", Ctl::Number,
   "Fastest scroll:", "pixels per second",
   "How fast the view scrolls with the pointer at the very edge.", 0, 10.0},
};
// clang-format on

// The pages, by the name the catalog's rows use (Def::page), and the
// tab's title.
struct Page {
  const char *name;
  const char *title;
};
const Page kPages[] = {{"General", "General"},
                       {"Display", "Display"},
                       {"Mouse", "Mouse and Keyboard"},
                       {"Printing", "Printing"}};

// The modifier keys offered, as Prefs writes them.
const char *const kKeyChoices[] = {"Shift",      "Ctrl",      "Alt",
                                   "Ctrl+Shift", "Alt+Shift", "Ctrl+Alt"};

// QSchEdit_State.ini.
constexpr const char *kStateGroup    = "PrefsDlg";
constexpr const char *kGeometryKey   = "Geometry";
constexpr const char *kPageKey       = "Page";
constexpr int         kDefaultWidth  = 640;
constexpr int         kDefaultHeight = 560;

QString tr(const char *text) {
  return QCoreApplication::translate("PrefsDlg", text);
}

// A color button: Its face is the color.
void paintSwatch(QToolButton *button, const QColor &color) {
  button->setStyleSheet(
      QStringLiteral("QToolButton { background: %1; border: 1px solid #777; }"
                     "QToolButton:disabled { border: 1px solid #bbb; }")
          .arg(color.isValid() ? color.name(QColor::HexArgb)
                               : QStringLiteral("transparent")));
}

// A color in QSpice's raw form for SchColorDlg (custom: 0x00BBGGRR), and
// back.
int rawFromColor(const QColor &color) {
  return (color.blue() << 16) | (color.green() << 8) | color.red();
}
QColor colorFromRaw(int raw) {
  return QColor(raw & 0xFF, (raw >> 8) & 0xFF, (raw >> 16) & 0xFF);
}

// A row with a control and the unit after it.
QWidget *withUnit(QWidget *control, const char *unit) {
  QWidget     *row    = new QWidget;
  QHBoxLayout *layout = new QHBoxLayout(row);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(control);
  if (unit != nullptr && *unit != '\0') layout->addWidget(new QLabel(tr(unit)));
  layout->addStretch();
  return row;
}

} // namespace

PrefsDlg::PrefsDlg(const Prefs &current, const Hooks &dlgHooks, QWidget *parent)
    : QDialog(parent), hooks(dlgHooks), catalog(Prefs::catalog()),
      edited(current), original(current) {
  setWindowTitle(tr("General Settings"));
  setSizeGripEnabled(true);

  if (hooks.loadPanels) panels = hooks.loadPanels();
  originalPanels = panels;

  QVBoxLayout *layout = new QVBoxLayout(this);
  tabs                = new QTabWidget(this);
  layout->addWidget(tabs);

  for (const Page &pageInfo : kPages) {
    const char  *pageName   = pageInfo.name;
    QWidget     *page       = new QWidget;
    page->setObjectName(QString::fromLatin1(pageName)); // for Reset Page
    QVBoxLayout *pageLayout = new QVBoxLayout(page);

    QGroupBox   *group     = nullptr;
    QFormLayout *form      = nullptr;
    const char  *groupName = nullptr;

    for (const Row &row : kRows) {
      if (qstrcmp(row.page, pageName) != 0) continue;

      const Prefs::Setting *setting = settingFor(row.section, row.key);
      if (setting == nullptr) continue;

      if (groupName == nullptr || qstrcmp(groupName, row.group) != 0) {
        groupName = row.group;
        group     = new QGroupBox(tr(row.group));
        form      = new QFormLayout(group);
        pageLayout->addWidget(group);

        // The panels, first in Show defaults: Window state, not catalog
        // settings.  A note first says where they come from.
        if (qstrcmp(row.group, "Show defaults") == 0) {
          QLabel *note = new QLabel(
              tr("What each new window shows. A change made in a window, such "
                 "as View > Show Grid, is remembered here for the next one."));
          note->setWordWrap(true);
          // Allowed to grow: A wrapped label in a form otherwise keeps the
          // height of one width and clips its last line at another.
          note->setSizePolicy(QSizePolicy::Preferred,
                              QSizePolicy::MinimumExpanding);
          form->addRow(note);

          const char *const names[] = {"Symbol && IP Browser",
                                       "Symbol Properties", "Toolbars",
                                       "Status bar"};
          for (const char *name : names) {
            QCheckBox *box = new QCheckBox(tr(name));
            box->setToolTip(tr("Whether new windows show it. The View menu in "
                               "a window changes this too."));
            form->addRow(box);
            panelBoxes.append(box);
            connect(box, &QCheckBox::toggled, this, [this]() {
              panels.symBrowser = panelBoxes.at(0)->isChecked();
              panels.symProps   = panelBoxes.at(1)->isChecked();
              panels.toolbars   = panelBoxes.at(2)->isChecked();
              panels.statBar    = panelBoxes.at(3)->isChecked();
            });
          }
          fields.append({QString::fromLatin1(pageName), [this]() {
                           const bool shown[] = {
                               panels.symBrowser, panels.symProps,
                               panels.toolbars, panels.statBar};
                           for (int i = 0; i < panelBoxes.size(); ++i) {
                             const QSignalBlocker block(panelBoxes.at(i));
                             panelBoxes.at(i)->setChecked(shown[i]);
                           }
                         }});
        }
      }

      const QString tip = tr(row.tip);
      Field         field;
      field.page = QString::fromLatin1(pageName);

      switch (row.ctl) {
      case Ctl::Check: {
        QCheckBox *box = new QCheckBox(tr(row.label));
        box->setToolTip(tip);
        form->addRow(box);
        connect(box, &QCheckBox::toggled, this,
                [this, setting](bool on) { setting->set(edited, on); });
        field.show = [this, setting, box]() {
          const QSignalBlocker block(box);
          box->setChecked(setting->get(edited).toBool());
        };
        break;
      }

      case Ctl::Number: {
        QDoubleSpinBox *spin = new QDoubleSpinBox;
        spin->setDecimals(row.decimals);
        spin->setRange(setting->def.min, setting->def.max);
        spin->setSingleStep(row.step);
        spin->setToolTip(tip);
        form->addRow(tr(row.label), withUnit(spin, row.unit));
        const bool whole = setting->def.kind == settings::Kind::Int;
        connect(spin, &QDoubleSpinBox::valueChanged, this,
                [this, setting, whole](double value) {
                  setting->set(edited, whole ? QVariant(static_cast<int>(
                                                   std::lround(value)))
                                             : QVariant(value));
                });
        field.show = [this, setting, spin]() {
          const QSignalBlocker block(spin);
          spin->setValue(setting->get(edited).toDouble());
        };
        break;
      }

      case Ctl::Color:
      case Ctl::ColorOrNone:
      case Ctl::AutoColor: {
        QWidget     *box    = new QWidget;
        QHBoxLayout *boxRow = new QHBoxLayout(box);
        boxRow->setContentsMargins(0, 0, 0, 0);

        // Automatic, or None: Beside the swatch.  Its text is the row's
        // unit for Automatic.
        QCheckBox *other = nullptr;
        if (row.ctl == Ctl::AutoColor) other = new QCheckBox(tr(row.unit));
        if (row.ctl == Ctl::ColorOrNone) other = new QCheckBox(tr("None"));
        if (other != nullptr) {
          other->setToolTip(tip);
          boxRow->addWidget(other);
        }

        QToolButton *swatch = new QToolButton;
        swatch->setFixedSize(46, 22);
        swatch->setToolTip(tip);
        boxRow->addWidget(swatch);
        boxRow->addStretch();
        form->addRow(tr(row.label), box);

        const Ctl    ctl      = row.ctl;
        const QColor defColor = QColor(setting->def.defaultValue.toString());

        // The setting's text: "#rrggbb", "auto", or "none".
        const auto textOf = [ctl](const QColor &color, bool otherOn) {
          if (ctl == Ctl::AutoColor && otherOn) return QStringLiteral("auto");
          if (ctl == Ctl::ColorOrNone)
            return otherOn ? QStringLiteral("none") : Prefs::colorText(color);
          return color.name();
        };

        // The swatch keeps the last color chosen while Automatic or None
        // is on, so turning it off again brings that color back.  An
        // Automatic one starts as black text on a white background.
        const bool background = qstrcmp(row.key, "ProbeTipBackColor") == 0;
        QColor     start = background ? QColor(Qt::white) : QColor(Qt::black);
        if (defColor.isValid()) start = defColor;
        const std::shared_ptr<QColor> shown = std::make_shared<QColor>(start);

        field.show = [this, setting, swatch, other, ctl, shown, defColor]() {
          const QString text = setting->get(edited).toString().trimmed();
          bool          on   = false;
          if (ctl == Ctl::AutoColor)
            on =
                text.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0 ||
                !QColor(text).isValid();
          if (ctl == Ctl::ColorOrNone)
            on = text.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0;
          if (!on) {
            const QColor color = (ctl == Ctl::ColorOrNone)
                                     ? Prefs::colorFromText(text, defColor)
                                     : QColor(text);
            if (color.isValid()) *shown = color;
          }
          if (other != nullptr) {
            const QSignalBlocker block(other);
            other->setChecked(on);
          }
          swatch->setEnabled(!on);
          paintSwatch(swatch, *shown);
        };

        if (other != nullptr)
          connect(other, &QCheckBox::toggled, this,
                  [this, setting, swatch, shown, textOf](bool on) {
                    swatch->setEnabled(!on);
                    setting->set(edited, textOf(*shown, on));
                  });

        connect(swatch, &QToolButton::clicked, this,
                [this, setting, swatch, shown, textOf, defColor, other]() {
                  // Default in the color dialog is this setting's default.
                  int chosen = 0;
                  if (!SchColorDlg::choose(this, SchColorDlg::Field::Line,
                                           rawFromColor(*shown), defColor,
                                           chosen))
                    return;
                  // Default: The setting's own, if it has one.
                  if ((chosen >> 24) != 0x01) *shown = colorFromRaw(chosen);
                  else if (defColor.isValid()) *shown = defColor;
                  paintSwatch(swatch, *shown);
                  setting->set(edited, textOf(*shown, other != nullptr &&
                                                          other->isChecked()));
                });
        break;
      }

      case Ctl::Folder:
      case Ctl::FolderClear: {
        QWidget     *box    = new QWidget;
        QHBoxLayout *boxRow = new QHBoxLayout(box);
        boxRow->setContentsMargins(0, 0, 0, 0);
        QLineEdit *path = new QLineEdit;
        path->setMinimumWidth(300);
        path->setToolTip(tip);
        QPushButton *browse = new QPushButton(tr("Browse..."));
        QPushButton *reset =
            new QPushButton(row.ctl == Ctl::Folder ? tr("Reset") : tr("Clear"));
        boxRow->addWidget(path, 1);
        boxRow->addWidget(browse);
        boxRow->addWidget(reset);
        form->addRow(tr(row.label), box);

        connect(path, &QLineEdit::textEdited, this,
                [this, setting](const QString &text) {
                  setting->set(edited, text);
                });
        field.show = [this, setting, path]() {
          const QSignalBlocker block(path);
          path->setText(
              QDir::toNativeSeparators(setting->get(edited).toString()));
        };
        const std::function<void()> show = field.show;
        connect(browse, &QPushButton::clicked, this,
                [this, setting, path, show]() {
                  const QString chosen = QFileDialog::getExistingDirectory(
                      this, tr("Choose a Folder"), path->text());
                  if (chosen.isEmpty()) return;
                  setting->set(edited, QDir::toNativeSeparators(chosen));
                  show();
                });
        const bool clear = row.ctl == Ctl::FolderClear;
        connect(reset, &QPushButton::clicked, this,
                [this, setting, show, clear]() {
                  setting->set(edited, clear ? QVariant(QString())
                                             : setting->def.defaultValue);
                  show();
                });
        break;
      }

      case Ctl::Choice: {
        QComboBox *combo = new QComboBox;
        combo->setToolTip(tip);
        for (const QString &choice :
             QString::fromLatin1(row.choices).split(QLatin1Char('|'))) {
          const qsizetype eq = choice.indexOf(QLatin1Char('='));
          combo->addItem(tr(qPrintable(choice.mid(eq + 1))), choice.left(eq));
        }
        form->addRow(tr(row.label), withUnit(combo, ""));
        connect(combo, &QComboBox::currentIndexChanged, this,
                [this, setting, combo](int index) {
                  setting->set(edited, combo->itemData(index));
                });
        field.show = [this, setting, combo]() {
          const QSignalBlocker block(combo);
          // The setting's word, written as the file writes it.
          const int index = combo->findData(setting->get(edited));
          combo->setCurrentIndex(index < 0 ? 0 : index);
        };
        break;
      }

      case Ctl::Keys: {
        QComboBox *combo = new QComboBox;
        combo->setToolTip(tip);
        for (const char *choice : kKeyChoices)
          combo->addItem(QString::fromLatin1(choice));
        form->addRow(tr(row.label), withUnit(combo, ""));
        connect(combo, &QComboBox::currentTextChanged, this,
                [this, setting](const QString &text) {
                  setting->set(edited, text);
                });
        field.show = [this, setting, combo]() {
          const QSignalBlocker block(combo);
          const QString        text = setting->get(edited).toString();
          // A combination written by hand is offered as it is.
          if (combo->findText(text) < 0) combo->addItem(text);
          combo->setCurrentText(text);
        };
        break;
      }
      }

      fields.append(field);
    }

    // The keyboard's settings are a dialog of their own (ShortcutsDlg),
    // opened from here as well as from the menu.
    if (qstrcmp(pageName, "Mouse") == 0 && hooks.openShortcuts) {
      QGroupBox   *keys       = new QGroupBox(tr("Keyboard"));
      QHBoxLayout *keysRow    = new QHBoxLayout(keys);
      QPushButton *keysButton = new QPushButton(tr("Keyboard Shortcuts..."));
      keysButton->setToolTip(
          tr("Every command's shortcuts in schematics and in symbols. Also "
             "on the Preferences menu."));
      keysRow->addWidget(keysButton);
      keysRow->addStretch();
      pageLayout->addWidget(keys);
      connect(keysButton, &QPushButton::clicked, this,
              [this]() { hooks.openShortcuts(this); });
    }

    // Printing: SchOutput's panel, which does its own reading and
    // writing.  Without the hook there is no such page.
    if (qstrcmp(pageName, "Printing") == 0) {
      if (!hooks.makePrintPanel) {
        delete page;
        continue;
      }
      printPanel = hooks.makePrintPanel(page);
      pageLayout->addWidget(printPanel);
    }

    pageLayout->addStretch();
    tabs->addTab(page, tr(pageInfo.title));
  }

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply,
      this);
  QPushButton *resetPage =
      buttons->addButton(tr("Reset Page"), QDialogButtonBox::ResetRole);
  QPushButton *resetAll =
      buttons->addButton(tr("Reset All"), QDialogButtonBox::ResetRole);
  resetPage->setToolTip(tr("This page's settings back to their defaults. "
                           "Nothing is saved until OK or Apply."));
  resetAll->setToolTip(tr("Every setting back to its default. Nothing is "
                          "saved until OK or Apply."));
  dlghelp::addHelp(this, buttons, QStringLiteral("preferences"));
  layout->addWidget(buttons);

  connect(resetPage, &QPushButton::clicked, this,
          [this]() { reset(tabs->currentWidget()->objectName()); });
  connect(resetAll, &QPushButton::clicked, this,
          [this]() { reset(QString()); });
  connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this,
          &PrefsDlg::apply);
  connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
    apply();
    accept();
  });
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  for (const Field &field : fields) field.show();
  restoreState();
}

PrefsDlg::~PrefsDlg() { saveState(); }

const Prefs::Setting *PrefsDlg::settingFor(const char *section,
                                           const char *key) const {
  for (const Prefs::Setting &setting : catalog)
    if (qstrcmp(setting.def.section, section) == 0 &&
        qstrcmp(setting.def.key, key) == 0)
      return &setting;
  return nullptr;
}

void PrefsDlg::reset(const QString &page) {
  for (const Prefs::Setting &setting : catalog) {
    if (*setting.def.page == '\0') continue; // not in the dialog
    if (!page.isEmpty() && page != QLatin1String(setting.def.page)) continue;
    setting.set(edited, setting.def.defaultValue);
  }
  if (page.isEmpty() || page == QLatin1String("General")) panels = Panels();
  if ((page.isEmpty() || page == QLatin1String("Printing")) &&
      printPanel != nullptr)
    printPanel->restoreDefaults();

  for (const Field &field : fields)
    if (page.isEmpty() || field.page == page) field.show();
}

void PrefsDlg::apply() {
  bool changed = false;

  for (const Prefs::Setting &setting : catalog) {
    if (*setting.def.page == '\0') continue;
    const QVariant now = setting.get(edited);
    if (now == setting.get(original)) continue;

    QSettings file(Prefs::filePath(setting.file), QSettings::IniFormat);
    settings::write(file, setting.def, now);
    file.sync();
    changed = true;
  }

  if (!(panels == originalPanels)) {
    if (hooks.savePanels) hooks.savePanels(panels);
    changed = true;
  }

  // Read again by each window's next Print: Nothing to tell them.
  if (printPanel != nullptr && printPanel->changed()) printPanel->save();

  original       = edited;
  originalPanels = panels;
  if (changed && hooks.applied) hooks.applied();
}

bool PrefsDlg::unapplied() const {
  if (!(panels == originalPanels)) return true;
  if (printPanel != nullptr && printPanel->changed()) return true;
  for (const Prefs::Setting &setting : catalog) {
    if (*setting.def.page == '\0') continue; // not in the dialog
    if (setting.get(edited) != setting.get(original)) return true;
  }
  return false;
}

void PrefsDlg::reject() {
  if (unapplied() && !dlghelp::confirmDiscard(this, windowTitle())) return;
  QDialog::reject();
}

void PrefsDlg::restoreState() {
  resize(kDefaultWidth, kDefaultHeight);

  QSettings state(Prefs::filePath(Prefs::SettingsFile::State),
                  QSettings::IniFormat);
  state.beginGroup(QLatin1String(kStateGroup));
  const QByteArray saved = state.value(kGeometryKey).toByteArray();
  if (!saved.isEmpty()) restoreGeometry(saved);
  tabs->setCurrentIndex(
      qBound(0, state.value(kPageKey, 0).toInt(), tabs->count() - 1));
  state.endGroup();
}

void PrefsDlg::saveState() const {
  QSettings state(Prefs::filePath(Prefs::SettingsFile::State),
                  QSettings::IniFormat);
  state.beginGroup(QLatin1String(kStateGroup));
  state.setValue(kGeometryKey, saveGeometry());
  state.setValue(kPageKey, tabs->currentIndex());
  state.endGroup();
}
