#include "MainWin.h"
#include "ui_MainWin.h"

#include <QActionGroup>
#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QCursor>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QLockFile>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPair>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUndoStack>
#include <QUrl>
#include <cmath>
#include <numbers>

#include <cstdlib>
#include <utility>

#include <CodeTemplate.h>
#include <IpcSimRun.h>
#include <IpcViewer.h>
#include <LookupMerge.h>
#include <NetlistHighlighter.h>
#include <NetlistRun.h>
#include <ProgAttr.h>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QSpiceInstall.h>
#include <QSpicePrefs.h>
#include <QSpiceStyle.h>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <RenderStyle.h>
#include <SchConnDump.h>
#include <SchNetModel.h>
#include <SchPrint.h>
#include <SchPrintDefaultsDlg.h>
#include <SchPrintDlg.h>
#include <SchRecordRules.h>
#include <SchTextLayout.h> // SchRawText
#include <SelHiLiteItem.h>
#include <SpiceDirectives.h>

#include "AddRemElemsCmd.h"
#include "AppInstances.h"
#include "AutoSymbol.h"
#include "AutoSymbolDlg.h"
#include "BomWin.h"
#include "ClipInspectDlg.h"
#include "CodeGenDlg.h"
#include "ComponentBar.h"
#include "DlgHelp.h"
#include "DllBlock.h"
#include "DllTools.h"
#include "DllToolsDlg.h"
#include "HierEntryDlg.h"
#include "LookupMergeCmd.h"
#include "ModelText.h"
#include "NetlistDeps.h"
#include "NewFileDlg.h"
#include "OutputPnl.h"
#include "PaneTitleBar.h"
#include "ParentSchDlg.h"
#include "PlaceIcons.h"
#include "PrefsDlg.h"
#include "SchBuiltIns.h"
#include "SchClpbrd.h"
#include "SchColorDlg.h"
#include "SchConnect.h"
#include "SchEditText.h"
#include "SchLookup.h"
#include "SchOmittedDlg.h"
#include "ShortcutsDlg.h"
#include "SymFolders.h"
#include "SymHierBlockCmd.h"
#include "SymIpPnl.h"
#include "SymPinAssocDlg.h"
#include "SymPinNdxCmd.h"
#include "SymPinRefs.h"
#include "SymPreview.h"
#include "SymPropsPnl.h"
#include "ToolIcons.h"
#include "Version.h"

#include <AboutBox.h>
#include <AppIcon.h>
#include <AppLog.h>
#include <DocRead.h>
#include <HierOpen.h>
#include <LogDetail.h>
#include <SchHierBlock.h>
#include <SettingsFiles.h>
#include <WindowGeometry.h>

#include <functional>

// From QParser2_Shared (referenced as a separate project/library; never
// modified by this project -- see notes on the wrapper-layer split).
#include <ItemCmp.h>
#include <ItemLib.h>
#include <ItemTreeIO.h>

#include <ItemSym.h>
#include <ItemText.h>
#include <ItemType.h>
#include <NetlistRun.h>
#include <SchItemBase.h>
#include <SchItemComp.h>
#include <SchItemJunction.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchItemText.h>
#include <SchItemWire.h>
#include <SchRefDes.h>
#include <SchScene.h>
#include <SchStringDecode.h>
#include <SchTreeBuilder.h>

#include "PropMenu.h"
#include "RevertCmd.h"
#include "SchHelp.h"
#include "SchItemMove.h"
#include "SchLibFileDlg.h"
#include "SchProbe.h"
#include "SchTool.h"
#include "SchToolLaunch.h"
#include "SelGuide.h"
#include "SelGuideDlg.h"
#include "SetStuffCmd.h"
#include "SetSymFieldCmd.h"
#include "StdValueDlg.h"
#include "TextViewWin.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// SchOutput names used in this file.
using sch::output::SchPrint;
using sch::output::SchPrintDefaultsPanel;
using sch::output::SchPrintDlg;
using sch::output::SchPrintSettings;

// SchRender names used in this file.
using sch::render::RenderStyle;
using sch::render::SchItemBase;
using sch::render::SchItemComp;
using sch::render::SchItemJunction;
using sch::render::SchItemPin;
using sch::render::SchItemRect;
using sch::render::SchItemText;
using sch::render::SchItemWire;
using sch::render::SchRawText;
using sch::render::SelHiLiteStyle;
namespace SchTreeBuilder = sch::render::SchTreeBuilder;

// SchApp names used in this file.
using sch::app::showAbout;
namespace logdetail = sch::app::logdetail;
namespace errordlg  = sch::app::errordlg;

// SchLink names used throughout this file.
namespace ipcmsg = sch::link::ipcmsg;
using sch::link::IpcSimRun;
using sch::link::IpcViewer;
using sch::link::NetlistRun;

namespace {

// A component hotkey's id in Keyboard Shortcuts: This and the file name.
constexpr const char *kBuiltInIdPrefix = "ComponentHotkey:";

// A command's name for a message: "Add Text", without '&', "..." or
// the key after a tab.
QString commandName(const QAction *act) {
  QString text = act->text().section(QLatin1Char('\t'), 0, 0);
  text.remove(QLatin1Char('&'));
  if (text.endsWith(QStringLiteral("..."))) text.chop(3);
  return text.trimmed();
}

// NetlistRun's temporary copies are named after THIS program, so each
// program sweeps up only its own leftovers.
// For the diagnostic log: "| line 12: "<text>"" -- line `line` (from 1)
// of the file at `path` -- or nothing when `line` is 0 or not there.
QString failingLine(const QString &path, int line) {
  if (line <= 0) return QString();
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return QString();
  for (int at = 1; !file.atEnd(); ++at) {
    const QByteArray text = file.readLine();
    if (at == line)
      return QStringLiteral("| line %1: ").arg(line) +
             logdetail::quoted(QString::fromUtf8(text).trimmed());
  }
  return QString();
}

QString netlistTempPrefix() {
  return QStringLiteral("~%1_").arg(QString::fromLatin1(Version::kProgramName));
}
// The least the document and the Output panel are each given when the
// panel is shown -- see applyOutputHeight().
constexpr int kMinDocHeight    = 100;
constexpr int kMinOutputHeight = 50;

// A first viewer, with no rectangle saved, opens over this window,
// offset by this much.
constexpr int kViewerOffset = 40;

// Dynamic property key holding the document's undecorated display name
// ("Untitled", "amp.qsch") -- the window title is built from it.
constexpr const char *kBaseTabLblProp = "baseTabLbl";

// Set on a view whose file had records left out on load (SchRecordRules):
// it stays modified, even after Revert, until it is saved.
constexpr const char *kOmittedOnLoadProp = "omittedOnLoad";

// Set on a view holding a QSpice demo (File > Open Demo) until it is
// saved somewhere else: Save acts as Save As, so the installation's copy
// is never written to.
constexpr const char *kDemoProp = "demoDoc";

// How far a window opened FROM another one is offset from it, so the
// new one does not land exactly on top and look like nothing happened.
constexpr int kCascadeOffset = 30;
} // namespace

MainWin::MainWin(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWin) {
  ui->setupUi(this);

  schPrint = std::make_unique<SchPrint>(
      Prefs::filePath(Prefs::SettingsFile::Preferences));

  // QSpice's own colors and CAD settings are already loaded: main()
  // verifies the installation before this window exists, and reading
  // the registry is part of that. Loading them again here would be a
  // second, unchecked read of the same key.

  prefs.load();

  // Prefs::dragThreshold() for every press-or-drag decision.
  applyDragThreshold();

  // The Startup folder made now if it is missing (Robert, 2026-12-21),
  // so it is there to find before the first Save As -- and the window's
  // working folder to begin with.
  workingFolder = startupFolder();

  // Push the highlight color into the header-only template that draws
  // it -- the item classes have no route back to this Prefs object.
  SelHiLiteStyle::color      = prefs.selHiLiteColor();
  SelHiLiteStyle::markColor  = prefs.partMarkColor();
  SelHiLiteStyle::flashColor = prefs.selFlashColor();

  // The symbol preview has no Prefs of its own; the schematic views take
  // the wheel's direction from theirs (SchView::viewOptions()).
  SymPreview::reverseWheel = prefs.reverseMouseWheel();
  rebuildRecentFilesMenu();

  // Reflect whatever the INI file specified (which may differ from
  // MainWin.ui's static defaults) before any tab is created, so the
  // first tab's initial paint already matches.
  ui->actShowGrid->setChecked(prefs.gridVisible());

  setWindowTitle(QString::fromStdString(Version::winTitleStr()));

  // Findable by the other instances -- see AppInstances.
  AppInstances::markWindow(this);

  // Files dragged in from Explorer are accepted on the schematic canvas
  // only (SchView), not over the panels or toolbars.
  // Both carry the program name, taken from ONE place rather than typed
  // into the .ui twice -- where a rename would leave them disagreeing.
  const QString appName = QString::fromStdString(Version::kProgramName);

  ui->actAbout->setText(tr("&About %1").arg(appName));
  ui->actHelpDoc->setText(tr("%1 &Help").arg(appName));

  // Help, however it is asked for -- a dialog's Help button, F1 -- opens
  // a page of QSchEdit_Help in the web browser (SchCore's
  // SchHelpRequest.h), as QSchView's does. Set before any dialog is
  // made: a dialog shows its Help button only if help is offered. Once
  // per program; every window is a process of its own.
  sch::core::setHelpHandler(
      [this](const QString &helpId) { showHelp(helpId); });

  // F1 opens the page for where it is pressed (SchApp's ContextHelp.h):
  // the focused pane's, or a dialog's, else the contents. It is shown on
  // Help > QSchEdit Help, but handled by the F1Filter, which also takes
  // it inside dialogs.
  setProperty(sch::app::kHelpIdProperty, QStringLiteral("main.window"));
  sch::app::F1Filter::install();
  ui->actHelpDoc->setShortcut(QKeySequence::HelpContents);
  connect(ui->actHelpDoc, &QAction::triggered, this, &MainWin::onHelp);

  // Their icons are Windows' standard ones, by theme name in the .ui:
  // help-browser (a question mark) and help-about (an "i"). Qt draws
  // those from Windows' icon font; elsewhere applyFallbackIcons() fills
  // in.
  //
  // Help is then given Windows' CIRCLED question mark, to match About's
  // circled "i": glyph E9CE in Segoe Fluent Icons / MDL2 Assets. No theme
  // name maps to it -- help-browser draws a bare "?" -- but Qt's Windows
  // icon engine takes a one-character name as the glyph itself. Where
  // there is no such glyph, help-browser stays.
  const QIcon helpIcon = QIcon::fromTheme(QString(QChar(0xE9CE)));
  if (!helpIcon.isNull()) ui->actHelpDoc->setIcon(helpIcon);

  // General Settings gets Windows' gear, its usual sign for settings:
  // Glyph E713 (Setting), the same way.  Where there is none,
  // preferences-system stays.
  const QIcon gearIcon = QIcon::fromTheme(QString(QChar(0xE713)));
  if (!gearIcon.isNull()) ui->actPrefs->setIcon(gearIcon);

  // Compilers and Editors gets Windows' Code glyph (E943, angle brackets)
  // and Keyboard Shortcuts its keyboard (E765, KeyboardClassic), the same
  // way (Robert, 2026-12-24).  Where there are none, the theme's
  // applications-development and input-keyboard stay.
  const QIcon codeIcon = QIcon::fromTheme(QString(QChar(0xE943)));
  if (!codeIcon.isNull()) ui->actDllTools->setIcon(codeIcon);
  const QIcon keyboardIcon = QIcon::fromTheme(QString(QChar(0xE765)));
  if (!keyboardIcon.isNull()) ui->actKeyboardShortcuts->setIcon(keyboardIcon);

  applyFallbackIcons();
  createRunIcons();
  createToolIcons();
  createCentralWidgets();
  symIpPnl->setZoomActions(ui->actZoomToFit, ui->actZoomIn, ui->actZoomOut);
  createStatBar();
  connectSignals();
  addDebugMenu(); // Debug builds only
  addOffMenuActs();
  connectSymbolActs();
  showBomButtonText();

  // Every command now exists, with its built-in shortcut: the user's
  // overrides on top -- and the Run button's tooltip, which shows its
  // key, made again.
  setDefaultShortcuts();
  applyShortcutOverrides();
  showRunState(simRun != nullptr);

  // Follow Windows: The screen's theme follows Windows' light or dark
  // apps as they change (Robert, 2026-12-24).  Not under Themes' preview:
  // Done once it closes.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
          [this]() {
            if (prefs.screenThemeChoice() !=
                sch::app::themes::ScreenChoice::FollowWindows)
              return;
            if (colorPrefsDlg != nullptr) {
              prefsReloadDeferred = true;
              return;
            }
            applyPrefsToDrawing();
          });
#endif

  // What only one kind of document has: hidden in the other -- menus,
  // toolbars and shortcuts alike. See updtActsForCurrTab().
  schOnlyActs = {
      ui->actAddWire,        ui->actPlaceGnd,       ui->actPlaceNetName,
      ui->actPlaceBusTap,    ui->actHierEntry,      ui->actOpenParent,
      ui->actRunSim,         ui->actViewNetlist,    ui->actRecomputeOp,
      ui->actSuspendOp,      ui->actHideRefDes,     ui->actReopenWaveformViewer,
      ui->actViewSymIpBrwsr, ui->actInteractiveBom, ui->actRenumberRefs,
  };
  symOnlyActs = {ui->actSymPin, ui->actSymOverlapPins,
                 ui->actSymCopyToClipboard};

  // Align and Distribute move components, which a symbol has none of
  // (Robert, 2026-12-24): Their submenus and commands hidden with a
  // symbol, and the Arrange toolbar too (applyCompBar()).
  // Stuffing: Components only (Robert, 2026-12-25).
  schOnlyActs.append(ui->actDoNotStuff);
  schOnlyActs.append(ui->actStuffJumper);
  schOnlyActs.append(ui->menuAlign->menuAction());
  schOnlyActs.append(ui->menuDistribute->menuAction());
  for (const QPair<QAction *, arrange::Op> &act : arrangeActs())
    schOnlyActs.append(act.first);

  // A symbol has no simulation, so no Output panel; and the Debug menu's
  // connectivity tools are a sheet's (Robert, 2026-12-03).  The menu
  // itself shows for symbols too, for Inspect Clipboard.
  schOnlyActs.append(ui->actViewOutput);
  for (const char *name : {"actDumpConnectivity", "actReAnchorNets"})
    if (QAction *act = findChild<QAction *>(QLatin1String(name)))
      schOnlyActs.append(act);

  // The built-in symbol library, with a command per file for its
  // hotkey: After the commands' own shortcuts, which a default hotkey
  // gives way to.  Read again by Reload Built-ins (reloadBuiltIns()).
  {
    loadBuiltIns();

    // QSpice's installation folders -- [SymbolBrowser] in QSchEdit.ini
    // -- then the user's own. {QSpice} is the installation main() already
    // located; if QSpice was not found (a Debug build carrying on anyway),
    // those folders come out empty and are quietly skipped.
    QList<SymFolders::Source> sources;
    for (const Prefs::BrowserFolder &folder : prefs.browserFolders())
      sources.append(
          {folder.label, Prefs::expandBrowserPath(
                             folder.path, sch::link::install::installPath())});

    QStringList folderWarnings = SymFolders::loadInstalled(sources);
    folderWarnings +=
        SymFolders::loadUser(sch::link::prefs::userSymbolDirectories());

    for (const QString &warning : folderWarnings)
      qWarning().noquote() << warning;

    // Where the selection guides find a library named without a path:
    // QUX.exe's folder, beside QSpice's part catalogs -- see SelGuide.
    const QString quxExe = sch::link::install::quxExePath();
    if (!quxExe.isEmpty())
      for (const QString &warning :
           SelGuide::load(QFileInfo(quxExe).absolutePath()))
        qWarning().noquote() << warning;

    // Records left out of library symbols (SchRecordRules): one dialog
    // for all of them, once the window is up.
    QTimer::singleShot(0, this,
                       [this]() { SchOmittedDlg::warnLibraryNotes(this); });

    // The panel is constructed before this, so it starts empty and has
    // to be told once the libraries are in.
    if (symIpPnl != nullptr) symIpPnl->reload();
  }

  // The Components toolbar, in a row of its own under the others. Needs
  // the built-ins: a button per hotkey group, a picture per symbol.
  compTbar = new ComponentBar(this);
  compTbar->setProperty(sch::app::kHelpIdProperty,
                        QStringLiteral("components.toolbar"));
  compTbar->setIconSize(ui->editTbar->iconSize());
  addToolBarBreak(Qt::TopToolBarArea);
  addToolBar(Qt::TopToolBarArea, compTbar);
  compTbar->setPlaceHandler([this](const QString &groupName, int index) {
    SchView *currView = activeView();
    if (currView == nullptr) return;
    if (currView->placeBuiltIn(groupName, index)) currView->setFocus();
  });
  compTbar->rebuild();

  // Needs the built-ins: whether there is a G to show.
  updtGroundLabel();

  updtActsForCurrTab();
  updtUndoRedoActs();
  updtEditActs();

  resize(1400, 900);

  // After the defaults above, so a saved layout overrides them and a
  // first run -- with nothing saved -- simply keeps them.
  restoreLayout();

  qApp->installEventFilter(this);
}

MainWin::~MainWin() {
  // Nothing torn down from here on is the user's doing.
  panelSaveLive = false;

  // The BOM is a window of its own, not a child of this one.
  delete bomWin;
  bomWin = nullptr;

  // So are the text windows (newTextWin()).
  for (const QPointer<TextViewWin> &win : textWins)
    if (win != nullptr) delete win.data();
  textWins.clear();

  // A simulation still running is stopped here, with no word back: its
  // callbacks reach into this window, which is going away.
  if (simRun != nullptr) {
    simRun->onNote         = nullptr;
    simRun->onDone         = nullptr;
    simRun->onNetlistReady = nullptr;
    simRun->onQrawReady = nullptr;
    simRun->onSimExited = nullptr;
    delete simRun;
    simRun = nullptr;
  }

  // Stop this immediately: it's a QTimer firing MainWin::pollCapsLockState()
  // on a 250ms interval, which touches capsLockLbl (a child widget).
  // If any nested message loop runs during the destructor chain below
  // (e.g. a debug-CRT abort() dialog, should one ever fire here), a
  // stray timer tick could hit a child widget that's already been
  // destroyed. Stopping it explicitly removes that possibility
  // entirely, rather than relying on however QObjectPrivate::
  // deleteChildren() happens to order this timer versus the widgets it
  // touches.
  capsLockPollTimer->stop();

  // Disconnect every tab's QUndoStack AND QGraphicsScene from this
  // window's slots before anything else happens. Those tabs (and their
  // undo stacks/scenes) are child widgets that get destroyed later,
  // during the base-class destructor chain (~QMainWindow -> ~QWidget ->
  // ~QObject) that runs after this function body returns. By that
  // point this object's vtable no longer identifies as MainWin for
  // Qt's metaobject system, so if a stray signal (QUndoStack::
  // canUndoChanged, QGraphicsScene::selectionChanged emitted while an
  // item is being destroyed, etc.) fires during that later teardown, Qt
  // asserts with "class destructor may have already run". Disconnecting
  // here, while `this` is still fully MainWin, avoids that window
  // entirely — for every per-tab signal connected to MainWin, not
  // just the ones that have already caused a crash.
  if (SchView *view = activeView()) {
    disconnect(view->undoStack(), nullptr, this, nullptr);
    disconnect(view->scene(), nullptr, this, nullptr);
  }

  delete ui;
}

// ---------------------------------------------------------------------------
// Icon fallback
// ---------------------------------------------------------------------------

void MainWin::applyFallbackIcons() {
  // MainWin.ui specifies theme icon names (e.g. "document-open") so
  // menu/toolbar entries pick up the platform icon theme where one
  // exists. Windows generally has no freedesktop icon theme, so most
  // actions arrive here with a null icon; fill those in with a Qt
  // standard pixmap. QSpice-specific tools with no reasonable
  // standard/theme equivalent (all nine annotation shapes) get a generic
  // placeholder —
  // TODO: replace with custom artwork once available.
  // Add Wire, Ground, Net Name, Text, Bus Tap and Show Grid have theirs
  // already: createToolIcons().
  struct FallbackEntry {
    QAction               *act;
    QStyle::StandardPixmap pixmap;
  };

  const QList<FallbackEntry> fallbacks = {
      {ui->actNew, QStyle::SP_FileIcon},
      {ui->actOpen, QStyle::SP_DialogOpenButton},
      {ui->actSave, QStyle::SP_DialogSaveButton},
      {ui->actSaveAs, QStyle::SP_DialogSaveButton},
      {ui->actPrint, QStyle::SP_FileDialogDetailedView},
      {ui->actExit, QStyle::SP_DialogCloseButton},
      {ui->actRevert, QStyle::SP_DialogResetButton},
      {ui->actUndo, QStyle::SP_ArrowBack},
      {ui->actRedo, QStyle::SP_ArrowForward},
      {ui->actCut, QStyle::SP_DialogDiscardButton},
      {ui->actCopy, QStyle::SP_DialogApplyButton},
      {ui->actPaste, QStyle::SP_DialogYesButton},
      {ui->actPrefs, QStyle::SP_FileDialogListView},
      {ui->actColorPrefs, QStyle::SP_DesktopIcon},
      {ui->actAbout, QStyle::SP_MessageBoxInformation},
      {ui->actHelpDoc, QStyle::SP_DialogHelpButton},
      {ui->actZoomToFit,
       QStyle::SP_TitleBarMaxButton}, // TODO: no great standard/theme
                                      // equivalent for "fit"
      {ui->menuDrawGraphicalAnnot->menuAction(),
       QStyle::SP_FileDialogContentsView},
  };

  for (const FallbackEntry &entry : fallbacks)
    if (entry.act->icon().isNull())
      entry.act->setIcon(style()->standardIcon(entry.pixmap));
}

// ---------------------------------------------------------------------------
// Shortcut overrides
// ---------------------------------------------------------------------------

void MainWin::setDefaultShortcuts() {
  // The rest are in the .ui, which holds one key per command.
  //
  // A SPICE directive: T, or "." as QSpice's directives begin.
  ui->actPlaceTxt->setShortcuts(
      {QKeySequence(QStringLiteral("T")), QKeySequence(QStringLiteral("."))});
}

void MainWin::applyShortcutOverrides() {
  // Each command's built-in shortcut is noted first -- what Tools >
  // Keyboard Shortcuts resets to -- then the user's override, if any,
  // replaces it. An override may also be "none": no shortcut.
  const QList<QAction *> acts = findChildren<QAction *>();
  for (QAction *act : acts) {
    const QString id = act->objectName();
    if (id.isEmpty()) continue;
    if (!defaultShortcuts.contains(id))
      defaultShortcuts.insert(id, act->shortcuts());
  }

  buildSymDefaultShortcuts();
  applyShortcutSet();
}

void MainWin::buildSymDefaultShortcuts() {
  // QSpice's symbol editor's keys; every other command as in a
  // schematic, less any of these keys.
  const QList<QPair<QString, QString>> qspiceKeys = {
      {QStringLiteral("actAnnotArc"), QStringLiteral("Ctrl+A")},
      {QStringLiteral("actAnnotBox"), QStringLiteral("Ctrl+B")},
      {QStringLiteral("actAnnotEllipse"), QStringLiteral("E")},
      {QStringLiteral("actAnnotLine"), QStringLiteral("Ctrl+L")},
      {QStringLiteral("actSymPin"), QStringLiteral("P")},
      {QStringLiteral("actPlaceTxt"), QStringLiteral("T")},
      {QStringLiteral("actAnnotTriangle"), QStringLiteral("Ctrl+3")},
      {QStringLiteral("actAnnotZigZag"), QStringLiteral("Z")},
      {QStringLiteral("actUndo"), QStringLiteral("Ctrl+Z")},
      {QStringLiteral("actRedo"), QStringLiteral("Ctrl+Y")},
  };

  symDefaultShortcuts = defaultShortcuts;
  for (const QPair<QString, QString> &entry : qspiceKeys) {
    const QKeySequence key(entry.second);
    for (QList<QKeySequence> &keys : symDefaultShortcuts) keys.removeAll(key);
  }
  for (const QPair<QString, QString> &entry : qspiceKeys)
    symDefaultShortcuts.insert(entry.first, {QKeySequence(entry.second)});
}

Prefs::ShortcutSet MainWin::shortcutSet() const {
  return (docView != nullptr && docView->docType() == SchView::DocType::Sym)
             ? Prefs::ShortcutSet::Symbol
             : Prefs::ShortcutSet::Schematic;
}

const QHash<QString, QList<QKeySequence>> &
MainWin::defaultShortcutsOf(Prefs::ShortcutSet set) const {
  return (set == Prefs::ShortcutSet::Symbol) ? symDefaultShortcuts
                                             : defaultShortcuts;
}

void MainWin::applyShortcutSet() {
  const Prefs::ShortcutSet                   set      = shortcutSet();
  const QHash<QString, QList<QKeySequence>> &defaults = defaultShortcutsOf(set);

  const QList<QAction *> acts = findChildren<QAction *>();
  for (QAction *act : acts) {
    const QString id = act->objectName();
    if (id.isEmpty() || !defaults.contains(id)) continue;
    act->setShortcuts(prefs.hasShortcutOverride(set, id)
                          ? prefs.shortcutOverride(set, id)
                          : defaults.value(id));
  }
}

void MainWin::loadBuiltIns() {
  const QStringList warnings =
      SchBuiltIns::load(Prefs::expandBuiltInsPath(prefs.builtInsPath()));
  for (const QString &warning : warnings) qWarning().noquote() << warning;

  makeBuiltInActs();
  applyBuiltInKeys();
}

void MainWin::reloadBuiltIns(bool announce) {
  loadBuiltIns();
  if (symIpPnl != nullptr) symIpPnl->reload();
  if (compTbar != nullptr) compTbar->rebuild();
  updtGroundLabel();

  const int count = static_cast<int>(builtInActs.size());
  ui->statBar->showMessage(tr("Built-ins reloaded: %1 %2.")
                               .arg(count)
                               .arg(count == 1 ? tr("file") : tr("files")),
                           5000);

  if (announce) AppInstances::broadcastBuiltInsChanged(this);
}

void MainWin::makeBuiltInActs() {
  for (QAction *act : builtInActs) {
    schOnlyActs.removeAll(act);
    delete act;
  }
  builtInActs.clear();

  // Hidden in a symbol, as the other schematic-only commands are: Their
  // keys then do nothing (updtActsForCurrTab()).
  const bool isSym = shortcutSet() == Prefs::ShortcutSet::Symbol;
  for (const SchBuiltIns::Group *group : SchBuiltIns::groups()) {
    if (group == nullptr || group->entries.isEmpty()) continue;

    QAction *act = new QAction(group->fileName(), this);
    act->setData(group->name);
    addAction(act);
    act->setVisible(!isSym);
    schOnlyActs.append(act);
    builtInActs.append(act);

    const QString name = group->name;
    connect(act, &QAction::triggered, this,
            [this, name]() { onBuiltInHotkey(name); });
  }
}

QHash<QKeySequence, QAction *>
MainWin::schematicCommandKeys(bool defaultsOnly) const {
  QHash<QKeySequence, QAction *> held;
  const QList<QAction *>         acts = findChildren<QAction *>();
  for (QAction *act : acts) {
    const QString id = act->objectName();
    if (id.isEmpty() || !defaultShortcuts.contains(id)) continue;
    if (symOnlyActs.contains(act)) continue;

    const bool overridden =
        !defaultsOnly &&
        prefs.hasShortcutOverride(Prefs::ShortcutSet::Schematic, id);
    const QList<QKeySequence> keys =
        overridden ? prefs.shortcutOverride(Prefs::ShortcutSet::Schematic, id)
                   : defaultShortcuts.value(id);
    for (const QKeySequence &key : keys) held.insert(key, act);
  }
  return held;
}

QList<QKeySequence>
MainWin::builtInDefault(const SchBuiltIns::Group &group) const {
  if (group.defaultLetter.isNull()) return {};

  const QKeySequence letter(QString(group.defaultLetter));
  if (schematicCommandKeys(true).contains(letter)) return {};
  return {letter};
}

void MainWin::applyBuiltInKeys() {
  const QHash<QKeySequence, QAction *> commandKeys =
      schematicCommandKeys(false);
  const QHash<QKeySequence, QAction *> commandDefaults =
      schematicCommandKeys(true);

  // The user's own, found by file name in any case.
  QMap<QString, QList<QKeySequence>> stored = prefs.componentHotkeys();
  const auto storedFor = [&stored](const QString       &fileName,
                                   QList<QKeySequence> &keys) {
    for (QMap<QString, QList<QKeySequence>>::const_iterator it =
             stored.constBegin();
         it != stored.constEnd(); ++it) {
      if (it.key().compare(fileName, Qt::CaseInsensitive) != 0) continue;
      keys = it.value();
      return true;
    }
    return false;
  };

  // The user's choices first, since they win; then the defaults, each
  // giving way to any key taken by then.
  QHash<QKeySequence, QString> groupKeys; // key -> the file holding it
  QList<QAction *>             defaulted;
  QStringList                  told;
  bool                         record = false;
  for (QAction *act : builtInActs) {
    const SchBuiltIns::Group *group =
        SchBuiltIns::groupNamed(act->data().toString());
    if (group == nullptr) continue;

    QList<QKeySequence> keys;
    if (!storedFor(group->fileName(), keys)) {
      defaulted.append(act);
      continue;
    }
    for (const QKeySequence &key : keys)
      groupKeys.insert(key, group->fileName());
    act->setShortcuts(keys);
    SchBuiltIns::setKeys(group->name, keys);
  }

  for (QAction *act : defaulted) {
    const SchBuiltIns::Group *group =
        SchBuiltIns::groupNamed(act->data().toString());
    if (group == nullptr) continue;

    // A letter a command has by default is never a default: No message.
    QList<QKeySequence> keys;
    if (!group->defaultLetter.isNull()) {
      const QKeySequence letter(QString(group->defaultLetter));
      if (!commandDefaults.contains(letter)) keys = {letter};
    }

    for (qsizetype i = keys.size() - 1; i >= 0; --i) {
      const QKeySequence key   = keys.at(i);
      const QString      shown = key.toString(QKeySequence::NativeText);
      QString            holder;
      if (commandKeys.contains(key))
        holder = commandName(commandKeys.value(key));
      else if (groupKeys.contains(key)) holder = groupKeys.value(key);
      if (holder.isEmpty()) continue;

      told << tr("%1 has no hotkey: %2 is %3's shortcut. Give it a key in "
                 "Keyboard Shortcuts, under Component Hotkeys.")
                  .arg(group->fileName(), shown, holder);
      keys.removeAt(i);
      stored.insert(group->fileName(), keys);
      record = true;
    }

    for (const QKeySequence &key : keys)
      groupKeys.insert(key, group->fileName());
    act->setShortcuts(keys);
    SchBuiltIns::setKeys(group->name, keys);
  }

  if (record) prefs.saveComponentHotkeys(stored);
  if (compTbar != nullptr) compTbar->refreshTips();
  updtGroundLabel();

  // In the log, and on the Messages tab -- which, at startup, is made
  // after this.
  for (const QString &line : told) qWarning().noquote() << line;
  if (told.isEmpty()) return;
  QTimer::singleShot(0, this, [this, told]() {
    if (outputPnl == nullptr) return;
    for (const QString &line : told)
      outputPnl->appendLine(OutputPnl::Console::Messages, line);
    ui->actViewOutput->setChecked(true);
    outputPnl->showConsole(OutputPnl::Console::Messages);
    ui->statBar->showMessage(told.constFirst(), 6000);
  });
}

QList<ShortcutsDlg::Command> MainWin::builtInCommands() const {
  using Set = ShortcutsDlg::Set;

  QList<ShortcutsDlg::Command> commands;
  constexpr int                kShownSymbols = 4;
  for (QAction *act : builtInActs) {
    const SchBuiltIns::Group *group =
        SchBuiltIns::groupNamed(act->data().toString());
    if (group == nullptr) continue;

    // "G.qsch: GND, ...".
    QStringList names;
    for (const SchBuiltIns::Entry &entry : group->entries) {
      if (names.size() == kShownSymbols) {
        names << QStringLiteral("...");
        break;
      }
      if (!entry.symbolName.isEmpty() && !names.contains(entry.symbolName))
        names << entry.symbolName;
    }

    const QString file = group->fileName();

    ShortcutsDlg::Command command;
    command.action = act;
    command.id     = QLatin1String(kBuiltInIdPrefix) + file;
    command.menu   = tr("Component Hotkeys");
    command.text   = names.isEmpty() ? file
                                     : file + QStringLiteral(": ") +
                                         names.join(QStringLiteral(", "));
    // A symbol holds no components.
    command.available                   = {true, false};
    command.keys[Set::Schematic]        = act->shortcuts();
    command.defaultKeys[Set::Schematic] = builtInDefault(*group);
    command.note = tr("Places the components in %1; pressed again, the next "
                      "of them. Default key: The file's name when it is one "
                      "letter, and no command has it.")
                       .arg(file);
    commands.append(command);
  }
  return commands;
}

void MainWin::onBuiltInHotkey(const QString &groupName) {
  SchView *view = activeView();
  if (view == nullptr || view->docType() == SchView::DocType::Sym) return;

  // Mid-drag or while text is edited, nothing: As when the schematic
  // took the keys itself.
  if (view->gestureActive() || view->isTextEditing()) return;

  view->insertBuiltIn(groupName);
}

void MainWin::connectSymbolActs() {
  // Pin: with the other placement commands on the Edit menu, after Text
  // (the .ui). Its icon is Add Port's -- see createToolIcons().
  connect(ui->actSymPin, &QAction::triggered, this, [this]() {
    SchView *view = activeView();
    if (view != nullptr && !view->beginSymPinPlace()) QApplication::beep();
  });

  // On the Edit menu and the symbol canvas menu. An undo step
  // (SchViewInteract::changeAllowOverlappingPins()); the check mark follows the
  // view after any undo or redo (setDocView()).
  connect(ui->actSymOverlapPins, &QAction::toggled, this, [this](bool on) {
    if (SchView *view = activeView()) view->changeAllowOverlappingPins(on);
  });
  connect(ui->actSymCopyToClipboard, &QAction::triggered, this,
          &MainWin::onSymCopyToClipboard);
}

// ---------------------------------------------------------------------------
// Central widgets / layout
// ---------------------------------------------------------------------------

void MainWin::createCentralWidgets() {
  symIpPnl    = new SymIpPnl(this);
  symPropsPnl = new SymPropsPnl(this);

  // ONE document per window, as QSpice runs one QUX.exe per schematic.
  // A stacked widget rather than the view directly, so a document can be
  // replaced in place -- see canReuseWindow().
  docHost = new QStackedWidget(this);

  outputPnl = new OutputPnl(this);
  outputPnl->setVisible(false);
  outputPnl->setProperty(sch::app::kHelpIdProperty,
                         QStringLiteral("output.pane"));

  innerVertSplitter = new QSplitter(Qt::Vertical, this);
  innerVertSplitter->addWidget(docHost);
  innerVertSplitter->addWidget(outputPnl);
  innerVertSplitter->setStretchFactor(0, 1);
  innerVertSplitter->setStretchFactor(1, 0);
  innerVertSplitter->setSizes({700, 250});

  // The document can be made small but never dragged -- or restored --
  // out of sight.
  innerVertSplitter->setCollapsible(0, false);

  // Replaces the placeholder centralWidget that MainWin.ui created;
  // QMainWindow takes ownership and deletes the old one.
  setCentralWidget(innerVertSplitter);

  // --- The side panels, as docks ---
  //
  // Object names are REQUIRED: saveState()/restoreState() identify docks
  // by name, and an unnamed dock is silently left out of the saved
  // layout.
  const auto makeDock = [this](QWidget *panel, const QString &title,
                               const QString &name, Qt::DockWidgetArea area) {
    QDockWidget *dock = new QDockWidget(title, this);
    dock->setObjectName(name);
    dock->setWidget(panel);
    dock->setTitleBarWidget(new PaneTitleBar(dock, title));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    addDockWidget(area, dock);
    return dock;
  };

  symIpDock = makeDock(symIpPnl, tr("Symbol & IP Browser"),
                       QStringLiteral("SymIpDock"), Qt::LeftDockWidgetArea);
  symPropsDock =
      makeDock(symPropsPnl, tr("Symbol Properties"),
               QStringLiteral("SymPropsDock"), Qt::RightDockWidgetArea);

  // F1 in each pane: its own help page (helpPage()).
  symIpDock->setProperty(sch::app::kHelpIdProperty,
                         QStringLiteral("symbol.browser"));
  symPropsDock->setProperty(sch::app::kHelpIdProperty,
                            QStringLiteral("symbol.properties"));

  // Narrow side panels, dominant center, as before.
  resizeDocks({symIpDock, symPropsDock}, {220, 260}, Qt::Horizontal);

  // Start with an empty schematic -- through newDoc(), the SAME path
  // File > New takes, so it has a tree with a root node to attach edits
  // to. startWith() may replace it with a file or another kind of new
  // document before the window is shown.
  newDoc(SchView::DocType::Sch);
}

// ---------------------------------------------------------------------------
// Status bar
// ---------------------------------------------------------------------------

void MainWin::createStatBar() {
  // The simulator's status text is a TEMPORARY message -- see
  // simMessage() -- which the status bar shows over these normal
  // widgets while a run lasts.
  cursorPosLbl = new QLabel(tr("(--, --)"), this);
  // Wide enough for most coordinates, so the text after it does not
  // shift as they change.
  cursorPosLbl->setMinimumWidth(cursorPosLbl->fontMetrics().horizontalAdvance(
                                    QStringLiteral("(-000000, -000000)")) +
                                8);
  ui->statBar->addWidget(cursorPosLbl);

  // What is under the pointer, after the coordinates (Robert, 2026-12-15).
  hoverInfoLbl = new QLabel(this);
  hoverInfoLbl->setTextFormat(Qt::PlainText);
  hoverInfoLbl->setMinimumWidth(0);
  hoverInfoLbl->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  ui->statBar->addWidget(hoverInfoLbl, 1);

  capsLockLbl = new QLabel(tr("CAPS"), this);
  capsLockLbl->setEnabled(false);
  ui->statBar->addPermanentWidget(capsLockLbl);

  insertModeLbl = new QLabel(tr("INS"), this);
  ui->statBar->addPermanentWidget(insertModeLbl);

  capsLockPollTimer = new QTimer(this);
  capsLockPollTimer->setInterval(250);
  connect(capsLockPollTimer, &QTimer::timeout, this,
          &MainWin::pollCapsLockState);
  capsLockPollTimer->start();
}

// ---------------------------------------------------------------------------
// Signal wiring
// ---------------------------------------------------------------------------

void MainWin::connectSignals() {
  connect(ui->actNew, &QAction::triggered, this, &MainWin::onNew);
  connect(ui->actNewSch, &QAction::triggered, this, &MainWin::onNewSch);
  connect(ui->actNewSym, &QAction::triggered, this, &MainWin::onNewSym);
  connect(ui->actNewAsciiFile, &QAction::triggered, this,
          &MainWin::onNewAsciiFile);
  connect(ui->actOpen, &QAction::triggered, this, &MainWin::onOpen);
  connect(ui->actExit, &QAction::triggered, this, &QWidget::close);
  connect(ui->actRunSim, &QAction::triggered, this, &MainWin::onRunSim);
  connect(ui->actReopenWaveformViewer, &QAction::triggered, this,
          &MainWin::onReopenViewer);

  // Recent files are shared by every instance, so the menu is rebuilt
  // from the file each time it opens.
  // Reopen Waveform Viewer's state, checked again where a .qraw may have
  // come or gone without this window knowing: as the View menu opens, and
  // as the program becomes active again.
  connect(ui->menuView, &QMenu::aboutToShow, this,
          &MainWin::updtReopenViewerAct);
  connect(qApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) updtReopenViewerAct();
          });

  connect(ui->menuOpenRecent, &QMenu::aboutToShow, this, [this]() {
    prefs.refreshRecentFiles();
    rebuildRecentFilesMenu();
  });

  // Activating a symbol in the browser places it in the current
  // schematic, using the same provisional placement the hotkeys use --
  // the symbol follows the cursor until it is dropped.
  // The user symbol folders: QSchEdit's own, saved here and read again
  // by the other windows (Robert, 2026-12-24).
  connect(symIpPnl, &SymIpPnl::userSymbolDirsChanged, this,
          [this](const QString &text) {
            prefs.storeUserSymbolDirectoriesText(text);
            AppInstances::broadcastPrefsChanged(this);
          });
  connect(symIpPnl, &SymIpPnl::reloadBuiltInsRequested, this,
          [this]() { reloadBuiltIns(true); });
  connect(symIpPnl, &SymIpPnl::insertRequested, this,
          [this](const NodePtr &component) {
            SchView *currView = activeView();
            if (currView == nullptr) return;

            currView->placeComponent(component);
            currView->setFocus();
          });

  connect(symIpPnl, &SymIpPnl::openCopyRequested, this,
          &MainWin::openSymbolCopy);

  // The View menu drives the docks, and the docks' own close buttons
  // drive the View menu back. toggleViewAction() is used for the return
  // path rather than visibilityChanged, because visibilityChanged also
  // fires when the main window is MINIMISED -- which would uncheck the
  // menu entries for panels the user never closed.
  connect(ui->actViewSymIpBrwsr, &QAction::toggled, symIpDock,
          [this](bool visible) {
            symIpDock->setVisible(visible && !symBrowserBarred);
          });
  connect(symIpDock->toggleViewAction(), &QAction::toggled,
          ui->actViewSymIpBrwsr, &QAction::setChecked);

  connect(ui->actViewSymProps, &QAction::toggled, symPropsDock,
          &QWidget::setVisible);
  connect(symPropsDock->toggleViewAction(), &QAction::toggled,
          ui->actViewSymProps, &QAction::setChecked);

  // Showing or hiding a side panel hands focus BACK to the schematic.
  //
  // Otherwise the dock keeps it, and the next keystroke -- a hotkey to
  // insert a symbol, say -- goes to a tree widget instead of the
  // drawing, which looks like the key did nothing.
  for (QDockWidget *dock : {symIpDock, symPropsDock})
    connect(dock, &QDockWidget::visibilityChanged, this,
            [this](bool) { focusCurrView(); });

  // Each toggle's icon shows the side its panel is docked on.
  for (QDockWidget *dock : {symIpDock, symPropsDock})
    connect(dock, &QDockWidget::dockLocationChanged, this,
            [this](Qt::DockWidgetArea) { updtPanelIcons(); });
  updtPanelIcons();
  connect(ui->actViewOutput, &QAction::toggled, this, &MainWin::onTglOutputPnl);
  connect(innerVertSplitter, &QSplitter::splitterMoved, this,
          &MainWin::onSplitterMoved);
  connect(ui->actViewStatBar, &QAction::toggled, this, &MainWin::onTglStatBar);
  connect(ui->actViewTbar, &QAction::toggled, this, &MainWin::onTglTbars);
  connect(ui->actZoomToFit, &QAction::triggered, this, &MainWin::onZoomToFit);
  connect(ui->actZoomIn, &QAction::triggered, this, &MainWin::onZoomIn);
  connect(ui->actZoomOut, &QAction::triggered, this, &MainWin::onZoomOut);
  connect(ui->actUndo, &QAction::triggered, this, &MainWin::onUndo);
  connect(ui->actRedo, &QAction::triggered, this, &MainWin::onRedo);
  connect(ui->actRevert, &QAction::triggered, this, &MainWin::onRevert);
  connect(ui->actOpenInExplorer, &QAction::triggered, this,
          &MainWin::onOpenInExplorer);
  connect(ui->actAnnotImage, &QAction::triggered, this,
          &MainWin::onInsertImage);
  connect(ui->actPrint, &QAction::triggered, this, &MainWin::onPrint);
  connect(ui->actExportSvg, &QAction::triggered, this, &MainWin::onExportSvg);
  connect(ui->actSave, &QAction::triggered, this, &MainWin::onSave);
  connect(ui->actSaveAs, &QAction::triggered, this, &MainWin::onSaveAs);
  connect(ui->actCut, &QAction::triggered, this, &MainWin::onCut);
  connect(ui->actCopy, &QAction::triggered, this, &MainWin::onCopy);
  connect(ui->actPaste, &QAction::triggered, this, &MainWin::onPaste);
  connect(ui->actQSpiceHelp, &QAction::triggered, this,
          [this]() { SchHelp::showContents(this); });

  // Help > Save Diagnostic Report..., last (Robert, 2026-12-17).
  actDiagReport = new QAction(tr("Save Diagnostic &Report..."), this);
  actDiagReport->setObjectName(QStringLiteral("actDiagReport"));
  ui->menuHelp->addSeparator();
  ui->menuHelp->addAction(actDiagReport);
  connect(actDiagReport, &QAction::triggered, this, &MainWin::onSaveDiagReport);

  // Preferences > Preferences... (step 2a; Robert, 2026-12-21).
  connect(ui->actPrefs, &QAction::triggered, this, &MainWin::onPreferences);

  // QSpice's own utility programs, run from the installation folder.
  const QList<QPair<QAction *, QString>> tools = {
      {ui->actModelGenDiode, QStringLiteral("Diode.exe")},
      {ui->actModelGenJfet, QStringLiteral("JFET.exe")},
      {ui->actModelGenMosfet, QStringLiteral("MOSFET.exe")},
      {ui->actSoundScope, QStringLiteral("SoundScope.exe")},
      {ui->actSoundToneGen, QStringLiteral("ToneGenerator.exe")},
  };

  connect(ui->actViewNetlist, &QAction::triggered, this,
          &MainWin::onViewNetlist);

  for (const QPair<QAction *, QString> &tool : tools)
    connect(tool.first, &QAction::triggered, this, [this, tool]() {
      // The SCHEMATIC's folder, so whatever the tool writes lands beside
      // the design. An unsaved document has none, and the launcher then
      // falls back to the installation folder.
      QString workingDir;

      if (SchView *currView = activeView())
        if (!currView->filePath().isEmpty())
          workingDir = QFileInfo(currView->filePath()).absolutePath();

      SchToolLaunch::run(this, tool.second, workingDir);
    });

  connect(ui->actAddWire, &QAction::triggered, this, &MainWin::onAddWire);

  connect(ui->actPlaceNetName, &QAction::triggered, this, [this]() {
    if (SchView *currView = activeView()) currView->beginNetLabelInsert();
  });
  connect(ui->actDelete, &QAction::triggered, this, &MainWin::onDelete);

  // Add Ground inserts from the library's G.qsch, so the menu entry and
  // its hotkey are the same operation rather than two implementations
  // of the same idea.
  connect(ui->actPlaceGnd, &QAction::triggered, this, [this]() {
    SchView *currView = activeView();
    if (currView == nullptr) return;

    if (!currView->insertBuiltIn(QStringLiteral("G")))
      QMessageBox::information(
          this, tr("No Ground Symbol"),
          tr("No ground symbols are available. Add a G.qsch file to the "
             "built-ins folder."));

    currView->setFocus();
  });

  // Everything on the menus that has no implementation yet reports so
  // rather than doing nothing, which is indistinguishable from a bug.
  const QList<QAction *> stubs = {
      // Renumbering is a feature of its own, still to be designed.
      ui->actRenumberRefs,

      // Views of things we do not produce yet.

      // TEST GEAR, which talks to instruments we do not yet talk to: One
      // entry, not QSpice's submenu of commands (Robert, 2026-12-15).
      //
      // The model generators and sound-card tools are NOT here: They run
      // QSpice's own programs -- see the launcher below.
      ui->actTestGear,
      ui->actRecomputeOp,

  };

  for (QAction *act : stubs)
    connect(act, &QAction::triggered, this, &MainWin::onNotImplemented);

  // QSpice's "Draw Hierarchical Entry", which draws a block by dragging
  // a box: ours, "Add Hierarchical Entry", asks the kind first and drops
  // one, resized afterwards. On the Edit menu (the .ui), so its shortcut
  // works: a QAction's shortcut only fires while the action is on some
  // visible widget.
  connect(ui->actHierEntry, &QAction::triggered, this,
          &MainWin::onAddHierEntry);

  connect(ui->actCopyBitmap, &QAction::triggered, this, &MainWin::onCopyBitmap);
  for (const QPair<QAction *, arrange::Op> &act : arrangeActs())
    connect(act.first, &QAction::triggered, this,
            [this, op = act.second]() { onArrange(op); });
  connect(ui->actOpenParent, &QAction::triggered, this, &MainWin::onOpenParent);
  connect(ui->actHideRefDes, &QAction::toggled, this,
          &MainWin::applyRefDesHidden);
  // On the View menu, just under Show Grid -- the same action as the
  // canvas menu's, so the two checks agree.
  connect(ui->actMarkTextAnchors, &QAction::toggled, this,
          &MainWin::applyTextAnchorsMarked);
  connect(ui->actSuspendOp, &QAction::toggled, this, [this]() {
    // A tooltip showing a value goes now, not at the next move.
    if (docView != nullptr) docView->resetProbeTip();
  });

  connect(ui->actColorPrefs, &QAction::triggered, this, &MainWin::onColorPrefs);

  connect(ui->actDllTools, &QAction::triggered, this, &MainWin::onDllTools);

  // Tools > Compress Images, after Renumber, enabled when the document
  // has pictures -- checked as the menu opens.
  actCompressImages = new QAction(tr("&Compress Images..."), this);
  {
    const QList<QAction *> tools = ui->menuTools->actions();
    const qsizetype        after = tools.indexOf(ui->actRenumberRefs);
    ui->menuTools->insertAction((after >= 0 && after + 1 < tools.size())
                                    ? tools.at(after + 1)
                                    : nullptr,
                                actCompressImages);
  }
  connect(actCompressImages, &QAction::triggered, this,
          &MainWin::onCompressImages);
  connect(ui->menuTools, &QMenu::aboutToShow, this,
          [this]() { actCompressImages->setEnabled(pictureCount() > 0); });
  connect(ui->actKeyboardShortcuts, &QAction::triggered, this,
          &MainWin::onKeyboardShortcuts);
  connect(ui->actOpenPrefsFolder, &QAction::triggered, this,
          &MainWin::onOpenPrefsFolder);
  connect(ui->actKeyboardCheatsheet, &QAction::triggered, this,
          &MainWin::onKeyboardCheatsheet);
  connect(ui->actOpenDemo, &QAction::triggered, this, &MainWin::onOpenDemo);
  connect(ui->actInteractiveBom, &QAction::triggered, this,
          &MainWin::onInteractiveBom);

  // The shape tools all share one slot; it reads which shape from the
  // action that sent it.
  const QList<QAction *> annotTools = {
      ui->actAnnotLine,  ui->actAnnotBox,      ui->actAnnotEllipse,
      ui->actAnnotCoil,  ui->actAnnotZigZag,   ui->actAnnotArc,
      ui->actAnnotArc4P, ui->actAnnotTriangle, ui->actAnnotCmnt,
      ui->actPlaceTxt,   ui->actPlaceBusTap,
  };

  for (QAction *act : annotTools)
    connect(act, &QAction::triggered, this, &MainWin::onAnnotTool);
  connect(ui->actRotateCcw, &QAction::triggered, this, &MainWin::onRotateCcw);
  connect(ui->actRotateCw, &QAction::triggered, this, &MainWin::onRotateCw);
  connect(ui->actMirrorX, &QAction::triggered, this, &MainWin::onMirrorX);
  connect(ui->actDoNotStuff, &QAction::triggered, this, &MainWin::onDoNotStuff);
  connect(ui->actStuffJumper, &QAction::triggered, this,
          &MainWin::onStuffWithJumper);
  connect(QApplication::clipboard(), &QClipboard::dataChanged, this,
          &MainWin::updtEditActs);
  connect(ui->actShowGrid, &QAction::toggled, this, &MainWin::onTglShowGrid);

  // Panel visibility is saved the moment it changes -- see
  // savePanelFlags(). Connected AFTER the actions' own show/hide
  // handlers, so the saved flag is the state just applied.
  //
  // Only while the window is ON SCREEN: a window that was never shown
  // (an instance that handed its file to another and exits), or one
  // being torn down, can have its panels toggled by Qt itself, and that
  // is not the user closing them. Each save is logged with the action
  // and the pid -- WATCH: panels have been found closed after a restart.
  //
  // Saved only on the USER's change -- `triggered`, which a menu click,
  // shortcut or the panel's own Hide emits, and never `toggled`, which
  // Qt also emits when IT hides a dock: when closing the window, and
  // when it applies a restored window state at the first show (seen
  // 2026-10-04: both docks hidden ~3 s into startup, no Close event).
  for (QAction *act : {ui->actViewSymIpBrwsr, ui->actViewSymProps,
                       ui->actViewStatBar, ui->actViewTbar})
    connect(act, &QAction::triggered, this,
            [this, act](bool) { onUserPanelChange(act); });
  for (QDockWidget *dock : {symIpDock, symPropsDock})
    connect(
        dock->toggleViewAction(), &QAction::triggered, this,
        [this, dock](bool) { onUserPanelChange(dock->toggleViewAction()); });

  // A dock hidden by anything BUT the user is put back -- deferred, so
  // a user's hide (toggled, then triggered) has updated panelFlags
  // first, and a window closing (panelSaveLive cleared) is left alone.
  for (QAction *act : {ui->actViewSymIpBrwsr, ui->actViewSymProps})
    connect(act, &QAction::toggled, this, [this, act](bool checked) {
      if (!panelSaveLive || !isVisible()) return;

      qInfo("Panel toggled (pid %lld): %s = %d",
            static_cast<long long>(QCoreApplication::applicationPid()),
            qPrintable(act->objectName()), checked ? 1 : 0);

      if (checked) return;
      QTimer::singleShot(0, this, [this, act]() {
        if (!panelSaveLive || !isVisible() || act->isChecked()) return;
        if (act == ui->actViewSymIpBrwsr && symBrowserBarred) return;

        const bool wanted = (act == ui->actViewSymIpBrwsr)
                                ? panelFlags.symBrowser
                                : panelFlags.symProps;
        if (!wanted) return;

        qInfo("Panel hidden by Qt, not the user (pid %lld): %s -- shown again",
              static_cast<long long>(QCoreApplication::applicationPid()),
              qPrintable(act->objectName()));
        act->setChecked(true);
      });
    });
  connect(ui->actViewRawAttrs, &QAction::toggled, this, &MainWin::onTglRawText);

  connect(ui->actAbout, &QAction::triggered, this, &MainWin::onAbout);
}

// ---------------------------------------------------------------------------
// The document -- one per window
// ---------------------------------------------------------------------------

SchView *MainWin::installDocView(SchView::DocType docType,
                                 const QString   &label) {
  // REPLACING the current document, which canReuseWindow() has already
  // established is untitled and untouched. Its signals are cut first,
  // for the same reason the destructor cuts them.
  //
  // The stack is EMPTY (canReuseWindow() requires it), so no command is
  // left holding an item -- deleting the view cannot reach the
  // ~AddRemElemsCmd double-delete path.
  // A new document starts with the Output panel closed, whatever the
  // last session left: it is a simulation's, and opens with one. The
  // consoles belonged to the previous document.
  ui->actViewOutput->setChecked(false);
  outputPnl->clearAll();

  if (docView != nullptr) {
    SchView *old   = docView;
    docView        = nullptr;
    lastAttrSymbol = nullptr;
    lastPartNode   = nullptr;

    // The properties pane may be showing one of its components.
    if (symPropsPnl != nullptr) symPropsPnl->showComponent(nullptr, nullptr);

    disconnect(old->undoStack(), nullptr, this, nullptr);
    disconnect(old->scene(), nullptr, this, nullptr);
    disconnect(old, nullptr, this, nullptr);
    if (bomWin != nullptr) bomWin->setView(nullptr);
    docHost->removeWidget(old);
    delete old;
  }

  SchView *view = new SchView(docType, &prefs, docHost);
  view->setProperty(kBaseTabLblProp, label);
  connect(view, &SchView::cursorPosChanged, this, &MainWin::onCursorPosChanged);
  connect(view, &SchView::hoverInfoChanged, this,
          [this](const QString &info) { hoverInfoLbl->setText(info); });

  // A broken LOOKUP's warning while the pointer is over its component,
  // held until it leaves; then the status bar's usual text again -- unless
  // another message has taken its place meanwhile.
  connect(view, &SchView::hoverWarningChanged, this,
          [this](const QString &warning) {
            if (!warning.isEmpty()) {
              ui->statBar->showMessage(warning);
              lookupHoverMsg = warning;
              return;
            }
            if (ui->statBar->currentMessage() == lookupHoverMsg)
              ui->statBar->clearMessage();
            lookupHoverMsg.clear();
          });
  connect(view, &SchView::filesDropped, this, &MainWin::openDroppedFiles);

  // DEFERRED until the drop has finished, as openDroppedFiles() is: A
  // dialog cannot interrupt a drag.  The view may be gone by then.
  connect(view, &SchView::contentDropped, this,
          [this, view](const QStringList &paths) {
            const QPointer<SchView> target(view);
            QTimer::singleShot(0, this, [this, target, paths]() {
              if (target != nullptr) dropContent(target, paths, tr("Drop"));
            });
          });

  // Keep the shared Undo/Redo/Revert actions in sync with this tab's
  // history whenever it changes. The handler always re-reads whatever
  // tab is currently active, so it's harmless if a background tab's
  // stack fires this while a different tab is showing.
  connect(view->undoStack(), &QUndoStack::canUndoChanged, this,
          &MainWin::updtUndoRedoActs);
  connect(view->undoStack(), &QUndoStack::canRedoChanged, this,
          &MainWin::updtUndoRedoActs);
  connect(view->undoStack(), &QUndoStack::undoTextChanged, this,
          &MainWin::updtUndoRedoActs);
  connect(view->undoStack(), &QUndoStack::redoTextChanged, this,
          &MainWin::updtUndoRedoActs);
  connect(view->undoStack(), &QUndoStack::cleanChanged, this,
          &MainWin::updtUndoRedoActs);
  connect(view->undoStack(), &QUndoStack::cleanChanged, this,
          [this](bool) { updtWindowTitle(); });

  // Same reasoning for Cut/Copy: keyed off this tab's selection, always
  // re-read from whatever tab is currently active.
  connect(view->scene(), &QGraphicsScene::selectionChanged, this,
          &MainWin::updtEditActs);

  // ...and whenever an inline text edit opens, closes, or changes its
  // own selection, which no scene signal covers.
  connect(view, &SchView::editStateChanged, this, &MainWin::updtEditActs);

  // The Symbol Properties pane follows the selection -- and the undo
  // stack, because undoing a change to the selected component changes
  // what the pane should show without changing what is selected.
  connect(view->scene(), &QGraphicsScene::selectionChanged, this,
          &MainWin::updtSymProps);
  connect(view->undoStack(), &QUndoStack::indexChanged, this,
          &MainWin::updtSymProps);

  // ...and an attribute label being selected or let go, which is not a
  // scene selection change -- see SchView::activeAttrSymbol(). Only when
  // that symbol actually CHANGES: this signal also fires throughout an
  // inline text edit, and rebuilding the pane each time would reset its
  // scrolling and expansion for nothing. Compared, never dereferenced.
  //
  // The PART the pane selects counts too: a block pin, an attribute, the
  // element being edited -- see SchView::activePartNode().
  connect(view, &SchView::editStateChanged, this, [this, view]() {
    if (view->activeAttrSymbol() == lastAttrSymbol &&
        view->activePartNode().get() == lastPartNode)
      return;
    lastAttrSymbol = view->activeAttrSymbol();
    lastPartNode   = view->activePartNode().get();
    updtSymProps();
  });

  // A pin or attribute row selected in the properties pane lights that
  // part up on the schematic, so the two point at each other; its name
  // double-clicked selects it there.
  if (symPropsPnl != nullptr) {
    connect(symPropsPnl, &SymPropsPnl::partHighlightRequested, this,
            &MainWin::onHighlightPart, Qt::UniqueConnection);
    connect(symPropsPnl, &SymPropsPnl::partChosen, this, &MainWin::onPartChosen,
            Qt::UniqueConnection);
    connect(symPropsPnl, &SymPropsPnl::pointerLeft, this, &MainWin::endPartMark,
            Qt::UniqueConnection);

    connect(symPropsPnl, &SymPropsPnl::fieldEdited, this,
            &MainWin::onSymFieldEdited, Qt::UniqueConnection);
  }

  // The canvas context menu is raised from the view but built here,
  // since the actions belong to the window.
  view->setContextMenuCb(
      [this](const QPoint &globalPos) { onSchContextMenu(globalPos); });
  view->setElementMenuCb(
      [this](const QPoint &globalPos) { onElementContextMenu(globalPos); });
  view->setStatusMsgCb(
      [this](const QString &text) { ui->statBar->showMessage(text, 4000); });

  // Cross-probing: the operating point on hover, a plot on click.
  view->setProbeCbs(
      [this](const QStringList &candidates) {
        return probeTooltip(candidates);
      },
      [this](const QStringList &candidates) { probePlot(candidates); });

  // Any change to the document is a chance to have moved something
  // off-grid or to have changed which wire endpoints coincide. Both are
  // checked here rather than by each individual operation, so no future
  // edit path can forget to do it. Junctions change only where the wire
  // ends changed -- see SchConnect::updtJunctions().
  connect(view->undoStack(), &QUndoStack::indexChanged, this, [view](int) {
    SchConnect::updtJunctions(view->scene(), view->tree().root());
    SchConnect::auditPinGrid(view->scene(),
                             QStringLiteral("after undo-stack change"));
  });
  connect(view, &SchView::editStateChanged, this, &MainWin::updtUndoRedoActs);

  // Undoing or redoing a change of Allow Overlapping Pins changes the
  // option without the menu: its check mark follows.
  connect(view->undoStack(), &QUndoStack::indexChanged, this,
          [this, view](int) {
            if (view != docView) return;
            const QSignalBlocker block(ui->actSymOverlapPins);
            ui->actSymOverlapPins->setChecked(view->allowOverlappingPins());
          });

  docView = view;
  docHost->addWidget(view);
  if (bomWin != nullptr)
    bomWin->setView(view->docType() == SchView::DocType::Sch ? view : nullptr);
  docHost->setCurrentWidget(view);

  // The window's display toggles carry over to the document it shows --
  // but Mark Text Anchor Points starts OFF for each one opened, and ON for
  // a symbol, as QSpice's symbol editor shows them.
  applyRefDesHidden();
  ui->actMarkTextAnchors->setChecked(view->docType() == SchView::DocType::Sym);
  applyTextAnchorsMarked();
  // Allow Overlapping Pins is on for every symbol opened, as in QSpice,
  // and never saved.
  view->setAllowOverlappingPins(true);
  {
    const QSignalBlocker block(ui->actSymOverlapPins);
    ui->actSymOverlapPins->setChecked(true);
  }

  // What a tab change used to trigger: the actions, the properties pane
  // and the title all follow the document.
  onDocChanged();
  updtSymProps();
  updtWindowTitle();

  return view;
}

void MainWin::newDoc(SchView::DocType docType) {
  // "Untitled", with the kind shown as the extension it saves as --
  // "Untitled (.qsch)" -- and not numbered: a window holds one document,
  // and numbering across windows would mean asking every other instance.
  // Two Untitled windows cannot end up writing one file -- Save As refuses
  // a file another window has open (saveDocAs()).
  const QString label = tr("Untitled (%1)").arg(docExtension(docType));

  SchView *view = installDocView(docType, label);

  // An EMPTY tree, not no tree. Without a root node there is nothing for
  // edits to attach to: pasting into a new document would build scene
  // items whose nodes never enter any tree, so they would render and
  // then vanish on save. Giving the document a root from the start
  // means every edit path works the same as it does for an opened file.
  // A symbol starts with every record of its own, empty, so the Symbol
  // Properties pane has each to edit (Robert, 2026-11-17) -- QSpice
  // writes only the type and shorted pins for a new one. Its name comes
  // with its first save (nameSymbolOnFirstSave()).
  if (docType == SchView::DocType::Sym) {
    static const char             kNewSymbol[] = "\xAB"
                                                 "symbol\n"
                                                 "  \xAB"
                                                 "type: \xBB\n"
                                                 "  \xAB"
                                                 "description: \xBB\n"
                                                 "  \xAB"
                                                 "library file: \xBB\n"
                                                 "  \xAB"
                                                 "shorted pins: false\xBB\n"
                                                 "\xBB\n";
    const ItemTreeIO::ParseResult res =
        ItemTreeIO::readString(std::string_view(kNewSymbol), false);
    if (res.ok) {
      view->setTree(res.tree);
      updtSymProps(); // the pane is the symbol's own, now it has one
      return;
    }
    qWarning("New Symbol: its records did not parse");
  }

  ItemTree tree;
  tree.setRoot(ItemBase::makeItem(
      (docType == SchView::DocType::Sym) ? QPI::SYM : QPI::SCH));
  view->setTree(std::move(tree));
}

void MainWin::onNew() {
  NewFileDlg dlg(ui->actNewSch->icon(), ui->actNewSym->icon(),
                 ui->actNewAsciiFile->icon(), this);
  if (dlg.exec() != QDialog::Accepted) return;

  const NewFileDlg::Kind kind = dlg.chosen();
  if (kind == NewFileDlg::Kind::Symbol) {
    onNewSym();
    return;
  }
  if (kind == NewFileDlg::Kind::AsciiFile) {
    onNewAsciiFile();
    return;
  }
  onNewSch();
}

// File > New Schematic: here if this window is free, otherwise in a new
// window.
void MainWin::onNewSch() { newDocOrSpawn(SchView::DocType::Sch); }
// File > New Symbol: likewise.
void MainWin::onNewSym() { newDocOrSpawn(SchView::DocType::Sym); }

// File > New ASCII File (and QSchView's request for one): the editor for
// text files, started with a new, empty document that is its from then
// on (Robert, 2026-12-05) -- in the active document's folder, when it
// has one, so the editor's Save As starts there.
void MainWin::onNewAsciiFile() {
  QString dir = QDir::homePath();
  if (SchView *view = activeView();
      view != nullptr && !view->filePath().isEmpty())
    dir = QFileInfo(view->filePath()).absolutePath();

  const DllTools::Settings settings = DllTools::load();
  QString                  error;
  if (DllTools::newTextDocument(settings, dir, settings.textEditor, error))
    return;

  qWarning().noquote() << "New ASCII File:" << error;
  QMessageBox::critical(this, tr("New ASCII File"), error);
}

QString MainWin::docExtension(SchView::DocType docType) {
  if (docType == SchView::DocType::Sym) return QStringLiteral(".qsym");
  return QStringLiteral(".qsch");
}

void MainWin::newDocOrSpawn(SchView::DocType docType) {
  if (canReuseWindow()) {
    // The same kind as the empty document already here: replacing it
    // with another just like it would look like nothing happened.
    if (docView != nullptr && docView->docType() == docType) {
      ui->statBar->showMessage(tr("This window already holds a new, empty %1.")
                                   .arg(docType == SchView::DocType::Sym
                                            ? tr("symbol")
                                            : tr("schematic")),
                               5000);
      return;
    }

    windowUsed = true;
    newDoc(docType);
    return;
  }

  const QString kind = (docType == SchView::DocType::Sym)
                           ? QStringLiteral("sym")
                           : QStringLiteral("sch");

  spawnInstance({QString::fromLatin1(AppInstances::kNewSwitch), kind});
}

namespace {

// The extensions File > Open takes for text files -- netlists, libraries
// and notes -- and opens in the editor for text files.
const QStringList &textSuffixes() {
  static const QStringList suffixes = {
      QStringLiteral("txt"), QStringLiteral("cir"), QStringLiteral("net"),
      QStringLiteral("lib"), QStringLiteral("sp"),  QStringLiteral("spice"),
      QStringLiteral("inc"), QStringLiteral("mod"), QStringLiteral("sub"),
  };
  return suffixes;
}

bool hasSuffix(const QString &path, const QStringList &suffixes) {
  const QString suffix = QFileInfo(path).suffix();
  for (const QString &one : suffixes)
    if (suffix.compare(one, Qt::CaseInsensitive) == 0) return true;
  return false;
}

// "*.txt *.cir ...", for a file dialog's filter.
QString textPatterns() {
  QStringList patterns;
  for (const QString &suffix : textSuffixes())
    patterns.append(QStringLiteral("*.") + suffix);
  return patterns.join(QLatin1Char(' '));
}

} // namespace

void MainWin::onOpen() {
  // Several at once, as a drop opens them.  In the working folder.
  const QStringList paths = QFileDialog::getOpenFileNames(
      this, tr("Open"), dialogFolder(),
      tr("QSpice Files (*.qsch *.qsym);;Schematic Files (*.qsch);;Symbol "
         "Files (*.qsym);;Text Files (%1);;All Files (*)")
          .arg(textPatterns()));
  if (paths.isEmpty()) return;
  if (paths.size() == 1) openFile(paths.first());
  else openFiles(paths);
}

bool MainWin::canReuseWindow() const {
  // Untouched SINCE STARTUP: reused once at most, and never a window that
  // was started for a document of its own.
  if (windowUsed) return false;

  // Untitled and untouched: a window that has never held anything the
  // user would lose. Anything else gets a window of its own.
  if (docView == nullptr) return true;
  return docView->filePath().isEmpty() && docView->undoStack()->isClean() &&
         docView->undoStack()->count() == 0;
}

bool MainWin::spawnInstance(QStringList args) const {
  // Offset from THIS window, so the new one is visibly new.
  const QPoint at =
      frameGeometry().topLeft() + QPoint(kCascadeOffset, kCascadeOffset);
  args << QString::fromLatin1(AppInstances::kPosSwitch)
       << QStringLiteral("%1,%2").arg(at.x()).arg(at.y());

  // This window's working folder, for one started without a file.
  args << QString::fromLatin1(AppInstances::kFolderSwitch) << workingFolder;

  if (AppInstances::spawn(args)) return true;

  qWarning().noquote() << "Could not start another window:"
                       << QCoreApplication::applicationFilePath()
                       << logdetail::quoted(args.join(QLatin1Char(' ')));
  QMessageBox::critical(
      const_cast<MainWin *>(this), tr("Open"),
      tr("Could not start another %1 window.")
          .arg(QString::fromStdString(Version::kProgramName)));
  return false;
}

void MainWin::offerAsNewSymbol(const NodePtr &symbol) {
  QMessageBox  box(QMessageBox::Question, tr("Paste"),
                   tr("The clipboard holds a whole symbol, which can be pasted "
                       "only into a new, empty symbol. Open it as a new "
                       "symbol?"),
                   QMessageBox::Cancel, this);
  QPushButton *openBtn =
      box.addButton(tr("Open as New Symbol"), QMessageBox::AcceptRole);
  box.setDefaultButton(openBtn);
  box.exec();
  if (box.clickedButton() == openBtn) openAsNewSymbol(symbol);
}

void MainWin::openAsNewSymbol(const NodePtr &symbol) {
  // Through a file, not the clipboard: the clipboard may change before a
  // new window gets to read it.  A copy, so the file holds the symbol
  // alone.
  ItemTree tree;
  tree.setRoot(SchClpbrd::cloneSubtree(symbol));
  const QString tempPath =
      QDir(QDir::tempPath())
          .filePath(QStringLiteral("QSchEdit_Symbol_%1_%2.qsym")
                        .arg(QCoreApplication::applicationPid())
                        .arg(QDateTime::currentMSecsSinceEpoch()));
  if (tree.empty() || !ItemTreeIO::writeFile(tree, tempPath.toStdString())) {
    qWarning().noquote() << "Paste: symbol not written to a temporary file."
                         << (tree.empty() ? "Symbol empty." : "")
                         << logdetail::file(QFileInfo(tempPath).absolutePath());
    QFile::remove(tempPath);
    QMessageBox::critical(this, tr("Paste"),
                          tr("The symbol could not be written to a temporary "
                             "file:\n\n%1")
                              .arg(QDir::toNativeSeparators(tempPath)));
    return;
  }

  // An untouched window is used, as File > New Symbol would.
  if (canReuseWindow()) {
    windowUsed = true;
    newDoc(SchView::DocType::Sym);
    newSymFrom(tempPath);
    return;
  }

  // The new window deletes the file once it has read it.
  if (!spawnInstance(
          {QString::fromLatin1(AppInstances::kNewSwitch), QStringLiteral("sym"),
           QString::fromLatin1(AppInstances::kFromSwitch), tempPath}))
    QFile::remove(tempPath);
}

void MainWin::pasteSymbolInto(SchView *view, const NodePtr &symbol,
                              const QString &undoText) {
  // A tree of its own: the clipboard's nodes are not the document's.
  ItemTree tree;
  tree.setRoot(SchClpbrd::cloneSubtree(symbol));
  if (tree.empty()) return;

  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          tree.root(), sch::core::recordrules::Dest::Symbol);
  sch::core::recordrules::log(QStringLiteral("the clipboard"), omitted);
  if (!omitted.isEmpty()) {
    logdetail::keepClipboardCopy();
    SchOmittedDlg::warn(this, tr("Paste"),
                        tr("The copied symbol holds records a symbol may not "
                           "contain. They were not pasted:"),
                        omitted, QString(), tr("the clipboard"),
                        reportAction(QString(), false));
  }

  // Revert's swap: the whole document exchanged, and one Undo brings
  // back the empty symbol exactly.  Where it was drawn, not at the
  // cursor: its origin is this symbol's origin.
  const QList<QGraphicsItem *> items = SchTreeBuilder::buildTopLevelItems(tree);
  view->undoStack()->push(new RevertCmd(
      view, tree, items, undoText.isEmpty() ? tr("Paste Symbol") : undoText));
  view->zoomToFit();
  updtSymProps();
}

TextViewWin *MainWin::newTextWin() {
  TextViewWin *win = new TextViewWin(nullptr);
  textWins.removeAll(QPointer<TextViewWin>());
  textWins.append(win);

  // Over this window's corner, as the BOM opens: no owner to center on.
  win->move(frameGeometry().topLeft() +
            QPoint(kCascadeOffset * 2, kCascadeOffset * 2));
  return win;
}

void MainWin::pasteImage(SchView *view, const SchClpbrd::ClipContent &content) {
  // Files copied in File Explorer go to dropContent() instead.

  // An SVG as Insert Image stores one.  Else the picture's own file bytes
  // if the program offered them -- a JPEG stays a JPEG -- and failing
  // those the bitmap, as PNG: QSpice reads it, at a fraction of the size
  // of its own 32-bit BMP.  One unit per pixel, as QSpice pastes.
  QByteArray bytes;
  QSize      pixels;
  if (!content.svg.isEmpty())
    bytes = SchItemRect::pngFromSvg(content.svg, pixels);
  if (bytes.isEmpty() && !content.encoded.isEmpty()) {
    const QImage image = QImage::fromData(content.encoded);
    if (!image.isNull()) {
      bytes  = content.encoded;
      pixels = image.size();
    }
  }
  if (bytes.isEmpty() && !content.image.isNull()) {
    SchItemRect::writePng(content.image, bytes);
    pixels = content.image.size();
  }
  if (bytes.isEmpty()) {
    qWarning().noquote()
        << "Paste: picture not read." << logdetail::clipboard()
        << QStringLiteral("| SVG %1 bytes").arg(content.svg.size())
        << (content.encoded.isEmpty() ? QStringLiteral("| no encoded bytes")
                                      : QStringLiteral("| encoded: ") +
                                            logdetail::image(content.encoded))
        << QStringLiteral("| Qt image %1")
               .arg(content.image.isNull() ? QStringLiteral("none")
                                           : QStringLiteral("present"));
    logdetail::keepClipboardCopy(
        {{QStringLiteral("tried_encoded.bin"), content.encoded},
         {QStringLiteral("tried_svg.svg"), content.svg}});
    errordlg::Message message;
    message.title  = tr("Paste");
    message.text   = tr("The picture on the clipboard could not be read.");
    message.kept   = tr("the clipboard");
    message.report = reportAction(QString(), false);
    message.helpId = QStringLiteral("file.parse");
    showFailure(message);
    return;
  }

  QList<QPair<QByteArray, QSize>> pictures = {{bytes, pixels}};
  convertNewPictures(pictures);
  view->placeImage(pictures.first().first, pictures.first().second);
}

void MainWin::autogenerateSymbol(SchView *view, const QString &text,
                                 const QString &fileName) {
  if (view == nullptr) return;
  const bool isSym = (view->docType() == SchView::DocType::Sym);

  // Read once to know what it holds and again below as the user chooses
  // to embed it.
  const ModelText::Contents found = ModelText::read(text, true);
  if (!found.hasModel && !found.hasSubckt) return;

  // Include entire file is offered for a file holding a subcircuit.  The
  // clipboard's text is all embedded: It is what the user chose to copy.
  const bool                  fromFile        = !fileName.isEmpty();
  bool                        entireText      = false;
  bool                        excludeComments = prefs.excludeModelComments();
  const AutoSymbolDlg::Answer answer =
      AutoSymbolDlg::ask(this, text, fileName, fromFile && found.hasSubckt,
                         entireText, excludeComments, isSym);
  if (answer == AutoSymbolDlg::Answer::Cancel) return;

  if (excludeComments != prefs.excludeModelComments())
    prefs.storeExcludeModelComments(excludeComments);

  // No: The text as a comment, following the pointer.  (Never in a
  // symbol, whose dialog has no No of its own.)
  if (answer == AutoSymbolDlg::Answer::No) {
    placeAutoElement(view, AutoSymbol::comment(text).element, tr("Paste Text"));
    return;
  }

  const ModelText::Contents contents = ModelText::read(text, !excludeComments);
  const AutoSymbol::Result  result =
      AutoSymbol::build(contents, entireText || !fromFile);
  if (result.element == nullptr) {
    qWarning().noquote() << "Autogenerate Symbol:" << result.error
                         << (fromFile ? QStringLiteral("| from ") + fileName
                                      : QStringLiteral("| from the clipboard"))
                         << "| text" << logdetail::quoted(text, 400);
    // The file's text as read (decoded, saved as UTF-8).
    if (fromFile)
      sch::app::log::keepCopy(QStringLiteral("Problem_Files/") + fileName,
                              text.toUtf8());
    else logdetail::keepClipboardCopy();
    errordlg::Message message;
    message.title  = tr("Autogenerate Symbol");
    message.text   = fromFile ? tr("Could not make a symbol from %1.\n\n%2")
                                  .arg(fileName, result.error)
                              : tr("Could not make a symbol from the "
                                     "clipboard's text.\n\n%1")
                                  .arg(result.error);
    message.kept   = fromFile ? tr("the file") : tr("the clipboard");
    message.report = reportAction(QString(), false);
    message.helpId = QStringLiteral("file.parse");
    showFailure(message);
    return;
  }

  if (result.escapesFixed > 0)
    ui->statBar->showMessage(
        (result.escapesFixed == 1)
            ? tr("A backslash before n became /n in 1 line: QSpice would "
                 "read it as a line break.")
            : tr("A backslash before n became /n in %1 lines: QSpice would "
                 "read it as a line break.")
                  .arg(result.escapesFixed),
        10000);

  if (!isSym) {
    placeAutoElement(view, result.element, tr("Autogenerate Symbol"));
    return;
  }

  const NodePtr symbol = result.element->findFirstOf(QPI::SYM);
  if (symbol != nullptr) autoSymbolInto(view, symbol);
}

void MainWin::placeAutoElement(SchView *view, const NodePtr &element,
                               const QString &undoText) {
  if (element == nullptr) return;

  ItemTree tree;
  tree.setRoot(ItemBase::makeItem(QPI::SCH));
  if (tree.root() == nullptr) return;
  tree.root()->addLast(element);

  const QList<QGraphicsItem *> items = SchTreeBuilder::buildTopLevelItems(tree);
  if (items.isEmpty()) return;

  // Designators free in this document are kept; only those that clash are
  // renumbered.
  view->beginPlacement(items, /*keepFreeRefDes=*/true, undoText);
}

namespace {

// Whether a symbol document has nothing drawn: No item in its scene
// belongs to one of its records.  Its own fields -- name, type,
// description, and the like -- have no items and do not count, as in a
// new symbol (Robert, 2026-12-13).
bool nothingDrawn(const SchView *view) {
  const NodePtr root = view->tree().root();
  if (root == nullptr || view->scene() == nullptr) return true;

  QSet<const TreeNode *> records;
  for (const NodePtr &child : root->children()) records.insert(child.get());

  for (QGraphicsItem *item : view->scene()->items()) {
    if (item->parentItem() != nullptr) continue;

    const SchItemBase *base = dynamic_cast<const SchItemBase *>(item);
    if (base == nullptr || base->node() == nullptr) continue;
    if (records.contains(base->node().get())) return false;
  }
  return true;
}

} // namespace

void MainWin::autoSymbolInto(SchView *view, const NodePtr &symbol) {
  // Nothing drawn: Filled in where it is, keeping a name it already has.
  if (nothingDrawn(view)) {
    const NodePtr    root = view->tree().root();
    const ItemSymPtr current =
        (root != nullptr && root->item() != nullptr &&
         root->getEnumID() == QPI::SYM)
            ? std::static_pointer_cast<ItemSym>(root->item())
            : nullptr;
    if (current != nullptr && !current->text.getValue().empty())
      std::static_pointer_cast<ItemSym>(symbol->item())
          ->text.setValue(current->text.getValue());

    pasteSymbolInto(view, symbol, tr("Autogenerate Symbol"));
    return;
  }

  // Something drawn: A new symbol of its own, or this one replaced.
  QMessageBox  box(QMessageBox::Question, tr("Autogenerate Symbol"),
                   tr("This symbol already has a drawing. Open the new symbol "
                       "in a window of its own, or replace this symbol with "
                       "it?"),
                   QMessageBox::Cancel, this);
  QPushButton *newBtn =
      box.addButton(tr("New Symbol"), QMessageBox::AcceptRole);
  QPushButton *replaceBtn =
      box.addButton(tr("Replace"), QMessageBox::DestructiveRole);
  box.setDefaultButton(newBtn);
  box.exec();

  if (box.clickedButton() == newBtn) {
    openAsNewSymbol(symbol);
    return;
  }
  if (box.clickedButton() == replaceBtn)
    pasteSymbolInto(view, symbol, tr("Replace Symbol"));
}

void MainWin::openModelTextWindows(const QStringList &paths) {
  for (const QString &path : paths) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
      qWarning().noquote() << "Open model text:" << file.errorString() << "|"
                           << logdetail::file(path);
      QMessageBox::critical(
          this, tr("Open"),
          tr("Could not read %1:\n\n%2")
              .arg(QDir::toNativeSeparators(path), file.errorString()));
      continue;
    }
    const QByteArray bytes = file.readAll();
    const QString    name  = QFileInfo(path).fileName();

    TextViewWin *win = newTextWin();
    win->setDocTitle(name);
    dlghelp::setHelpId(win, QStringLiteral("model.text"));
    win->setFileFilters(
        {tr("Library Files (*.lib *.txt *.sub *.mod *.inc *.cir)"),
         tr("All Files (*.*)")});
    win->setSuggestedPath(QDir(dialogFolder()).filePath(name));
    win->setRawText(bytes, ModelText::decode(bytes));
    win->show();
  }
}

namespace {

// A dropped text file larger than this is read only if the user agrees.
constexpr qint64 kLargeTextBytes = 1024 * 1024;

} // namespace

void MainWin::dropContent(SchView *view, const QStringList &paths,
                          const QString &title) {
  if (view == nullptr) return;

  switch (SchClpbrd::filesUse(paths)) {
  case SchClpbrd::FilesUse::None:
    // A drop is refused before it gets here (SchView::classifyFileDrop()),
    // and Paste is not offered for these in a Release build.
    for (const QString &dropped : paths)
      qWarning().noquote() << title << "of files: not usable |"
                           << logdetail::file(dropped, 16);
    QMessageBox::warning(
        this, title,
        tr("QSchEdit takes one picture or one file of SPICE model text at a "
           "time, or several files that are all SPICE model text."));
    return;

  case SchClpbrd::FilesUse::ModelTexts:
    // Several: Each to look at and copy from, as QSpice shows them.
    openModelTextWindows(paths);
    return;

  case SchClpbrd::FilesUse::Picture: {
    QByteArray bytes;
    QSize      pixels;
    QString    error;
    if (!SchItemRect::loadImageFile(paths.first(), bytes, pixels, error)) {
      qWarning().noquote() << title << "of a picture file:" << error << "|"
                           << logdetail::file(paths.first(), 16);
      logdetail::keepFileCopy(paths.first());
      errordlg::Message message;
      message.title = title;
      message.text = errordlg::fileMessage(tr("Could not use %1 as a picture."),
                                           paths.first(), error);
      message.path  = paths.first();
      message.kept = tr("the file");
      message.report = reportAction(paths.first(), false);
      message.helpId = QStringLiteral("file.parse");
      showFailure(message);
      return;
    }
    QList<QPair<QByteArray, QSize>> pictures = {{bytes, pixels}};
    convertNewPictures(pictures);
    view->placeImages(pictures);
    return;
  }

  case SchClpbrd::FilesUse::ModelText:
    break;
  }

  const QString path = paths.first();
  const QString name = QFileInfo(path).fileName();
  QFile         file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    qWarning().noquote() << title << "of a model file:" << file.errorString()
                         << "|" << logdetail::file(path);
    QMessageBox::critical(
        this, title,
        tr("Could not read %1:\n\n%2")
            .arg(QDir::toNativeSeparators(path), file.errorString()));
    return;
  }

  if (file.size() > kLargeTextBytes) {
    const QString size =
        QLocale().formattedDataSize(file.size(), 1, QLocale::DataSizeSIFormat);
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Autogenerate Symbol"),
        tr("%1 is %2. A file this large may take a while to read.\n\n"
           "Read it anyway?")
            .arg(name, size),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;
  }

  autogenerateSymbol(view, ModelText::decode(file.readAll()), name);
}

void MainWin::convertNewPictures(QList<QPair<QByteArray, QSize>> &pictures) {
  SchItemRect::PictureFixes fixes;
  for (QPair<QByteArray, QSize> &picture : pictures) {
    if (prefs.convertToPng()) {
      const QByteArray png = SchItemRect::toPng(picture.first);
      if (!png.isEmpty()) {
        ++fixes.converted;
        fixes.bytesSaved += picture.first.size() - png.size();
        picture.first = png;
      }
    }

    // Clear areas blended with QSpice's canvas color, which it then shows
    // there.  Not an SVG picture: Its PNG is blended already.
    if (!prefs.blendWithCanvas() ||
        !SchItemRect::svgInPng(picture.first).isEmpty())
      continue;
    const QImage image = QImage::fromData(picture.first);
    if (!SchItemRect::hasTransparency(image)) continue;
    const QByteArray blended =
        SchItemRect::blendedPng(picture.first, SchItemRect::matteColor());
    if (!blended.isEmpty()) picture.first = blended;
  }
  notePictureFixes(fixes);
}

void MainWin::notePictureFixes(const SchItemRect::PictureFixes &fixes) {
  if (fixes.converted == 0) return;

  // A picture is written as hexadecimal text: Two characters a byte.
  const QString saved =
      QLocale().toString(static_cast<qlonglong>(fixes.bytesSaved * 2));
  ui->statBar->showMessage(
      (fixes.converted == 1)
          ? tr("1 picture converted to PNG: %1 bytes smaller in the file.")
                .arg(saved)
          : tr("%1 pictures converted to PNG: %2 bytes smaller in the file.")
                .arg(fixes.converted)
                .arg(saved),
      8000);
}

int MainWin::pictureCount() const {
  const SchView *view = activeView();
  if (view == nullptr || view->scene() == nullptr) return 0;

  int count = 0;
  for (QGraphicsItem *item : view->scene()->items()) {
    const SchItemRect *rect = dynamic_cast<const SchItemRect *>(item);
    if (rect != nullptr && !rect->imageBytes().isEmpty()) ++count;
  }
  return count;
}

// The size of a picture of `bytes` in the file: Written as hexadecimal
// text, two characters a byte.
static QString pictureFileSize(qsizetype bytes) {
  return QLocale().toString(static_cast<qlonglong>(bytes) * 2);
}

namespace {

// One picture in Compress Images: Its file as it is and as each choice
// would leave it, and the row's boxes.
struct CompressRow {
  SchItemRect     *rect = nullptr;
  QByteArray       bytes;      // as it is
  QByteArray       compressed; // smaller; empty if it cannot be made so
  QByteArray       stripped;   // without its SVG; empty if it hides none
  QByteArray       both;       // compressed, then without its SVG
  QTreeWidgetItem *item        = nullptr;
  QCheckBox       *compressBox = nullptr;
  QCheckBox       *svgBox      = nullptr;

  // The file as the boxes leave it.
  const QByteArray &result() const {
    const bool compress = compressBox != nullptr && compressBox->isChecked();
    const bool strip    = svgBox != nullptr && svgBox->isChecked();
    if (compress && strip) return both;
    if (compress) return compressed;
    if (strip) return stripped;
    return bytes;
  }
};

// A box centered in its cell.
QCheckBox *cellBox(QTreeWidget *list, QTreeWidgetItem *item, int column) {
  QWidget     *cell   = new QWidget(list);
  QHBoxLayout *layout = new QHBoxLayout(cell);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setAlignment(Qt::AlignCenter);
  QCheckBox *box = new QCheckBox(cell);
  layout->addWidget(box);
  list->setItemWidget(item, column, cell);
  return box;
}

} // namespace

void MainWin::onCompressImages() {
  SchView *view = activeView();
  if (view == nullptr || view->scene() == nullptr ||
      view->undoStack() == nullptr)
    return;
  QGraphicsScene *scene = view->scene();

  enum Column {
    kColCompress,
    kColStrip,
    kColWhere,
    kColFormat,
    kColPixels,
    kColSvg,
    kColNow,
    kColAfter,
    kColNote,
    kColCount
  };

  // Every picture, those inside parts' symbols too, with what each
  // choice would make of it worked out now, so the sizes are exact.
  QList<CompressRow> rows;
  for (QGraphicsItem *item : scene->items()) {
    SchItemRect *rect = dynamic_cast<SchItemRect *>(item);
    if (rect == nullptr) continue;

    CompressRow row;
    row.rect  = rect;
    row.bytes = rect->imageBytes();
    if (row.bytes.isEmpty()) continue;

    row.compressed = SchItemRect::needsPng(row.bytes)
                         ? SchItemRect::toPng(row.bytes)
                         : SchItemRect::recompressedPng(row.bytes);
    if (row.compressed.size() >= row.bytes.size()) row.compressed.clear();
    row.stripped = SchItemRect::withoutSvg(row.bytes);
    row.both     = row.compressed.isEmpty()
                       ? row.stripped
                       : SchItemRect::withoutSvg(row.compressed);
    rows.append(row);
  }

  if (rows.isEmpty()) {
    QMessageBox::information(this, tr("Compress Images"),
                             tr("There are no pictures to compress."));
    return;
  }

  QDialog dlg(this);
  dlg.setWindowTitle(tr("Compress Images"));
  QVBoxLayout *layout = new QVBoxLayout(&dlg);
  layout->addWidget(new QLabel(
      tr("Check the pictures to compress. They look the same afterward; "
         "only the file gets smaller. BMP and TIFF pictures become PNG."),
      &dlg));

  QTreeWidget *list = new QTreeWidget(&dlg);
  list->setRootIsDecorated(false);
  list->setColumnCount(kColCount);
  list->setHeaderLabels({tr("Compress"), tr("Remove SVG"), tr("Where"),
                         tr("Format"), tr("Pixels"), tr("SVG"),
                         tr("In the file now"), tr("After"), tr("Note")});
  for (int col : {kColSvg, kColNow, kColAfter})
    list->headerItem()->setTextAlignment(col,
                                         Qt::AlignRight | Qt::AlignVCenter);

  const QString svgTip =
      tr("QSpice shows the picture the same without its SVG, but QSchEdit "
         "can then no longer redraw it sharply when it is zoomed or resized: "
         "Its resolution in QSchEdit is lower.");

  for (CompressRow &row : rows) {
    const SchItemRect::ImageInfo info = SchItemRect::imageInfo(row.bytes);

    // A part's picture is found by its part; a picture on its own, by
    // where it is.
    QString where;
    if (QGraphicsItem *top = row.rect->topLevelItem(); top != row.rect) {
      where = tr("In %1's symbol").arg(SchProbe::designator(top));
    } else {
      const QPointF center = row.rect->sceneBoundingRect().center();
      where                = tr("At (%1, %2)")
                  .arg(std::lround(center.x()))
                  .arg(std::lround(center.y()));
    }

    const QString pixels = info.pixels.isValid()
                               ? QStringLiteral("%1 %2 %3")
                                     .arg(info.pixels.width())
                                     .arg(QChar(0x00D7))
                                     .arg(info.pixels.height())
                               : QString();
    const QString format =
        info.format.isEmpty() ? tr("Unreadable") : info.format;

    QString note;
    if (!row.compressed.isEmpty())
      note = SchItemRect::needsPng(row.bytes) ? tr("Becomes PNG.")
                                              : tr("Written again, smaller.");
    else if (info.format.compare(QStringLiteral("JPEG"), Qt::CaseInsensitive) ==
             0)
      note = tr("JPEG: Kept as it is.");
    else if (info.format.compare(QStringLiteral("PNG"), Qt::CaseInsensitive) ==
             0)
      note = tr("Already as small as QSchEdit can make it.");
    else note = tr("Kept as it is.");

    row.item = new QTreeWidgetItem(list);
    row.item->setText(kColWhere, where);
    row.item->setText(kColFormat, format);
    row.item->setText(kColPixels, pixels);
    row.item->setText(kColSvg, (info.svgStoredBytes > 0)
                                   ? pictureFileSize(info.svgStoredBytes)
                                   : QString());
    row.item->setText(kColNow, pictureFileSize(row.bytes.size()));
    row.item->setText(kColNote, note);
    for (int col : {kColSvg, kColNow, kColAfter})
      row.item->setTextAlignment(col, Qt::AlignRight | Qt::AlignVCenter);

    row.compressBox = cellBox(list, row.item, kColCompress);
    row.compressBox->setEnabled(!row.compressed.isEmpty());
    row.compressBox->setChecked(!row.compressed.isEmpty());

    if (!row.stripped.isEmpty()) {
      row.svgBox = cellBox(list, row.item, kColStrip);
      row.svgBox->setToolTip(svgTip);
    }
  }
  for (int col = 0; col < kColCount; ++col) list->resizeColumnToContents(col);
  layout->addWidget(list, 1);

  QLabel *total = new QLabel(&dlg);
  layout->addWidget(total);

  QDialogButtonBox *buttons = new QDialogButtonBox(&dlg);
  QPushButton      *compressBtn =
      buttons->addButton(tr("Compress"), QDialogButtonBox::AcceptRole);
  buttons->addButton(QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  layout->addWidget(buttons);

  // The After column and the total, as the boxes stand.
  const std::function<void()> recount = [&rows, total, compressBtn]() {
    int       changing = 0;
    qsizetype saved    = 0;
    for (const CompressRow &row : rows) {
      const QByteArray &result = row.result();
      row.item->setText(kColAfter, pictureFileSize(result.size()));
      if (result.size() == row.bytes.size() && result == row.bytes) continue;
      ++changing;
      saved += row.bytes.size() - result.size();
    }
    total->setText(tr("Pictures to change: %1. The file gets %2 bytes "
                      "smaller.")
                       .arg(changing)
                       .arg(pictureFileSize(saved)));
    compressBtn->setEnabled(changing > 0);
  };
  for (const CompressRow &row : rows) {
    connect(row.compressBox, &QCheckBox::toggled, &dlg, recount);
    if (row.svgBox != nullptr)
      connect(row.svgBox, &QCheckBox::toggled, &dlg, recount);
  }
  recount();

  // The current row's picture -- a part's, by its part -- selected and
  // shown on the canvas; the selection as it was afterward.
  const QList<QGraphicsItem *> selectedBefore = scene->selectedItems();
  connect(list, &QTreeWidget::currentItemChanged, &dlg,
          [&rows, scene, view](QTreeWidgetItem *current) {
            for (const CompressRow &row : rows) {
              if (row.item != current) continue;
              QGraphicsItem *top = row.rect->topLevelItem();
              scene->clearSelection();
              top->setSelected(true);
              view->ensureVisible(top);
              return;
            }
          });
  list->setCurrentItem(rows.first().item);

  // qMin(), not std::min(): <windows.h>, included here, defines min().
  dlg.resize(qMin(list->header()->length() + 60, 1000), 360);
  const bool compress = (dlg.exec() == QDialog::Accepted);

  scene->clearSelection();
  for (QGraphicsItem *item : selectedBefore) item->setSelected(true);
  if (!compress) return;

  QUndoCommand *group     = new QUndoCommand(tr("Compress Images"));
  int           nCompress = 0;
  int           nStrip    = 0;
  qsizetype     saved     = 0;
  for (const CompressRow &row : rows) {
    const QByteArray &result = row.result();
    if (result == row.bytes) continue;

    new ReplaceImageCmd(row.rect, result, row.rect->controlPoints().value(1),
                        group);
    if (row.compressBox->isChecked()) ++nCompress;
    if (row.svgBox != nullptr && row.svgBox->isChecked()) ++nStrip;
    saved += row.bytes.size() - result.size();
  }
  if (group->childCount() == 0) {
    delete group;
    return;
  }
  view->undoStack()->push(group);

  QStringList did;
  if (nCompress == 1) did.append(tr("Compressed 1 picture"));
  else if (nCompress > 1)
    did.append(tr("Compressed %1 pictures").arg(nCompress));
  if (nStrip == 1)
    did.append(nCompress > 0 ? tr("removed the SVG from 1 picture")
                             : tr("Removed the SVG from 1 picture"));
  else if (nStrip > 1)
    did.append((nCompress > 0 ? tr("removed the SVG from %1 pictures")
                              : tr("Removed the SVG from %1 pictures"))
                   .arg(nStrip));

  QMessageBox::information(
      this, tr("Compress Images"),
      did.join(tr(" and ")) +
          tr(". The file is %1 bytes smaller.").arg(pictureFileSize(saved)) +
          QStringLiteral("\n\n") + tr("Edit > Undo puts them back."));
}

void MainWin::onSymCopyToClipboard() {
  SchView *view = activeView();
  if (view == nullptr || view->docType() != SchView::DocType::Sym) return;
  if (view->tree().empty()) return;

  SchClpbrd::copySymbolToClpbrd(view->tree().root());
  ui->statBar->showMessage(tr("Symbol copied to the clipboard."), 3000);
}

void MainWin::newSymFrom(const QString &tempPath) {
  ItemTreeIO::ParseResult res =
      ItemTreeIO::readFile(tempPath.toStdString(), false);

  // The records as the clipboard gave them, for a report if they do not
  // read or some are left out -- the file is removed now.
  QByteArray copied;
  {
    QFile file(tempPath);
    if (file.open(QIODevice::ReadOnly)) copied = file.readAll();
  }
  QFile::remove(tempPath);
  const QString copyName =
      QStringLiteral("Problem_Files/Clipboard/symbol.qsym");

  SchView *view = activeView();
  if (view == nullptr || view->docType() != SchView::DocType::Sym) return;

  const bool isSymbol = res.ok && !res.tree.empty() &&
                        res.tree.root()->item() != nullptr &&
                        res.tree.root()->item()->getEnumID() == QPI::SYM;
  if (!isSymbol) {
    qWarning().noquote() << "New symbol from the clipboard: not read --"
                         << QString::fromStdString(res.error);
    sch::app::log::keepCopy(copyName, copied);
    errordlg::Message message;
    message.title = tr("Open as New Symbol");
    message.text =
        tr("The copied symbol could not be read.\n\n%1")
            .arg(res.ok ? tr("The records are not a symbol.")
                        : errordlg::parseErrorText(
                              QString::fromStdString(res.error), res.line));
    message.kept   = tr("the copied symbol");
    message.report = reportAction(QString(), false);
    message.helpId = QStringLiteral("file.parse");
    showFailure(message);
    return;
  }

  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          res.tree.root(), sch::core::recordrules::Dest::Symbol);
  sch::core::recordrules::log(QStringLiteral("the copied symbol"), omitted);

  // As opening a .qsym does: The drawing built from the records first,
  // then the records given to the view.
  SchTreeBuilder::populateScene(res.tree, view->scene());
  view->setTree(res.tree);
  view->zoomToFit();
  updtSymProps();

  // Not the file it came from, which is gone: an untitled symbol, unsaved
  // -- closing it asks, and its first save names it.
  view->undoStack()->resetClean();

  // Said once the window is up: this runs before it is shown when the
  // window was started for it.
  if (!omitted.isEmpty()) {
    sch::app::log::keepCopy(copyName, copied);
    const std::function<void()> report = reportAction(QString(), false);
    QTimer::singleShot(0, this, [this, omitted, report]() {
      SchOmittedDlg::warn(this, tr("Open as New Symbol"),
                          tr("The copied symbol holds records a symbol may "
                             "not contain. They were left out:"),
                          omitted, QString(), tr("the copied symbol"), report);
    });
  }
}

bool MainWin::checkOpenElsewhere(const QString &path, QWidget *dlgParent) {
  const quintptr other = AppInstances::findWindowWithFile(this, path);
  if (other == 0) return false;

  bool                toAll  = false;
  const OpenElsewhere answer = askOpenElsewhere(path, dlgParent, false, toAll);
  if (answer == OpenElsewhere::OpenCopy) return false;
  if (answer == OpenElsewhere::BringToFront) AppInstances::activate(other);
  return true;
}

MainWin::OpenElsewhere MainWin::askOpenElsewhere(const QString &path,
                                                 QWidget       *dlgParent,
                                                 bool offerAll, bool &toAll) {
  QMessageBox box(QMessageBox::Warning, tr("Already Open"),
                  tr("This file is already open in another window:\n\n%1")
                      .arg(QDir::toNativeSeparators(path)),
                  QMessageBox::NoButton, dlgParent);

  QPushButton *bringBtn =
      box.addButton(tr("Bring to Front"), QMessageBox::AcceptRole);
  QPushButton *copyBtn =
      box.addButton(tr("Open Another Copy"), QMessageBox::DestructiveRole);
  QPushButton *cancelBtn = box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(bringBtn);

  QCheckBox *allBox = nullptr;
  if (offerAll) {
    allBox = new QCheckBox(tr("Apply to all"), &box);
    box.setCheckBox(allBox);
  }

  // Escape and the title bar's X both CANCEL: nothing opened, nothing
  // brought forward.
  box.setEscapeButton(cancelBtn);
  box.exec();

  toAll = (allBox != nullptr && allBox->isChecked());
  if (box.clickedButton() == bringBtn) return OpenElsewhere::BringToFront;
  if (box.clickedButton() == copyBtn) return OpenElsewhere::OpenCopy;
  return OpenElsewhere::Cancel;
}

bool MainWin::openByExtension(const QString &path) {
  if (hasSuffix(path, {QStringLiteral("qsch"), QStringLiteral("qsym")}))
    return false;

  if (hasSuffix(path, textSuffixes())) {
    openInTextEditor(path);
    return true;
  }

  qWarning().noquote() << "Open: not a file QSchEdit opens:" << path;
  QMessageBox::information(
      this, tr("Open"),
      tr("%1 cannot be opened.\n\nSchematics (.qsch) and symbols (.qsym) "
         "open here. Text files (.%2) open in the editor for text files.")
          .arg(QDir::toNativeSeparators(path),
               textSuffixes().join(QStringLiteral(", ."))));
  return true;
}

void MainWin::openInTextEditor(const QString &path) {
  const DllTools::Settings settings = DllTools::load();
  QString                  error;
  if (DllTools::openTextFile(settings, path, settings.textEditor, error))
    return;

  qWarning().noquote() << "Open:" << error;
  QMessageBox::critical(this, tr("Open"), error);
}

void MainWin::openFiles(const QStringList &allPaths) {
  // Text files to their editor, and files of no kind QSchEdit opens
  // refused, first: the rest are schematics and symbols.
  QStringList paths;
  for (const QString &path : allPaths)
    if (!openByExtension(path)) paths.append(path);
  if (paths.isEmpty()) return;

  const int limit = prefs.dropConfirmCount();
  if (limit > 0 && paths.size() > limit) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Open Files"),
        tr("Open %1 files? Each opens in a window of its own.")
            .arg(paths.size()),
        QMessageBox::Open | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer != QMessageBox::Open) return;
  }

  // Those open in another window first, so "Apply to all" is offered
  // only when there is more than one to apply it to.
  QList<quintptr> others;
  int             openElsewhere = 0;
  for (const QString &path : paths) {
    const bool here =
        docView != nullptr && AppInstances::samePath(docView->filePath(), path);
    const quintptr other =
        here ? 0 : AppInstances::findWindowWithFile(this, path);
    others.append(other);
    if (other != 0) ++openElsewhere;
  }

  bool          answered = false; // "Apply to all" ticked
  OpenElsewhere standing = OpenElsewhere::Cancel;

  for (qsizetype i = 0; i < paths.size(); ++i) {
    const QString &path  = paths.at(i);
    const quintptr other = others.at(i);

    if (other == 0) {
      openFile(path, false, true);
      continue;
    }

    OpenElsewhere answer = standing;
    if (!answered) {
      bool toAll = false;
      answer     = askOpenElsewhere(path, this, openElsewhere > 1, toAll);
      answered   = toAll;
      standing   = answer;
    }

    if (answer == OpenElsewhere::BringToFront) AppInstances::activate(other);
    else if (answer == OpenElsewhere::OpenCopy) openFile(path, false, true);
  }
}

void MainWin::openFile(const QString &path, bool demo, bool asked) {
  if (openByExtension(path)) return;

  // The SAME file in this window: nothing to do.
  if (docView != nullptr && AppInstances::samePath(docView->filePath(), path))
    return;

  if (!asked && checkOpenElsewhere(path, this)) return;

  if (!canReuseWindow()) {
    // Read here first (Robert, 2026-12-18): A file that cannot be read is
    // reported in THIS window, where the user asked for it, and no window
    // is started for it.  The new window reads it again; it is quick.
    const ItemTreeIO::ParseResult res = sch::app::readDocument(path);
    if (!res.ok) {
      reportOpenFailure(path, QString::fromStdString(res.error), res.line);
      return;
    }

    // -copy: the check above has been made, and answered.
    QStringList args = {path, QString::fromLatin1(AppInstances::kCopySwitch)};
    if (demo) args << QString::fromLatin1(AppInstances::kDemoSwitch);
    spawnInstance(args);
    return;
  }

  // An open that fails leaves the window as it was: Still free to reuse.
  windowUsed = true;
  if (!loadFile(path, demo)) windowUsed = false;
}

bool MainWin::loadFile(const QString &path, bool demo) {
  const ItemTreeIO::ParseResult res = sch::app::readDocument(path);
  if (!res.ok) {
    reportOpenFailure(path, QString::fromStdString(res.error), res.line);
    return false;
  }

  int nodeCount = 0;
  res.tree.preOrder([&nodeCount](const NodePtr &, int) { ++nodeCount; });

  qInfo().noquote() << "Parsed" << path << "- nodes:" << nodeCount;

  // Opens a tab and builds the visual scene from the parsed tree via
  // SchTreeBuilder. All element types have a wrapper class now (see
  // SchTreeBuilder), though several have known limitations -- see their
  // individual files for specifics (SchItemPin's label isn't rendered,
  // SchItemZigzag's waveform is an approximation, etc.).
  const QFileInfo        info(path);
  const SchView::DocType docType =
      (info.suffix().compare("qsym", Qt::CaseInsensitive) == 0)
          ? SchView::DocType::Sym
          : SchView::DocType::Sch;

  // Records the editor does not allow where they are (a wire inside a
  // symbol, a pin at a schematic's top level, ...) are left out BEFORE
  // anything is built from the tree -- see SchRecordRules. Undo cannot
  // bring them back: they were never part of the document.
  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          res.tree.root(), docType == SchView::DocType::Sym
                               ? sch::core::recordrules::Dest::Symbol
                               : sch::core::recordrules::Dest::Schematic);
  sch::core::recordrules::log(info.fileName(), omitted);

  // SVG pictures whose PNG no longer matches their size or QSpice's canvas
  // color -- resized in QSpice, which keeps the SVG but stretches the old
  // PNG -- get a new PNG.  Not an edit: The document is not marked
  // changed.  The file catches up when next saved.  Copying and
  // exporting see the new PNG at once.
  const SchItemRect::PictureFixes fixes =
      SchItemRect::fixPictures(res.tree.root(), false);
  if (fixes.svgRedrawn > 0)
    qInfo().noquote() << "Opened" << info.fileName() << "-" << fixes.svgRedrawn
                      << "SVG picture PNG(s) redrawn";

  // LOOKUP symbols are rebuilt from the Repository, as QSpice does on
  // opening a schematic (SchLookup.h).
  SchLookup::Report lookups;
  if (docType == SchView::DocType::Sch)
    lookups = SchLookup::rebuildAll(res.tree.root());

  SchView *view = installDocView(docType, info.fileName());

  SchTreeBuilder::populateScene(res.tree, view->scene());
  SchLookup::showWarnings(view->scene()->items(), lookups);
  view->zoomToFit();

  // Retained for the life of the document -- wrapper items hold
  // shared_ptr references into the SAME ItemXxx objects this tree owns,
  // so edits already made via moveTo() are reflected here with no
  // separate sync step; keeping the tree alive is all Save needs.
  view->setTree(res.tree);
  view->setFilePath(path);

  // Junctions are NOT derived on load: the file's stand as written, and
  // only connecting or disconnecting wires changes them later. What is
  // recorded here is the wiring they are measured from -- after
  // setTree(), since the model is built from the view's tree.
  //
  // Auditing on load as well as after edits distinguishes "this file
  // arrived like this" from "an edit here broke it".
  SchConnect::setJunctionBaseline(view->scene(), view->tree().root());
  SchConnect::auditPinGrid(view->scene(),
                           QStringLiteral("on load: %1").arg(info.fileName()));

  // A demo joins the recent list only once it has been saved somewhere of
  // the user's own -- see writeDoc().
  view->setProperty(kDemoProp, demo);
  if (!demo) {
    prefs.addRecentFile(path);
    rebuildRecentFilesMenu();
    setWorkingFolderFrom(path);
  }

  // What was left out makes the document differ from the file: it is
  // MODIFIED from the start, so closing prompts and Save writes the file
  // without those records. Revert sets it again from the file it reads.
  view->setProperty(kOmittedOnLoadProp, !omitted.isEmpty());
  if (!omitted.isEmpty()) view->undoStack()->resetClean();

  // A rebuild that changed records is a change to the document, as it is
  // in QSpice -- which offers to save it.
  if (!lookups.changed.isEmpty()) view->undoStack()->resetClean();
  if (lookups.any())
    reportLookup(lookups.problems, lookups.changed, lookups.notes);

  // The view's file path is set after it was installed, so the title is
  // brought up to date here -- and the Symbol Properties pane, which a
  // symbol fills from its records.
  updtWindowTitle();
  updtSymProps();

  // And Print, Export as SVG, Copy Bitmap and Find: the view was
  // installed EMPTY, and they were judged then -- disabled until the
  // first edit (Robert, 2026-11-21).
  updtContentActs();

  if (!omitted.isEmpty()) warnOmitted(path, omitted);
  return true;
}

void MainWin::warnOmitted(
    const QString                                &path,
    const QList<sch::core::recordrules::Omitted> &omitted) {
  // The file as it is, records and all: The report's copy of the document
  // is written from what was loaded, without them.
  logdetail::keepFileCopy(path);

  // After the window is up, not from inside the load: a file opened from
  // the command line loads before the window is shown.
  const QString               fileName = QFileInfo(path).fileName();
  const std::function<void()> report   = reportAction(path, false);
  QTimer::singleShot(0, this, [this, fileName, omitted, report]() {
    SchOmittedDlg::warn(this, tr("Records Omitted"),
                        tr("%1 contains records that are not allowed where "
                           "they are. They were "
                           "left out:")
                            .arg(fileName),
                        omitted,
                        tr("The document is marked as modified: saving it "
                           "writes the file without "
                           "them. The log lists every record."),
                        tr("the file"), report);
  });
}

void MainWin::showFailure(const errordlg::Message &message) {
  if (isVisible()) {
    errordlg::show(this, message);
    return;
  }

  // Started for a file that failed: The window first, then the message
  // over it, so it is plain which window it belongs to.
  QTimer::singleShot(0, this,
                     [this, message]() { errordlg::show(this, message); });
}

std::function<void()> MainWin::reportAction(const QString &failedPath,
                                            bool           documentOff) {
  const QString folder =
      failedPath.isEmpty() ? QString() : QFileInfo(failedPath).absolutePath();
  return [this, folder, documentOff]() {
    saveDiagReport(folder.isEmpty() ? reportFolder() : folder, documentOff);
  };
}

void MainWin::reportOpenFailure(const QString &path, const QString &error,
                                int line) {
  qWarning().noquote() << "Open failed:" << path << "-" << error << "|"
                       << logdetail::file(path, 16) << failingLine(path, line);
  logdetail::keepFileCopy(path);
  lastFailedPath = path;

  errordlg::Message message;
  message.title  = tr("Open");
  message.text   = errordlg::fileMessage(tr("Could not open %1."), path,
                                         errordlg::parseErrorText(error, line));
  message.path   = path;
  message.kept   = tr("the file");
  message.report = reportAction(path, true);
  message.helpId = QStringLiteral("file.parse");
  showFailure(message);
}

bool MainWin::startWith(const AppInstances::StartArgs &args) {
  // Read and checked in main(): Any error there stopped the program
  // before this window was made.
  const QString &path     = args.path;
  const QString &newKind  = args.newKind;
  const QString &fromPath = args.fromPath; // the symbol for -new sym
  const QString &pos      = args.pos;
  const bool     copy     = args.copy;
  const bool     demo     = args.demo;
  parentSchPath           = args.parentPath;

  // Placed before anything is shown. Only if that point is on a screen
  // that still exists -- a saved position from a monitor since removed
  // would put the window where nobody can see it.
  const QStringList xy = pos.split(QLatin1Char(','));
  if (xy.size() == 2) {
    const QPoint at(xy.at(0).toInt(), xy.at(1).toInt());
    if (QGuiApplication::screenAt(at) != nullptr) move(at);
  }

  // Started from another window: Its working folder, until a file opened
  // here replaces it.
  if (!args.folder.isEmpty() && QFileInfo(args.folder).isDir())
    workingFolder = QDir::toNativeSeparators(args.folder);

  // Started FOR a document -- a new one, or a file -- the window is not
  // free for File > New to reuse.
  if (!newKind.isEmpty() || !path.isEmpty()) windowUsed = true;

  if (newKind == QLatin1String("sym")) {
    newDoc(SchView::DocType::Sym);
    if (!fromPath.isEmpty()) newSymFrom(fromPath);
  }

  if (path.isEmpty()) return true;

  // Opened by double-click or from the command line: the same "already
  // open?" question as File > Open -- unless the instance that started
  // this one has asked it already. The window is not shown yet, so the
  // question has no parent; answering "bring to front" ends this
  // instance before it ever appears.
  if (!copy && checkOpenElsewhere(path, nullptr)) return false;

  // A file that fails leaves an untitled window, free to reuse, with the
  // message over it once shown -- and the evidence for a report.
  if (!loadFile(path, demo)) windowUsed = false;
  return true;
}

void MainWin::rebuildRecentFilesMenu() {
  ui->menuOpenRecent->clear();

  const QStringList recent = prefs.recentFiles();
  if (recent.isEmpty()) {
    QAction *placeholder =
        ui->menuOpenRecent->addAction(tr("(No Recent Files)"));
    placeholder->setEnabled(false);
    return;
  }

  for (const QString &path : recent) {
    QAction *act = ui->menuOpenRecent->addAction(path);
    connect(act, &QAction::triggered, this,
            [this, path]() { openRecentFile(path); });
  }
}

void MainWin::openRecentFile(const QString &path) {
  // A recent entry can outlive its file -- moved, renamed, deleted, or
  // on a drive that is not mounted today. Checked HERE rather than
  // leaving openFile() to fail, so the answer can be "shall I forget
  // it?" instead of only "that did not work".
  if (QFileInfo::exists(path)) {
    openFile(path);
    return;
  }

  QMessageBox box(QMessageBox::Warning, tr("File Not Found"),
                  tr("This file no longer exists:\n\n%1")
                      .arg(QDir::toNativeSeparators(path)),
                  QMessageBox::NoButton, this);

  QPushButton *forget =
      box.addButton(tr("Remove from List"), QMessageBox::AcceptRole);
  box.addButton(tr("Keep"), QMessageBox::RejectRole);

  // KEEP is the default: a file on a disconnected drive comes back, and
  // dropping it on a stray Enter would lose the entry for good.
  box.setDefaultButton(qobject_cast<QPushButton *>(box.buttons().last()));
  box.exec();

  if (box.clickedButton() != forget) return;

  prefs.removeRecentFile(path);
  rebuildRecentFilesMenu();
}

void MainWin::onDocChanged() {
  updtActsForCurrTab();
  updtUndoRedoActs();
  updtEditActs();
}

// With the mouse over the symbol browser's preview, the zoom commands
// act on the preview, not the schematic (Robert, 2026-10-24) -- so
// whatever keys they are given work there too.
void MainWin::onZoomIn() {
  if (SymPreview *preview = hoveredSymPreview()) {
    preview->zoomIn();
    return;
  }
  if (SchView *currView = activeView()) currView->zoomIn();
}

void MainWin::onZoomOut() {
  if (SymPreview *preview = hoveredSymPreview()) {
    preview->zoomOut();
    return;
  }
  if (SchView *currView = activeView()) currView->zoomOut();
}

void MainWin::onZoomToFit() {
  if (SymPreview *preview = hoveredSymPreview()) {
    preview->zoomToFit();
    return;
  }
  if (SchView *currView = activeView()) currView->zoomToFit();
}

SymPreview *MainWin::hoveredSymPreview() const {
  return (symIpPnl != nullptr) ? symIpPnl->hoveredPreview() : nullptr;
}

// While an inline text edit is open these act on that session's own
// history, never on the document stack -- undoing a DOCUMENT command
// behind the edit box would leave the editor's buffer describing an
// element that had changed underneath it, and Enter would then commit
// that stale text over the restored state.
void MainWin::onUndo() {
  if (SchView *currView = activeView()) {
    if (currView->textEditUndo()) return;
    currView->undoStep();
  }
}

void MainWin::onRedo() {
  if (SchView *currView = activeView()) {
    if (currView->textEditRedo()) return;
    currView->undoStack()->redo();
  }
}

// "This file has 3 unsaved changes." -- one per undo step since the
// last save. No count when the saved state cannot be reached by undo (an
// undo past it followed by an edit; records left out on load): only that
// there are changes.
QString MainWin::unsavedChangesText(const QUndoStack *stack) {
  const int clean = stack->cleanIndex();
  if (clean < 0) return tr("This file has unsaved changes.");

  const int count = std::abs(stack->index() - clean);
  return (count == 1) ? tr("This file has 1 unsaved change.")
                      : tr("This file has %1 unsaved changes.").arg(count);
}

QMessageBox::StandardButton MainWin::askUnsaved(const SchView *view,
                                                UnsavedAsk     purpose) {
  const QString changes = unsavedChangesText(view->undoStack());

  if (purpose == UnsavedAsk::Revert) {
    QMessageBox  ask(QMessageBox::Warning, tr("Revert"),
                     tr("%1 Are you sure that you want to revert?").arg(changes),
                     QMessageBox::Cancel, this);
    QPushButton *revertBtn =
        ask.addButton(tr("&Revert"), QMessageBox::DestructiveRole);
    ask.setDefaultButton(QMessageBox::Cancel);
    ask.exec();
    return (ask.clickedButton() == revertBtn) ? QMessageBox::Discard
                                              : QMessageBox::Cancel;
  }

  const QMessageBox::StandardButton choice = QMessageBox::warning(
      this, tr("Unsaved Changes"),
      tr("%1 Do you want to save them before closing?").arg(changes),
      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
      QMessageBox::Cancel); // a reflexive Enter neither saves nor loses

  if (choice == QMessageBox::Save || choice == QMessageBox::Discard)
    return choice;
  return QMessageBox::Cancel;
}

// Revert: the file read again from disk, as ONE UNDOABLE STEP (RevertCmd)
// -- one Undo brings back what was there before. Asked first. The view's
// zoom and position stay.
void MainWin::onRevert() {
  SchView *currView = activeView();
  if (currView == nullptr) return;

  QUndoStack *stack = currView->undoStack();
  if (stack->isClean()) return;

  // Not with content floating or text open in an editor: both hold items
  // the swap would take away.
  if (currView->isPlacing() || currView->isTextEditing()) return;

  // An untitled document has no file to go back to.
  const QString path = currView->filePath();
  if (path.isEmpty()) return;

  if (askUnsaved(currView, UnsavedAsk::Revert) != QMessageBox::Discard) return;

  // Read as Open reads it -- a symbol's header optional, records the
  // editor does not allow left out.
  const bool              isSym = currView->docType() == SchView::DocType::Sym;
  ItemTreeIO::ParseResult res   = sch::app::readDocument(path);
  if (!res.ok) {
    qWarning().noquote() << "Revert failed:"
                         << QString::fromStdString(res.error) << "|"
                         << logdetail::file(path, 16)
                         << failingLine(path, res.line);
    logdetail::keepFileCopy(path);
    errordlg::Message message;
    message.title = tr("Revert");
    message.text  = errordlg::fileMessage(
        tr("Could not open %1."), path,
        errordlg::parseErrorText(QString::fromStdString(res.error), res.line));
    message.path   = path;
    message.kept   = tr("the file");
    message.report = reportAction(path, false);
    message.helpId = QStringLiteral("file.parse");
    showFailure(message);
    return;
  }

  const QString fileName = QFileInfo(path).fileName();
  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          res.tree.root(), isSym ? sch::core::recordrules::Dest::Symbol
                                 : sch::core::recordrules::Dest::Schematic);
  sch::core::recordrules::log(fileName, omitted);

  const QList<QGraphicsItem *> items =
      SchTreeBuilder::buildTopLevelItems(res.tree);
  stack->push(new RevertCmd(currView, res.tree, items));

  // The document now IS the file -- unless records were left out, which
  // keeps it modified until saved, as on load.
  currView->setProperty(kOmittedOnLoadProp, !omitted.isEmpty());
  if (omitted.isEmpty()) stack->setClean();
  else stack->resetClean();

  updtWindowTitle();
  if (!omitted.isEmpty()) warnOmitted(path, omitted);
}

bool MainWin::saveDocAs(SchView *view) {
  if (view == nullptr) return false;

  const SchView::DocType docType = view->docType();
  const QString          ext     = docExtension(docType);
  const QString          filter  = (docType == SchView::DocType::Sym)
                                       ? tr("QSpice Symbol (*.qsym)")
                                       : tr("QSpice Schematic (*.qsch)");

  // An untitled document or a demo starts in the working folder --
  // a demo under its own name; anything else beside its own file.
  const bool    demo      = view->property(kDemoProp).toBool();
  const QString name      = view->filePath().isEmpty()
                                ? tr("Untitled") + ext
                                : QFileInfo(view->filePath()).fileName();
  const QString suggested = (view->filePath().isEmpty() || demo)
                                ? QDir(dialogFolder()).filePath(name)
                                : view->filePath();

  // Asked again until the name is one no other window has open: two
  // windows writing one file would each overwrite the other's work, and
  // neither would know. (A file that exists but is open nowhere is the
  // dialog's own "replace?" question.)
  QString path = suggested;
  while (true) {
    path = QFileDialog::getSaveFileName(this, tr("Save As"), path, filter);
    if (path.isEmpty()) return false; // canceled

    // The dialog does not always append the extension.  A schematic or
    // a symbol always has its own.
    if (!path.endsWith(ext, Qt::CaseInsensitive)) path += ext;

    if (AppInstances::findWindowWithFile(this, path) == 0) break;

    QMessageBox::warning(this, tr("Save As"),
                         tr("%1 is open in another window.\n\nClose it "
                            "there, or choose another name.")
                             .arg(QDir::toNativeSeparators(path)));
  }

  // No longer the installation's demo: from here on it is the user's
  // file, saved like any other. Cleared BEFORE saving, or saveDoc() would
  // send it straight back here.
  view->setProperty(kDemoProp, false);

  view->setFilePath(path);

  // The title follows the file.
  view->setProperty(kBaseTabLblProp, QFileInfo(path).fileName());
  updtWindowTitle();

  return saveDoc(view);
}

bool MainWin::saveDoc(SchView *view) {
  if (view == nullptr) return false;

  // Never saved before: ask where. Previously this refused outright,
  // which also meant a new document could never be saved at all.
  if (view->filePath().isEmpty()) return saveDocAs(view);

  // A demo is never written back to the installation: its first Save
  // asks where, as QSpice's does.
  if (view->property(kDemoProp).toBool()) return saveDocAs(view);

  // Another window has the same file open -- "Open Another Copy" -- and
  // saving here overwrites whatever it holds. Allowed, but not silently.
  if (AppInstances::findWindowWithFile(this, view->filePath()) != 0) {
    const QMessageBox::StandardButton choice = QMessageBox::warning(
        this, tr("Save"),
        tr("%1 is also open in another window.\n\nSaving here will "
           "overwrite it, including any changes saved from there.")
            .arg(QDir::toNativeSeparators(view->filePath())),
        QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel);

    if (choice != QMessageBox::Save) return false;
  }

  if (view->tree().empty()) {
    QMessageBox::warning(this, tr("Save"),
                         tr("This document has no content to save."));
    return false;
  }

  QString error;
  if (writeDoc(view, error)) return true;

  qWarning().noquote() << "Save failed:" << logdetail::quoted(error) << "|"
                       << logdetail::file(view->filePath()) << "|"
                       << logdetail::file(
                              QFileInfo(view->filePath()).absolutePath());
  QMessageBox::critical(this, tr("Save"), error);
  return false;
}

bool MainWin::writeDoc(SchView *view, QString &error) {
  error.clear();
  if (view == nullptr || view->filePath().isEmpty()) {
    error = tr("The document has no file to save to.");
    return false;
  }

  nameSymbolOnFirstSave(view);

  // Serialized here and written with QFile, rather than through
  // ItemTreeIO::writeFile().
  //
  // Two reasons. QString::toStdString() produces UTF-8, while a narrow
  // std::ofstream path on Windows is interpreted in the ANSI code page
  // -- so any non-ASCII character in the path silently fails to open.
  // And writeFile() reports failure as a bare false, swallowing the
  // reason; QFile gives an errorString worth putting in front of the
  // user.
  const std::string data = ItemTreeIO::writeString(view->tree());

  if (data.empty()) {
    error = tr("The document produced no output -- nothing was written to:\n%1")
                .arg(view->filePath());
    return false;
  }

  QFile file(view->filePath());
  if (!file.open(QIODevice::WriteOnly)) {
    error = tr("Could not open file for writing:\n%1\n\n%2")
                .arg(view->filePath(), file.errorString());
    return false;
  }

  const qint64 want    = static_cast<qint64>(data.size());
  const qint64 written = file.write(data.data(), want);
  file.close();

  if (written != want) {
    error = tr("Wrote only %1 of %2 bytes to:\n%3\n\n%4")
                .arg(written)
                .arg(want)
                .arg(view->filePath(), file.errorString());
    return false;
  }

  qInfo().noquote() << "Saved" << view->filePath() << "-" << want << "bytes";

  // A saved file joins the recent list, exactly as an opened one does.
  //
  // Only opening did this before, so a document created here and saved
  // never appeared in the list until it was opened again -- which is
  // precisely the file most likely to be wanted next.
  //
  // Placed AFTER the write succeeds: a path that could not be written
  // has no business being offered as somewhere to return to.
  prefs.addRecentFile(view->filePath());
  rebuildRecentFilesMenu();
  setWorkingFolderFrom(view->filePath());

  view->undoStack()->setClean();
  view->setProperty(kOmittedOnLoadProp, false);
  return true;
}

void MainWin::openSymbolCopy(const NodePtr &component, const QString &fileName,
                             bool asText) {
  const NodePtr symNode =
      (component != nullptr) ? component->findFirstOf(QPI::SYM) : nullptr;
  if (symNode == nullptr) {
    QApplication::beep();
    return;
  }

  // The symbol alone, as its .qsym holds it -- a COPY: the library's own
  // tree serves the browser.
  ItemTree tree;
  tree.setRoot(SchClpbrd::cloneSubtree(symNode));
  const std::string written = ItemTreeIO::writeString(tree);
  const QByteArray  bytes(written.data(),
                          static_cast<qsizetype>(written.size()));

  // Named after its file; else the symbol's own name; else "Symbol".
  const ItemSymPtr rec  = std::static_pointer_cast<ItemSym>(symNode->item());
  QString          name = fileName;
  if (name.isEmpty() && rec != nullptr)
    name = sch::core::decodeQSpiceString(rec->text.getValue()).trimmed();
  if (name.isEmpty()) name = tr("Symbol");
  const QString copyName = name + QStringLiteral(".qsym");

  // As ASCII text: read-only, to be saved elsewhere if wanted. Shown
  // without the file's four-byte header.
  if (asText) {
    TextViewWin *win = newTextWin();
    win->setDocTitle(tr("%1 (copy)").arg(copyName));
    dlghelp::setHelpId(win, QStringLiteral("symbol.text"));
    win->setFileFilters({tr("QSpice Symbol (*.qsym)"), tr("All Files (*.*)")});
    win->setSuggestedPath(QDir(dialogFolder()).filePath(copyName));
    win->setRawText(bytes, sch::core::decodeCp1252(bytes.mid(4)));
    win->show();
    return;
  }

  // To edit: written to a file of this process's own in the temporary
  // folder, and opened from there as a DEMO is -- its first Save asks
  // where, starting in the working folder, and it never joins the
  // recent list from there.
  const QString dir =
      QDir(QDir::tempPath())
          .filePath(QStringLiteral("QSchEdit-%1")
                        .arg(QCoreApplication::applicationPid()));
  QDir().mkpath(dir);
  const QString path = QDir(dir).filePath(copyName);

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
      file.write(bytes) != bytes.size()) {
    qWarning().noquote() << "Open Copy: not written:" << file.errorString()
                         << "|" << logdetail::file(path);
    QMessageBox::critical(
        this, tr("Open Copy"),
        tr("Could not write the copy:\n%1\n\n%2")
            .arg(QDir::toNativeSeparators(path), file.errorString()));
    return;
  }
  file.close();

  openFile(path, /*demo=*/true);
}

void MainWin::nameSymbolOnFirstSave(SchView *view) {
  if (view == nullptr || view->docType() != SchView::DocType::Sym) return;

  const NodePtr root = view->tree().root();
  if (root == nullptr || root->getEnumID() != QPI::SYM) return;

  const ItemSymPtr rec = std::static_pointer_cast<ItemSym>(root->item());
  if (rec == nullptr || !rec->text.getValue().empty()) return;

  // One word, as the record holds it: spaces become underscores.
  QString name = QFileInfo(view->filePath()).completeBaseName();
  for (QChar &ch : name)
    if (ch.isSpace()) ch = QLatin1Char('_');

  // Not an edit: no undo step, and the document is saved right after.
  rec->text.setValue(sch::core::encodeQSpiceString(name));
}

void MainWin::onSave() {
  if (SchView *currView = activeView()) saveDoc(currView);
}

void MainWin::onSaveAs() {
  if (SchView *currView = activeView()) saveDocAs(currView);
}

bool MainWin::confirmCloseTab(SchView *view) {
  if (view == nullptr || view->undoStack()->isClean()) return true;

  const QMessageBox::StandardButton choice =
      askUnsaved(view, UnsavedAsk::Close);
  if (choice == QMessageBox::Save) return saveDoc(view);

  // Closed only on an explicit Discard: Cancel, Escape, or the box closed
  // any other way keeps the document.
  return choice == QMessageBox::Discard;
}

void MainWin::onCut() {
  SchView *currView = activeView();
  if (currView == nullptr) return;

  // An open inline text edit takes the clipboard actions over: while
  // one is up, Cut/Copy/Paste mean the text in the box, not the
  // schematic selection (which is necessarily empty anyway -- entering
  // live-edit clears it).
  if (currView->textEditCut()) return;

  // Not while content is floating. It is selected, so it would be cut --
  // and the Remove command would then OWN items the placement still
  // holds: canceling deleted them from under the command, dropping put
  // them back in the scene while the command still owned them, and
  // either way the command deleted them again when the undo stack was
  // destroyed. Confirmed as an access violation in ~AddRemElemsCmd at
  // exit.
  if (currView->isPlacing()) return;

  QGraphicsScene              *scene    = currView->scene();
  const QList<QGraphicsItem *> selItems = scene->selectedItems();
  if (selItems.isEmpty()) return;

  SchClpbrd::copyToClpbrd(selItems);

  // AddRemElemsCmd, not AddRemItemsCmd: cut has to remove the document
  // tree nodes as well as the scene items, or the elements come back on
  // reload.
  currView->undoStack()->push(new AddRemElemsCmd(
      scene, selItems, AddRemElemsCmd::Mode::Remove, nullptr));
}

void MainWin::onCopy() {
  SchView *currView = activeView();
  if (currView == nullptr) return;

  if (currView->textEditCopy()) return;

  const QList<QGraphicsItem *> selItems = currView->scene()->selectedItems();
  if (selItems.isEmpty()) return;

  SchClpbrd::copyToClpbrd(selItems);
}

void MainWin::onRotateCcw() {
  if (SchView *v = activeView()) v->rotateSel(true);
}

void MainWin::onRotateCw() {
  if (SchView *v = activeView()) v->rotateSel(false);
}

void MainWin::onMirrorX() {
  if (SchView *v = activeView()) v->mirrorSel(false);
}

SchItemComp *MainWin::singleSelectedComponent() const {
  SchView *view = activeView();
  if (view == nullptr || view->scene() == nullptr ||
      view->docType() != SchView::DocType::Sch)
    return nullptr;

  // As onElementContextMenu() decides to show the component's menu.
  const QList<QGraphicsItem *> sel = view->scene()->selectedItems();
  if (sel.size() != 1) return nullptr;
  return dynamic_cast<SchItemComp *>(sel.first());
}

bool MainWin::isPortBlock(const SchItemBase *comp) {
  return sch::core::hier::isBlock(comp->node()) ||
         DllBlock::isDllBlock(comp->node());
}

bool MainWin::canStuffWithJumper(const SchItemComp *comp) {
  return !isPortBlock(comp) && comp->pinCount() == 2;
}

void MainWin::onDoNotStuff() {
  SchItemComp *comp = singleSelectedComponent();
  if (comp == nullptr) {
    ui->statBar->showMessage(tr("Do Not Stuff: Select one component."), 5000);
    return;
  }

  // A toggle: Choosing the mode already set returns to normal.
  const int stuff = comp->stuffCode();
  activeView()->undoStack()->push(
      new SetStuffCmd(comp, stuff, (stuff == 1) ? 0 : 1));
}

void MainWin::onStuffWithJumper() {
  SchItemComp *comp = singleSelectedComponent();
  if (comp == nullptr || !canStuffWithJumper(comp)) {
    ui->statBar->showMessage(
        tr("Stuff with Jumper: Select one two-pin component."), 5000);
    return;
  }

  const int stuff = comp->stuffCode();
  activeView()->undoStack()->push(
      new SetStuffCmd(comp, stuff, (stuff == 2) ? 0 : 2));
}

// View > Netlist: QUX's own netlist of the current schematic, made in
// the background -- see NetlistRun for how unsaved changes reach it.
void MainWin::onViewNetlist() {
  SchView *view = activeView();
  if (view == nullptr) return;
  if (view->docType() != SchView::DocType::Sch) return;

  const QString quxExe = sch::link::install::quxExePath();
  if (quxExe.isEmpty()) {
    qWarning().noquote() << "Netlist: QUX.exe not found | QSpice folder"
                         << logdetail::quoted(
                                sch::link::install::installPath());
    QMessageBox::critical(
        this, tr("Netlist"),
        tr("QUX.exe was not found, so no netlist can be made."));
    return;
  }

  // The user's symbol folders, added to the returned netlist as
  // ".libpath" lines -- see NetlistRun::withLibPaths().
  const QStringList libPaths = sch::link::prefs::userSymbolDirectories();

  QByteArray content;
  if (!contentForQux(view, tr("Netlist"), content)) return;

  // Unsaved changes in child sheets open elsewhere: saved first, or
  // netlisted from temporary copies -- the user's choice.
  sch::link::NetlistDependents deps;
  if (!prepareDependents(view, tr("Netlist"), content, deps)) return;

  const QString title = view->property(kBaseTabLblProp).toString();

  // Save As starts beside the schematic, under QSpice's own netlist
  // name for it.
  const QString schPath = view->filePath();
  const QString suggested =
      schPath.isEmpty() ? QDir(QDir::homePath())
                              .filePath(QFileInfo(title).completeBaseName() +
                                        QStringLiteral(".cir"))
                        : QDir(QFileInfo(schPath).absolutePath())
                              .filePath(QFileInfo(schPath).completeBaseName() +
                                        QStringLiteral(".cir"));

  // One netlist window: an open one is made again, in place -- View >
  // Netlist and its Refresh button alike.  Shown, as a new one is, once
  // there is a result.
  const bool   reused = (netlistWin != nullptr);
  TextViewWin *win    = reused ? netlistWin.data() : newTextWin();
  win->setDocTitle(tr("Netlist - %1").arg(title));
  if (!reused) {
    dlghelp::setHelpId(win, QStringLiteral("netlist.view"));
    win->setFileFilters({tr("Netlist Files (*.cir *.net *.sp)"),
                         tr("Text Files (*.txt *.log)"),
                         tr("All Files (*.*)")});
    win->setSuggestedPath(suggested);
    win->setRefreshHandler([this]() { onViewNetlist(); });
    // QSpice's netlist colors -- see NetlistHighlighter -- and its font:
    // Courier New Bold, at the size the text windows use.
    new sch::app::NetlistHighlighter(win->document());
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setFamilies({QStringLiteral("Courier New")});
    font.setStyleHint(QFont::Monospace);
    font.setBold(true);
    win->setTextFont(font);
    win->setPaperColors(Qt::white, Qt::black);
    // As the BOM's: this window to the front, restored if minimized.
    win->setShowSourceHandler(tr("Show Sc&hematic"), [this]() {
      if (isMinimized()) showNormal();
      raise();
      activateWindow();
    });
    netlistWin = win;
  }
  win->setRefreshing(true);

  // Owned by the window: closing it stops QUX and removes any copy.
  NetlistRun *run = new NetlistRun(netlistTempPrefix(), win);

  // QUX's exit code: 0 is success, and says nothing. Any other is
  // reported in a popup -- before the window, which is shown only once
  // there is a result -- and noted under the text as well.
  connect(run, &NetlistRun::exited, this, [this](int exitCode) {
    if (exitCode == 0) return;
    QMessageBox::critical(
        this, tr("Netlist"),
        tr("QUX.exe returned exit code %1 (0x%2).")
            .arg(exitCode)
            .arg(static_cast<quint32>(exitCode), 8, 16, QLatin1Char('0')));
  });

  connect(run, &NetlistRun::succeeded, win,
          [this, win](const QByteArray &bytes, const QString &text,
                      const QString &notes) {
            // Saved as QUX's own bytes -- see NetlistRun::succeeded().
            win->setRawText(bytes, text);

            // QUX's own notes, then any .options set inconsistently.
            namespace directives    = sch::link::directives;
            const QString conflicts = reportOptionConflicts(
                directives::options(directives::topLevelStatements(text)));
            QStringList message;
            if (!notes.isEmpty()) message.append(notes);
            if (!conflicts.isEmpty()) message.append(conflicts);
            win->setMessage(message.join(QLatin1Char('\n')));
            win->setRefreshing(false);
            win->show();
            win->raise();
            win->activateWindow();
          });
  // A failed refresh keeps the text it had, the reason under it.
  connect(run, &NetlistRun::failed, win, [win](const QString &message) {
    win->setMessage(message);
    win->setRefreshing(false);
    win->show();
    win->raise();
  });

  run->setDependents(deps);
  run->start(quxExe, schPath, title, content, libPaths);
}

bool MainWin::contentForQux(SchView *view, const QString &caption,
                            QByteArray &content) {
  content.clear();

  // Saved and unchanged: QUX reads the file itself. Otherwise it gets
  // exactly what Save would write.
  const bool onDisk =
      !view->filePath().isEmpty() && view->undoStack()->isClean();
  if (onDisk) return true;

  if (view->tree().empty()) {
    QMessageBox::information(this, caption,
                             tr("This schematic has nothing to netlist."));
    return false;
  }

  const std::string data = ItemTreeIO::writeString(view->tree());
  if (data.empty()) {
    qWarning().noquote() << caption << "| the schematic wrote no output | file"
                         << logdetail::quoted(view->filePath());
    QMessageBox::critical(this, caption,
                          tr("The schematic produced no output to netlist."));
    return false;
  }

  content = QByteArray(data.data(), static_cast<qsizetype>(data.size()));
  return true;
}

bool MainWin::prepareDependents(SchView *view, const QString &caption,
                                QByteArray                   &content,
                                sch::link::NetlistDependents &deps) {
  deps = sch::link::NetlistDependents();
  if (view == nullptr || view->docType() != SchView::DocType::Sch) return true;

  NetlistDeps::Graph graph = NetlistDeps::scan(
      this, view->tree(), view->filePath(), netlistTempPrefix());
  if (!graph.anyModified()) return true;

  QMessageBox box(QMessageBox::Warning, caption,
                  tr("Schematics used by this one have unsaved changes:"),
                  QMessageBox::NoButton, this);
  box.setInformativeText(
      graph.modifiedPaths().join(QLatin1Char('\n')) +
      tr("\n\nQUX reads these from their files, so without them the "
         "netlist would leave the changes out."));

  QPushButton *saveBtn = box.addButton(tr("Save Dependent Schematics First"),
                                       QMessageBox::AcceptRole);
  QPushButton *tempBtn = box.addButton(tr("Proceed with Temporary Copies"),
                                       QMessageBox::ActionRole);
  box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(saveBtn);

  box.exec();

  if (box.clickedButton() == saveBtn) {
    QStringList failed;
    if (NetlistDeps::saveModified(this, graph, failed)) return true;

    QMessageBox::critical(this, caption,
                          tr("These schematics could not be saved:\n\n%1\n\n"
                             "Nothing was netlisted.")
                              .arg(failed.join(QLatin1Char('\n'))));
    return false;
  }

  if (box.clickedButton() == tempBtn) {
    QByteArray topContent;
    QString    error;
    if (!NetlistDeps::prepareTemps(graph, netlistTempPrefix(), topContent, deps,
                                   error)) {
      QMessageBox::critical(this, caption,
                            error + tr("\n\nNothing was netlisted."));
      return false;
    }

    content = topContent;
    return true;
  }

  return false; // Cancel, or the box closed
}

// ---------------------------------------------------------------------------
// Run Simulation
// ---------------------------------------------------------------------------

namespace {

// QSpice's Run button, painted: a filled circle with a lighter halo
// around a white power symbol (an arc open at the top, a bar through
// the gap). Square, at `size` pixels.
QPixmap powerButton(int size, const QColor &fill, const QColor &halo) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  const QPointF center(size / 2.0, size / 2.0);
  const double  outer = size * 0.48;
  const double  inner = size * 0.40;

  painter.setPen(Qt::NoPen);
  painter.setBrush(halo);
  painter.drawEllipse(center, outer, outer);
  painter.setBrush(fill);
  painter.drawEllipse(center, inner, inner);

  QPen pen(Qt::white);
  pen.setWidthF(qMax(1.5, size * 0.085));
  pen.setCapStyle(Qt::RoundCap);
  painter.setPen(pen);
  painter.setBrush(Qt::NoBrush);

  // The arc: 290 degrees, the 70-degree gap centered on 12 o'clock. Qt
  // angles are sixteenths of a degree, counter-clockwise from 3 o'clock.
  const double arcRadius = size * 0.20;
  const QRectF arcRect(center.x() - arcRadius,
                       center.y() - arcRadius + size * 0.02, arcRadius * 2.0,
                       arcRadius * 2.0);
  painter.drawArc(arcRect, 125 * 16, 290 * 16);

  // The bar, from inside the gap down towards the center.
  painter.drawLine(QPointF(center.x(), center.y() - size * 0.25),
                   QPointF(center.x(), center.y() - size * 0.02));

  return pixmap;
}

QIcon powerIcon(const QColor &fill, const QColor &halo) {
  QIcon icon;
  for (const int size : {16, 20, 24, 32, 48, 64})
    icon.addPixmap(powerButton(size, fill, halo));
  return icon;
}

// The drawn tool icons (Add Wire, Ground, Net Name, Text, Bus Tap) --
// see MainWin::createToolIcons(). Each is square, at `size` pixels, in
// the colors for a light or `dark` toolbar. QSpice's own colors on a
// light one; lighter ones on a dark one, brighter still at the two
// smallest sizes, where thin lines lose the most.

// The sizes each icon is drawn at; Qt picks the one that fits.
constexpr int kToolIconSizes[] = {16, 20, 24, 32, 48, 64};

// "Small": 1-pixel lines, drawn without smoothing so their diagonals
// keep full color instead of fading into the background.
bool isSmallIcon(int size) { return size <= 20; }

QColor toolBlue(bool dark, int size) {
  if (!dark) return QColor(0, 0, 255);
  return isSmallIcon(size) ? QColor(150, 180, 255) : QColor(100, 145, 255);
}

QColor toolRed(bool dark, int size) {
  return (dark && isSmallIcon(size)) ? QColor(255, 90, 90)
                                     : QColor(232, 32, 40);
}

QColor groundBlue(bool dark, int size) {
  if (!dark) return QColor(64, 64, 208);
  return isSmallIcon(size) ? QColor(150, 180, 255) : QColor(110, 150, 255);
}

// Add Wire: the wire cursor's picture without its arrow -- a blue
// diagonal wire with an endpoint handle at each end, as
// SchViewInteract::wireCursor() draws them. On a light toolbar, white
// under the blue and black-edged handles, as on the cursor; on a dark
// one, a lighter blue that edges the handles too, so wire and handles
// read as one.
QPixmap wireButton(int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  // The handles about a quarter of the icon: still squares at 16.
  const double  handle = qMax(4.0, size * 0.26);
  const double  margin = handle / 2.0 + 0.5;
  const QPointF a(margin, size - margin);
  const QPointF b(size - margin, margin);
  const QColor  blue = dark ? QColor(110, 150, 255) : QColor(0, 0, 255);

  if (!dark) {
    painter.setPen(QPen(Qt::white, qMax(2.0, size * 0.16)));
    painter.drawLine(a, b);
  }
  painter.setPen(QPen(blue, qMax(1.25, size * 0.085)));
  painter.drawLine(a, b);

  painter.setPen(QPen(dark ? blue : QColor(Qt::black), qMax(1.0, size / 24.0)));
  painter.setBrush(Qt::white);
  painter.drawRect(
      QRectF(a.x() - handle / 2.0, a.y() - handle / 2.0, handle, handle));
  painter.drawRect(
      QRectF(b.x() - handle / 2.0, b.y() - handle / 2.0, handle, handle));

  return pixmap;
}

// Ground, as QSpice draws it: a stem, then a triangle pointing down.
// Snapped to whole pixels.
QPixmap groundButton(int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);

  const int width = qMax(1, static_cast<int>(std::lround(size / 16.0)));
  QPen      pen(groundBlue(dark, size), width);
  pen.setCapStyle(Qt::FlatCap);
  pen.setJoinStyle(Qt::MiterJoin);
  painter.setPen(pen);

  // An odd width is centered on a pixel, an even one between two.
  const double offset  = (width % 2 != 0) ? 0.5 : 0.0;
  const double centerX = std::floor(size / 2.0) + offset;
  const double half    = std::round(size * 0.42);
  const double top     = qMax(1.0, std::round(size * 0.04));
  const double base    = std::round(size * 0.50) + offset;
  const double tip     = std::round(size * 0.90) - offset;

  painter.drawLine(QPointF(centerX, top), QPointF(centerX, base));

  painter.setRenderHint(QPainter::Antialiasing, !isSmallIcon(size));
  painter.drawPolygon(QPolygonF() << QPointF(centerX - half, base)
                                  << QPointF(centerX + half, base)
                                  << QPointF(centerX, tip));

  return pixmap;
}

// Net Name, as QSpice's: the letters "NT", in red, in `font`'s family.
QPixmap netNameButton(int size, bool dark, const QFont &font) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::TextAntialiasing);

  QFont letters(font);
  letters.setPixelSize(qMax(1, static_cast<int>(std::lround(size * 0.82))));
  letters.setStretch(85);
  letters.setLetterSpacing(QFont::AbsoluteSpacing, -size / 16.0);

  painter.setFont(letters);
  painter.setPen(toolRed(dark, size));
  painter.drawText(QRectF(0, 0, size, size), Qt::AlignCenter,
                   QStringLiteral("NT"));

  return pixmap;
}

// Text (SPICE directive), as QSpice's: a lower-case "a", centered on its
// own ink rather than the font's box, in `color` -- the toolbar's text
// color, so it reads on either kind of toolbar.
QPixmap textButton(int size, const QColor &color, const QFont &font) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::TextAntialiasing);

  QFont letter(font);
  letter.setPixelSize(qMax(1, static_cast<int>(std::lround(size * 1.35))));

  const QString a   = QStringLiteral("a");
  const QRectF  ink = QFontMetricsF(letter).tightBoundingRect(a);

  painter.setFont(letter);
  painter.setPen(color);
  painter.drawText(QPointF((size - ink.width()) / 2.0 - ink.left(),
                           (size - ink.height()) / 2.0 - ink.top()),
                   a);

  return pixmap;
}

// Bus Tap, as QSpice's: a thick blue bus along the bottom, a red tap
// rising from it and narrowing, then a thin blue wire on to the top
// right.
QPixmap busTapButton(int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);

  const QColor  blue   = toolBlue(dark, size);
  const double  margin = std::round(size * 0.08);
  const double  busH   = qMax(2.0, std::round(size * 0.16));
  const double  busTop = size - margin - busH;
  const double  footW  = qMax(3.0, size * 0.22);
  const double  thinW  = qMax(1.0, size / 16.0);
  const QPointF foot(size * 0.24, busTop + 0.5);
  const QPointF knee(size * 0.62, size * 0.38);
  const QPointF end(size - margin, margin);

  painter.fillRect(QRectF(margin, busTop, size - 2.0 * margin, busH), blue);

  painter.setRenderHint(QPainter::Antialiasing, !isSmallIcon(size));
  painter.setPen(Qt::NoPen);
  painter.setBrush(toolRed(dark, size));
  painter.drawPolygon(QPolygonF()
                      << QPointF(foot.x() - footW / 2.0, foot.y())
                      << QPointF(foot.x() + footW / 2.0, foot.y()) << knee);

  QPen wire(blue, thinW);
  wire.setCapStyle(Qt::FlatCap);
  painter.setPen(wire);
  painter.drawLine(knee, end);

  return pixmap;
}

// Show Grid: a 3x3 grid of crisp lines in `color` -- the toolbar's text
// color, as the Windows font icons beside it are drawn. One-pixel lines,
// two at the largest sizes.
QPixmap gridButton(int size, const QColor &color) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);

  const int    width  = (size >= 32) ? 2 : 1;
  const int    margin = static_cast<int>(std::lround(size * 0.12));
  const int    length = size - 2 * margin;
  const double span   = length - width;

  for (int i = 0; i < 4; ++i) {
    const int at = margin + static_cast<int>(std::lround(span * i / 3.0));
    painter.fillRect(QRect(at, margin, width, length), color);
    painter.fillRect(QRect(margin, at, length, width), color);
  }

  return pixmap;
}

// Reopen Waveform Viewer: a small window -- frame and title band -- with
// one red trace on its plot area. Dark frame and white plot on a light
// toolbar; on a dark one a white frame and a gray plot, lighter than the
// toolbar.
QPixmap waveViewerButton(int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);

  const QColor frame = dark ? QColor(235, 235, 235) : QColor(60, 60, 70);
  const QColor plot  = dark ? QColor(70, 70, 76) : QColor(Qt::white);
  const QColor trace = dark ? QColor(255, 110, 110) : QColor(220, 30, 40);

  // Whole pixels, so the frame stays crisp at the small sizes.
  const int    border = qMax(1, static_cast<int>(std::lround(size * 0.06)));
  const int    side   = qMax(0, static_cast<int>(std::lround(size * 0.06)));
  const int    top    = static_cast<int>(std::lround(size * 0.10));
  const int    band   = qMax(2, static_cast<int>(std::lround(size * 0.16)));
  const QRectF window(side, top, size - 2 * side, size - 2 * top);
  const QRectF plotArea(window.left() + border, window.top() + band,
                        window.width() - 2 * border,
                        window.height() - band - border);

  // The window in the frame color, then the plot area inside it.
  const double radius = isSmallIcon(size) ? 0.0 : size * 0.08;
  painter.setRenderHint(QPainter::Antialiasing, !isSmallIcon(size));
  painter.setPen(Qt::NoPen);
  painter.setBrush(frame);
  painter.drawRoundedRect(window, radius, radius);
  painter.fillRect(plotArea, plot);

  // One and a quarter cycles of a sine, kept inside the plot area.
  const double x0  = plotArea.left() + plotArea.width() * 0.08;
  const double x1  = plotArea.right() - plotArea.width() * 0.08;
  const double mid = plotArea.center().y();
  const double amp = plotArea.height() * 0.30;

  QPainterPath  wave;
  constexpr int kSteps = 48;
  for (int i = 0; i <= kSteps; ++i) {
    const double  t = static_cast<double>(i) / kSteps;
    const QPointF at(x0 + (x1 - x0) * t,
                     mid - amp * std::sin(2.0 * std::numbers::pi * 1.25 * t));
    if (i == 0) wave.moveTo(at);
    else wave.lineTo(at);
  }

  QPen pen(trace, qMax(1.25, size * 0.09));
  pen.setCapStyle(Qt::RoundCap);
  pen.setJoinStyle(Qt::RoundJoin);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setClipRect(plotArea);
  painter.strokePath(wave, pen);

  return pixmap;
}

// A sheet from (`left`, `top`) to (`right`, `bottom`) -- fractions of
// `size` -- on whole pixels, inset so a `border`-wide outline stays
// inside it.
QRectF snappedSheet(int size, int border, double left, double top, double right,
                    double bottom) {
  const double l    = std::round(size * left);
  const double t    = std::round(size * top);
  const double r    = std::round(size * right);
  const double b    = std::round(size * bottom);
  const double half = border / 2.0;
  return QRectF(l + half, t + half, r - l - border, b - t - border);
}

// Copy Bitmap to Clipboard: two overlapping sheets -- the usual "copy"
// -- the front one showing a red resistor zigzag: a picture of the
// schematic.
QPixmap copyBitmapButton(int size, bool dark) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing, !isSmallIcon(size));

  const QColor front = dark ? QColor(235, 235, 235) : QColor(60, 60, 70);
  const QColor back  = dark ? QColor(160, 160, 170) : QColor(120, 120, 130);
  const QColor paper = dark ? QColor(70, 70, 76) : QColor(Qt::white);
  const QColor trace = dark ? QColor(255, 110, 110) : QColor(220, 30, 40);

  // Whole pixels for the sheets' edges, so they stay crisp when small.
  const int border = qMax(1, static_cast<int>(std::lround(size * 0.06)));

  QPen edge(back, border);
  edge.setJoinStyle(Qt::MiterJoin);
  painter.setPen(edge);
  painter.setBrush(paper);
  painter.drawRect(snappedSheet(size, border, 0.30, 0.06, 0.94, 0.62));

  edge.setColor(front);
  painter.setPen(edge);
  const QRectF sheet = snappedSheet(size, border, 0.06, 0.34, 0.70, 0.94);
  painter.drawRect(sheet);

  // Three teeth across the front sheet.
  const double x0  = sheet.left() + sheet.width() * 0.10;
  const double x1  = sheet.right() - sheet.width() * 0.10;
  const double y   = sheet.center().y();
  const double amp = sheet.height() * 0.18;

  QPainterPath  zig(QPointF(x0, y));
  constexpr int kHalfTeeth = 6;
  const double  step       = (x1 - x0) / kHalfTeeth;
  for (int i = 0; i < kHalfTeeth; ++i)
    zig.lineTo(x0 + step * (i + 0.5), y + ((i % 2 != 0) ? amp : -amp));
  zig.lineTo(x1, y);

  QPen pen(trace, qMax(1.0, size * 0.07));
  pen.setJoinStyle(Qt::RoundJoin);
  pen.setCapStyle(Qt::RoundCap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setBrush(Qt::NoBrush);
  painter.setPen(pen);
  painter.drawPath(zig);

  return pixmap;
}

// `text`, bold and centered, struck through by a red slash from the
// bottom left to the top right: something that is NOT shown -- Hide
// Reference Designators and Suspend Operating Point Display.
QPixmap struckTextButton(int size, const QString &text, double height,
                         const QColor &color, bool dark, const QFont &font) {
  QPixmap pixmap(size, size);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::TextAntialiasing);

  QFont letters(font);
  letters.setBold(true);
  letters.setPixelSize(qMax(1, static_cast<int>(std::lround(size * height))));
  painter.setFont(letters);
  painter.setPen(color);
  painter.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, text);

  QPen slash(dark ? QColor(255, 110, 110) : QColor(220, 30, 40),
             qMax(1.5, size * 0.10));
  slash.setCapStyle(Qt::RoundCap);
  painter.setPen(slash);
  painter.drawLine(QPointF(size * 0.12, size * 0.88),
                   QPointF(size * 0.88, size * 0.12));

  return pixmap;
}

// Windows' own "dock" icon for a panel on `area`'s side -- a window
// outline with that side's panel filled: DockLeft, DockRight and
// DockBottom in Segoe Fluent Icons / MDL2 Assets. No theme name maps to
// them; Qt's Windows icon engine takes a one-character name as the glyph
// itself (as for Help's icon). Null where there is no such glyph.
QIcon dockIcon(Qt::DockWidgetArea area) {
  char16_t glyph = 0xE90E;                             // DockBottom
  if (area == Qt::LeftDockWidgetArea) glyph = 0xE90C;  // DockLeft
  if (area == Qt::RightDockWidgetArea) glyph = 0xE90D; // DockRight
  return QIcon::fromTheme(QString(QChar(glyph)));
}

} // namespace

void MainWin::updtPanelIcons() {
  // Output is always along the bottom.
  const QIcon bottom = dockIcon(Qt::BottomDockWidgetArea);
  if (!bottom.isNull()) ui->actViewOutput->setIcon(bottom);

  // A side panel shows the side it is docked on. A FLOATING panel keeps
  // the icon of where it was last docked: it has no side, and its button
  // still toggles the same panel.
  const QList<QPair<QDockWidget *, QAction *>> panels = {
      {symIpDock, ui->actViewSymIpBrwsr},
      {symPropsDock, ui->actViewSymProps},
  };

  for (const QPair<QDockWidget *, QAction *> &panel : panels) {
    if (panel.first == nullptr || panel.first->isFloating()) continue;

    const Qt::DockWidgetArea area = dockWidgetArea(panel.first);
    if (area == Qt::NoDockWidgetArea) continue;

    const QIcon icon = dockIcon(area);
    if (!icon.isNull()) panel.second->setIcon(icon);
  }
}

void MainWin::createToolIcons() {
  // Light or dark, from the window's background, and the text color for
  // the "a".  Made again when the palette changes (changeEvent()).
  const bool   dark      = palette().color(QPalette::Window).lightness() < 128;
  const QColor textColor = palette().color(QPalette::WindowText);
  const QFont  iconFont  = font();

  QIcon wire;
  QIcon ground;
  QIcon netName;
  QIcon text;
  QIcon busTap;
  QIcon grid;
  QIcon waveViewer;
  QIcon copyBitmap;
  QIcon hideRefDes;
  QIcon suspendOp;

  addPortIcon = QIcon();
  addAttrIcon = QIcon();

  const QColor refDesColor = dark ? QColor(235, 235, 235) : QColor(60, 60, 70);
  const QColor opColor     = dark ? QColor(120, 170, 255) : QColor(0, 70, 220);

  for (const int size : kToolIconSizes) {
    wire.addPixmap(wireButton(size, dark));
    ground.addPixmap(groundButton(size, dark));
    netName.addPixmap(netNameButton(size, dark, iconFont));
    text.addPixmap(textButton(size, textColor, iconFont));
    busTap.addPixmap(busTapButton(size, dark));
    grid.addPixmap(gridButton(size, textColor));
    waveViewer.addPixmap(waveViewerButton(size, dark));
    copyBitmap.addPixmap(copyBitmapButton(size, dark));
    hideRefDes.addPixmap(struckTextButton(size, QStringLiteral("R1"), 0.62,
                                          refDesColor, dark, iconFont));
    suspendOp.addPixmap(struckTextButton(size, QStringLiteral(".op"), 0.50,
                                         opColor, dark, iconFont));
    addPortIcon.addPixmap(placeicons::portButton(size, dark));
    addAttrIcon.addPixmap(placeicons::attrButton(size, dark, iconFont));
  }

  ui->actAddWire->setIcon(wire);
  ui->actPlaceGnd->setIcon(ground);
  ui->actPlaceNetName->setIcon(netName);
  ui->actPlaceTxt->setIcon(text);
  ui->actPlaceBusTap->setIcon(busTap);
  ui->actShowGrid->setIcon(grid);
  ui->actReopenWaveformViewer->setIcon(waveViewer);
  ui->actCopyBitmap->setIcon(copyBitmap);
  ui->actHideRefDes->setIcon(hideRefDes);
  ui->actSuspendOp->setIcon(suspendOp);

  // The common editing entries, the same in every menu they are in.
  QIcon deleteIcon;
  QIcon rotateCcw;
  QIcon rotateCw;
  QIcon mirror;
  QIcon fontSize;
  QIcon textColorIcon;
  QIcon overbar;
  QIcon invertCase;
  for (const int size : kToolIconSizes) {
    deleteIcon.addPixmap(toolicons::deleteButton(size, dark));
    rotateCcw.addPixmap(toolicons::rotateButton(size, textColor, false));
    rotateCw.addPixmap(toolicons::rotateButton(size, textColor, true));
    mirror.addPixmap(toolicons::mirrorButton(size, textColor));
    fontSize.addPixmap(toolicons::fontSizeButton(size, textColor, iconFont));
    textColorIcon.addPixmap(
        toolicons::textColorButton(size, textColor, iconFont, dark));
    overbar.addPixmap(toolicons::overbarButton(size, textColor, iconFont));
    invertCase.addPixmap(
        toolicons::invertCaseButton(size, textColor, iconFont));
  }
  ui->actDelete->setIcon(deleteIcon);
  ui->actRotateCcw->setIcon(rotateCcw);
  ui->actRotateCw->setIcon(rotateCw);
  ui->actMirrorX->setIcon(mirror);
  toolicons::setMenuIcons(fontSize, textColorIcon, overbar, invertCase);

  // File > New's three, after QSpice's; the toolbar's New keeps its own.
  QIcon newSch;
  QIcon newSym;
  QIcon newAscii;
  for (const int size : kToolIconSizes) {
    newSch.addPixmap(toolicons::newSchematicButton(size, dark));
    newSym.addPixmap(toolicons::newSymbolButton(size, dark));
    newAscii.addPixmap(toolicons::newAsciiButton(size, dark));
  }
  ui->actNewSch->setIcon(newSch);
  ui->actNewSym->setIcon(newSym);
  ui->actNewAsciiFile->setIcon(newAscii);

  // A symbol's Pin is a block's port: the same picture as Add Port.
  ui->actSymPin->setIcon(addPortIcon);

  updtDrawIcons();
}

void MainWin::updtDrawIcons() {
  const bool   dark      = palette().color(QPalette::Window).lightness() < 128;
  const QColor textColor = palette().color(QPalette::WindowText);
  const QFont  iconFont  = font();

  const QColor shapeColor =
      toolicons::onMenu(RenderStyle::current().graphicAnnotation, dark);
  const QColor commentColor =
      toolicons::onMenu(RenderStyle::current().commentText, dark);

  const QList<QPair<QAction *, toolicons::Shape>> shapes = {
      {ui->actAnnotArc, toolicons::Shape::Arc3P},
      {ui->actAnnotArc4P, toolicons::Shape::Arc4P},
      {ui->actAnnotBox, toolicons::Shape::Box},
      {ui->actAnnotCoil, toolicons::Shape::Coil},
      {ui->actAnnotEllipse, toolicons::Shape::Ellipse},
      {ui->actAnnotLine, toolicons::Shape::Line},
      {ui->actAnnotTriangle, toolicons::Shape::Triangle},
      {ui->actAnnotZigZag, toolicons::Shape::Zigzag},
  };

  for (const QPair<QAction *, toolicons::Shape> &shape : shapes) {
    QIcon icon;
    for (const int size : kToolIconSizes)
      icon.addPixmap(toolicons::shapeButton(shape.second, size, shapeColor));
    shape.first->setIcon(icon);
  }

  for (const QPair<QAction *, arrange::Op> &act : arrangeActs()) {
    QIcon icon;
    for (const int size : kToolIconSizes)
      icon.addPixmap(
          toolicons::arrangeButton(act.second, size, textColor, dark));
    act.first->setIcon(icon);
  }

  QIcon comment;
  QIcon image;
  for (const int size : kToolIconSizes) {
    comment.addPixmap(textButton(size, commentColor, iconFont));
    image.addPixmap(toolicons::imageButton(size, textColor, dark));
  }
  ui->actAnnotCmnt->setIcon(comment);
  ui->actAnnotImage->setIcon(image);

  // The symbols in the schematic's colors (null during startup: the
  // toolbar is made once the built-ins are in).
  if (compTbar != nullptr) compTbar->refreshIcons();
}

void MainWin::createRunIcons() {
  // Green as QSpice's own button, measured from it; red the same shape.
  runIcon   = powerIcon(QColor(34, 177, 76), QColor(47, 245, 105));
  abortIcon = powerIcon(QColor(200, 30, 36), QColor(255, 105, 105));

  showRunState(false);
}

void MainWin::showRunState(bool running) {
  QAction *act = ui->actRunSim;

  const QString keys = act->shortcut().toString(QKeySequence::NativeText);
  const QString name = running ? tr("Abort Simulation") : tr("Run Simulation");

  act->setIcon(running ? abortIcon : runIcon);

  // A run started or ended: whether there is a viewer to reopen.
  updtReopenViewerAct();
  act->setText(running ? tr("&Abort Simulation") : tr("&Run Simulation"));
  act->setToolTip(keys.isEmpty() ? name
                                 : QStringLiteral("%1 (%2)").arg(name, keys));
}

void MainWin::onRunSim() {
  // The same button, F5 included, aborts a run in progress.
  if (simRun != nullptr) {
    simRun->abort();
    return;
  }

  SchView *view = activeView();
  if (view == nullptr) return;
  if (view->docType() != SchView::DocType::Sch) return;

  const QString caption = tr("Run Simulation");

  // The simulator Preferences chooses: QSPICE64 normally, QSPICE80
  // (80-bit arithmetic) when Fast Math is off.  QSchEdit's own setting
  // (Prefs::fastMath()), not QSpice's.  The schematic's .options may
  // choose the other once the netlist is made (chooseSimExe below).
  const sch::link::install::SimPrograms programs =
      sch::link::install::simPrograms(prefs.fastMath());

  if (!programs.missing.isEmpty()) {
    qWarning().noquote() << "Run Simulation: QSpice programs missing:"
                         << programs.missing.join(QStringLiteral(", "))
                         << "| QSpice folder"
                         << logdetail::quoted(
                                sch::link::install::installPath());
    QMessageBox::critical(
        this, caption,
        tr("QSpice's programs were not found, so nothing can be "
           "simulated:\n\n%1")
            .arg(programs.missing.join(QLatin1Char('\n'))));
    return;
  }

  // Every Output tab starts empty for the run (Robert, 2026-12-23):
  // Before the DLL check, so a compile made for this run is kept.
  for (const OutputPnl::Console console :
       {OutputPnl::Console::Simulation, OutputPnl::Console::PostProcess,
        OutputPnl::Console::Compile, OutputPnl::Console::Messages})
    outputPnl->clear(console);

  // DLL ports with no complete type on this sheet, then DLLs older than
  // their source: compiled first, if the user wants.  Before anything
  // else is prepared, so a Cancel leaves nothing behind.
  if (!confirmPorts(caption,
                    incompletePorts(view->scene()->items(), view->filePath()),
                    tr("Run Anyway")))
    return;
  if (!checkDllsBeforeRun(view)) return;

  IpcSimRun::Params params;
  if (!contentForQux(view, caption, params.content)) return;

  // Unsaved changes in child sheets open elsewhere -- see onViewNetlist().
  if (!prepareDependents(view, caption, params.content, params.dependents))
    return;

  params.quxExe     = programs.quxExe;
  params.simExe     = programs.simExe;
  params.qpostExe   = programs.qpostExe;
  params.tempPrefix = netlistTempPrefix();
  params.schPath    = view->filePath();
  params.title      = view->property(kBaseTabLblProp).toString();
  params.libPaths   = sch::link::prefs::userSymbolDirectories();

  // Where the simulator and QPOST send their messages: this window.
  params.hwnd = QString::number(static_cast<qulonglong>(winId()));

  // A fresh start for everything the last run left.
  simStatusBuf.clear();
  simConsoleBuf.clear();
  postConsoleBuf.clear();
  simHwnd           = 0;
  simLaunchesViewer = false;
  ui->statBar->clearMessage();

  // The consoles were cleared above, before the DLL check.
  outputPnl->showConsole(OutputPnl::Console::Simulation);
  ui->actViewOutput->setChecked(true);

  // An open viewer is told its data is about to be replaced; it is
  // reopened, not relaunched, once the new .qraw has data. QSpice's own
  // sequence, as captured -- see IpcMsg.
  viewerOwesSimDone = false;
  if (viewer.isOpen()) {
    tellViewerSimDone();
    viewer.post(ipcmsg::kToViewer8411);
    viewer.send(ipcmsg::kToViewerDataInvalid);
  }

  simRun = new IpcSimRun(this);

  simRun->onQrawReady = [this]() {
    // The simulator said it would start the viewer itself.
    if (simLaunchesViewer) return;

    lastSimPid = simRun->simPid();
    showViewer(simRun->qrawPath(), lastSimPid);
  };

  // No onSimExited: nothing goes to the viewer when the simulator exits,
  // nor when QPOST has. It follows the simulator by its process ID
  // (-simProcessID, or 0x8413 at a reopen), sees it exit, and makes its final
  // read itself. QSpice sends it nothing at the end of a run (Spy++,
  // 2026-11-07). A "stop marching" (0x8414) then cut that final read short -- a
  // partial plot, or none. 0x8414 belongs to the START of a rerun, before the
  // viewer's data is replaced -- see above.

  simRun->onNote = [this](const QString &line, bool toPost) {
    outputPnl->appendLine(toPost ? OutputPnl::Console::PostProcess
                                 : OutputPnl::Console::Simulation,
                          line);
  };

  // Called last thing by the run -- possibly from inside start() or
  // abort() -- so the object is let go of, not deleted, here.
  // An open netlist window shows what is simulated -- QSpice refreshes
  // its netlist view on a run too.  Not opened if it is not open.
  simRun->onNetlistReady = [this](const QByteArray &netlist) {
    if (netlistWin == nullptr) return;
    netlistWin->setRawText(netlist, NetlistRun::decodeOutput(netlist));
    netlistWin->setMessage(QString());
  };

  // The simulator, once the netlist is made: FASTMATH in the schematic's
  // top-level .options if it is there (the last one), else Preferences.
  // Said first on the Simulation console, so a run's arithmetic is never
  // a guess.
  simRun->chooseSimExe = [this](const QByteArray &netlist) -> QString {
    namespace directives = sch::link::directives;

    const QList<directives::Option> options = directives::options(
        directives::topLevelStatements(NetlistRun::decodeOutput(netlist)));

    bool                         fastMath = prefs.fastMath();
    QString                      from     = tr("from Preferences");
    const QString                name  = QLatin1String(directives::kFastMath);
    const std::optional<QString> value = directives::lastValue(options, name);
    if (value.has_value()) {
      const std::optional<bool> on = directives::boolValue(*value);
      if (on.has_value()) {
        fastMath = *on;
        from     = tr("from the schematic's .options");
      } else {
        outputPnl->appendLine(
            OutputPnl::Console::Messages,
            tr("FASTMATH=%1 in the schematic's .options is not true or "
               "false. Preferences decides.")
                .arg(*value));
      }
    }

    const QString line =
        fastMath ? tr("Fast Math: On (QSPICE64.exe, 64-bit math) %1")
                 : tr("Fast Math: Off (QSPICE80.exe, 80-bit math) %1");
    outputPnl->appendLine(OutputPnl::Console::Simulation, line.arg(from));

    // Options set twice with different values: The simulator may obey a
    // different one than the GUI did (FASTMATH: It checks the first).
    const QString conflicts = reportOptionConflicts(options);
    if (!conflicts.isEmpty()) {
      outputPnl->appendLine(OutputPnl::Console::Simulation, conflicts);
      if (netlistWin != nullptr) netlistWin->setMessage(conflicts);
    }

    // Preferences' simulator was checked before the run; the other one
    // may be missing.
    const QString exe = sch::link::install::simPrograms(fastMath).simExe;
    if (exe.isEmpty() || !QFileInfo::exists(exe)) {
      outputPnl->appendLine(OutputPnl::Console::Simulation,
                            tr("%1 was not found, so nothing was simulated.")
                                .arg(QDir::toNativeSeparators(exe)));
      return QString();
    }

    // Then the simulator's own output, set apart from ours.
    outputPnl->appendLine(OutputPnl::Console::Simulation,
                          QString(40, QLatin1Char('-')));
    return exe;
  };

  simRun->onDone = [this](IpcSimRun::Outcome outcome) {
    qInfo().noquote() << "Simulation"
                      << (outcome == IpcSimRun::Outcome::Completed ? "completed"
                          : outcome == IpcSimRun::Outcome::Aborted ? "aborted"
                                                                   : "failed");
    // Its .qraw and .qopraw, to be deleted with the window -- see
    // recordRunFiles().
    recordRunFiles(simRun->qrawPath());

    // A completed run leaves the viewer to finish by itself -- see the
    // note on onSimExited above. One that was aborted or failed is told
    // to stop marching. (What QSpice does then has not been captured.)
    if (outcome == IpcSimRun::Outcome::Completed) viewerOwesSimDone = false;
    else tellViewerSimDone();

    // simHwnd is KEPT until the next run: a viewer launched as the
    // simulator finished may still ask for it (0x80F0).
    simRun->deleteLater();
    simRun = nullptr;
    showRunState(false);

    // A new .qopraw: a tooltip showing now is asked for again.
    if (docView != nullptr) docView->resetProbeTip();

    // The simulator's status was the run's; the cursor position is
    // shown again.
    ui->statBar->clearMessage();
  };

  // Red BEFORE starting: a run that fails at once comes straight back
  // through onDone, which must find it red to turn it green.
  showRunState(true);

  // The .qraw is decided by start(); the run may also be over by the
  // time it returns.
  IpcSimRun *run = simRun;
  runStartedAt   = QDateTime::currentDateTime().addSecs(-1);
  qInfo().noquote() << "Simulation started:"
                    << (params.schPath.isEmpty()
                            ? QStringLiteral("(untitled)")
                            : QDir::toNativeSeparators(params.schPath));
  run->start(params);
  if (simRun == run) lastQraw = run->qrawPath();
}

void MainWin::showViewer(const QString &qraw, qint64 simPid) {
  if (viewer.isOpen()) {
    // wParam -1 as QSpice sends it; lParam the simulator to follow.
    viewer.post(ipcmsg::kToViewerReopen, ~quint64(0), simPid);

    // And the simulator's window, as the simulator checked in with us.
    if (simHwnd != 0)
      viewer.post(ipcmsg::kSimStatus, 0, static_cast<qint64>(simHwnd));
    return;
  }

  QString    error;
  const bool ok = viewer.launch(sch::link::install::quxExePath(),
                                static_cast<quintptr>(winId()),
                                viewerLaunchRect(), qraw, simPid, error);

  viewerNeedsSimHwnd = ok;
  if (!ok) outputPnl->appendLine(OutputPnl::Console::Simulation, error);
  updtReopenViewerAct();
}

void MainWin::tellViewerSimDone() {
  if (viewer.post(ipcmsg::kToViewerSimDone)) return;

  // Launched but not yet checked in: no window to post to. A quick
  // simulation ends in the very moment its viewer is launched, so this is
  // the usual case for one -- told at the check-in instead.
  if (viewer.isOpen()) viewerOwesSimDone = true;
}

ipcmsg::Rect MainWin::viewerLaunchRect() const {
  if (IpcViewer::onScreen(viewerRect)) return viewerRect;

  // None saved, or on a monitor since removed: this window's own
  // rectangle, offset so both stay visible.
  ipcmsg::Rect rect = IpcViewer::windowRect(static_cast<quintptr>(winId()));
  rect.left += kViewerOffset;
  rect.top += kViewerOffset;
  rect.right += kViewerOffset;
  rect.bottom += kViewerOffset;
  if (IpcViewer::onScreen(rect)) return rect;

  return IpcViewer::windowRect(static_cast<quintptr>(winId()));
}

void MainWin::onReopenViewer() {
  if (viewer.isOpen()) {
    viewer.post(ipcmsg::kToViewerToTop);
    return;
  }

  // Checked again: the .qraw may have gone since the command was
  // enabled.
  const QString qraw = viewerQrawPath();
  if (!qrawHasData(qraw)) {
    updtReopenViewerAct();
    QMessageBox::information(this, tr("Reopen Waveform Viewer"),
                             tr("There is no waveform data to show. Run a "
                                "simulation first."));
    return;
  }

  // VERIFY: the simulator is long gone; its last id -- or 0 -- is
  // passed, the viewer then finding no process to follow.
  showViewer(qraw, lastSimPid);
}

void MainWin::recordRunFiles(const QString &qraw) {
  if (qraw.isEmpty()) return;

  const QFileInfo info(qraw);
  const QString   opraw =
      info.dir().filePath(info.completeBaseName() + QStringLiteral(".qopraw"));

  // Only what THIS run wrote: a file older than the run is someone
  // else's -- a .qraw from an earlier session, say -- and stays.
  for (const QString &path : {qraw, opraw}) {
    const QFileInfo file(path);
    if (!file.exists() || file.lastModified() < runStartedAt) continue;
    if (!runFiles.contains(path, Qt::CaseInsensitive)) runFiles.append(path);
  }
}

void MainWin::deleteRunFiles() {
  for (const QString &path : runFiles) {
    if (!QFile::exists(path)) continue;
    if (QFile::remove(path))
      qInfo().noquote() << "Deleted" << QDir::toNativeSeparators(path);
    else
      qWarning().noquote() << "Could not delete"
                           << QDir::toNativeSeparators(path);
  }
  runFiles.clear();
}

QString MainWin::viewerQrawPath() const {
  if (!lastQraw.isEmpty()) return lastQraw;
  if (docView == nullptr || docView->filePath().isEmpty()) return QString();

  const QFileInfo info(docView->filePath());
  return info.dir().filePath(info.completeBaseName() + QStringLiteral(".qraw"));
}

bool MainWin::qrawHasData(const QString &qraw) {
  if (qraw.isEmpty()) return false;

  const QFileInfo info(qraw);
  if (!info.exists()) return false;

  const qint64 dataAt = IpcSimRun::qrawDataOffset(qraw);
  return dataAt >= 0 && info.size() > dataAt;
}

void MainWin::updtReopenViewerAct() {
  // An open viewer is brought to the front. Otherwise a run in progress
  // opens its own at its first data point; with none, there must be data
  // to show.
  bool enable = viewer.isOpen();
  if (!enable && simRun == nullptr) enable = qrawHasData(viewerQrawPath());
  ui->actReopenWaveformViewer->setEnabled(enable);
}

void MainWin::onViewerFileCmd(unsigned msg, quint64 wParam) {
  // To the front first: what follows may be a dialog of this window's.
  raise();
  activateWindow();

  switch (msg) {
  case ipcmsg::kViewerOpen:
    onOpen();
    return;
  case ipcmsg::kViewerOpenDemo:
    onOpenDemo();
    return;
  case ipcmsg::kViewerNewSym:
    onNewSym();
    return;
  case ipcmsg::kViewerNewSch:
    onNewSch();
    return;
  case ipcmsg::kViewerNewAscii:
    onNewAsciiFile();
    return;
  default:
    break;
  }

  if (msg != ipcmsg::kViewerOpenMru) return;

  // VERIFY: taken as a 0-based index into the recent-files list.
  prefs.refreshRecentFiles();
  const QStringList recent = prefs.recentFiles();
  const qsizetype   index  = static_cast<qsizetype>(wParam);
  if (index < 0 || index >= recent.size()) return;

  openRecentFile(recent.at(index));
}

void MainWin::onOpenDemo() {
  // QSpice's example schematics, in the installation's Examples folder.
  // Opened as DEMOS: the first Save is a Save As, starting in the
  // working folder, so the installation's copy is never written to --
  // and the file is not a recent one until it has been saved.
  const QDir    install(sch::link::install::installPath());
  const QString examples = install.filePath(QStringLiteral("Examples"));
  const QString startIn =
      QFileInfo(examples).isDir() ? examples : install.path();

  const QString path = QFileDialog::getOpenFileName(
      this, tr("Open a Demo Schematic"), startIn,
      tr("Schematic Files (*.qsch);;All Files (*.*)"));
  if (path.isEmpty()) return;
  openFile(path, /*demo=*/true);
}

void MainWin::addOffMenuActs() {
  // Commands on no menu of the menu bar -- the orientation commands are
  // on the schematic's right-click menu, Copy Symbol to Clipboard on the
  // symbol's -- added to the WINDOW, or their
  // shortcuts (Ctrl+R, ...) would never work: a QAction's shortcut only
  // fires while the action is on some visible widget.
  for (QAction *act : orientActs()) addAction(act);
  addAction(ui->actSymCopyToClipboard);
  addAction(ui->actDoNotStuff);
  addAction(ui->actStuffJumper);
}

QList<QAction *> MainWin::orientActs() const {
  return {ui->actRotateCcw, ui->actRotateCw, ui->actMirrorX};
}

QString MainWin::dialogFolder() const {
  if (QFileInfo(workingFolder).isDir()) return workingFolder;
  return startupFolder();
}

void MainWin::setWorkingFolderFrom(const QString &path) {
  workingFolder =
      QDir::toNativeSeparators(QFileInfo(path).absoluteDir().absolutePath());
}

QString MainWin::startupFolder() const {
  const QString chosen = prefs.startupFolder();
  if (QDir().mkpath(chosen)) return chosen;

  const QString stock = Prefs::stockStartupFolder();
  if (QDir::cleanPath(stock).compare(QDir::cleanPath(chosen),
                                     Qt::CaseInsensitive) != 0 &&
      QDir().mkpath(stock)) {
    qWarning().noquote() << "Could not create the Startup folder" << chosen
                         << "- using" << stock;
    return stock;
  }

  qWarning().noquote() << "Could not create the Startup folder" << chosen
                       << "- starting in Documents";
  return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

bool MainWin::simMessage(unsigned msg, quint64 wParam, qint64 lParam,
                         qintptr *result) {
  QString text;

  switch (msg) {
  case ipcmsg::kSimStatus:
    // The simulator checking in: its own window, in lParam.
    if (wParam == 0 && lParam != 0) {
      simHwnd = static_cast<quintptr>(lParam);
      *result = 0;
      return true;
    }

    if (simStatusBuf.add(wParam, lParam, text))
      ui->statBar->showMessage(text.trimmed());
    *result = 0;
    return true;

  case ipcmsg::kSimConsole:
    if (simConsoleBuf.add(wParam, lParam, text))
      outputPnl->append(OutputPnl::Console::Simulation, text);
    *result = 0;
    return true;

  case ipcmsg::kPostConsole:
    if (postConsoleBuf.add(wParam, lParam, text))
      outputPnl->append(OutputPnl::Console::PostProcess, text);
    *result = 0;
    return true;

  case ipcmsg::kNoViewer:
    // The viewer is then the simulator's to launch, not ours.
    simLaunchesViewer = true;
    *result           = 0;
    return true;

  case ipcmsg::kSimControl:
    // From the viewer, 1 or 2: pause or resume -- for the simulator,
    // which only the schematic knows. Either way the answer is the
    // simulator's window (Appendix I, footnote 5).
    if ((wParam == 1 || wParam == 2) && simHwnd != 0)
      postToSim(ipcmsg::kSimControl, wParam);
    *result = static_cast<qintptr>(simHwnd);
    return true;

  case ipcmsg::kViewerClear:
    if (simHwnd != 0) postToSim(ipcmsg::kSimControl, 0);
    *result = 0;
    return true;

  default:
    break;
  }

  return viewerMessage(msg, wParam, lParam, result);
}

bool MainWin::viewerMessage(unsigned msg, quint64 wParam, qint64 lParam,
                            qintptr *result) {
  *result = 0;

  switch (msg) {
  case ipcmsg::kViewerOpenFailed:
    outputPnl->appendLine(OutputPnl::Console::Simulation,
                          tr("The waveform viewer could not open the "
                             "waveform file."));
    return true;

  case ipcmsg::kViewerCheckIn:
    viewer.checkedIn(static_cast<quintptr>(wParam));

    // A viewer launched for a run still going is given the simulator's
    // window, as an open viewer is at a reopen (showViewer()). Once: a
    // reused viewer checks in again after the reopen, and was given it
    // there already.
    if (viewerNeedsSimHwnd && !viewerOwesSimDone && simRun != nullptr &&
        simRun->simRunning() && simHwnd != 0)
      viewer.post(ipcmsg::kSimStatus, 0, static_cast<qint64>(simHwnd));
    viewerNeedsSimHwnd = false;

    // What it missed while it was starting, its run aborted or failed:
    // the simulator's window, as an open viewer is given it at a reopen,
    // then "stop marching".
    if (viewerOwesSimDone) {
      viewerOwesSimDone = false;
      if (simHwnd != 0)
        viewer.post(ipcmsg::kSimStatus, 0, static_cast<qint64>(simHwnd));
      viewer.post(ipcmsg::kToViewerSimDone);
    }
    updtReopenViewerAct();
    return true;

  case ipcmsg::kViewerClosed:
    viewer.closed();
    viewerOwesSimDone  = false;
    viewerNeedsSimHwnd = false;
    storeViewerRect(ipcmsg::Rect::fromParams(wParam, lParam));
    updtReopenViewerAct();
    return true;

  case ipcmsg::kViewerMoved:
    storeViewerRect(ipcmsg::Rect::fromParams(wParam, lParam));
    return true;

  // Everything below starts something -- a run, a dialog -- so is done
  // AFTER returning: the viewer may be waiting on this message.
  case ipcmsg::kViewerRerun:
    QTimer::singleShot(0, this, [this]() {
      if (simRun == nullptr) onRunSim();
    });
    return true;

  case ipcmsg::kViewerAbort:
    QTimer::singleShot(0, this, [this]() {
      if (simRun != nullptr) simRun->abort();
    });
    return true;

  case ipcmsg::kViewerOpen:
  case ipcmsg::kViewerOpenDemo:
  case ipcmsg::kViewerNewSym:
  case ipcmsg::kViewerNewSch:
  case ipcmsg::kViewerNewAscii:
  case ipcmsg::kViewerOpenMru:
    QTimer::singleShot(0, this,
                       [this, msg, wParam]() { onViewerFileCmd(msg, wParam); });
    return true;

  default:
    return false;
  }
}

void MainWin::postToSim(unsigned msg, quint64 wParam) const {
#ifdef Q_OS_WIN
  PostMessageW(reinterpret_cast<HWND>(simHwnd), msg,
               static_cast<WPARAM>(wParam), 0);
#else
  Q_UNUSED(msg);
  Q_UNUSED(wParam);
#endif
}

void MainWin::storeViewerRect(const ipcmsg::Rect &rect) {
  // A minimized window reports a rectangle far off-screen; that is not
  // where it should open next time.
  if (!IpcViewer::onScreen(rect)) return;

  viewerRect = rect;
  saveViewerRect();
}

void MainWin::onNotImplemented() {
  QAction *act = qobject_cast<QAction *>(sender());

  // The action's own text, with the menu accelerator markers stripped
  // -- "&Place a &Bus Tap" is not what the user called it.
  QString name = (act != nullptr) ? act->text() : tr("that operation");
  name.remove(QLatin1Char('&'));
  name.remove(QStringLiteral("..."));

  QMessageBox::information(
      this, tr("Not Implemented"),
      tr("Operation not yet implemented (%1).").arg(name.trimmed()));
}

void MainWin::onAddHierEntry() {
  SchView *view = activeView();
  if (view == nullptr || view->docType() != SchView::DocType::Sch) return;

  QString type;
  if (!HierEntryDlg::choose(this, type)) return;

  // The designator it will keep -- the lowest free X -- so the name can
  // carry it. The placement assigns designators too, and keeps a free one.
  QSet<QString> taken = sch::core::refdes::existing(view->tree().root());
  const QString refdes =
      sch::core::refdes::nextFree(QStringLiteral("X"), taken);

  // <sheet>_X#, as QSpice names a drawn block; Untitled_X# before the
  // sheet has a name.
  QString sheet = QFileInfo(view->filePath()).completeBaseName();
  if (sheet.isEmpty()) sheet = QStringLiteral("Untitled");
  QString name = QStringLiteral("%1_%2").arg(sheet, refdes);

  // A DLL block's name is the DLL's and its C++ source's: an identifier.
  if (type == DllBlock::typeName()) {
    for (QChar &ch : name)
      if (!ch.isLetterOrNumber() && ch != QLatin1Char('_'))
        ch = QLatin1Char('_');
    if (name.front().isDigit()) name.prepend(QLatin1Char('_'));
  }

  const QByteArray bytes =
      sch::core::encodeCp1252(HierEntryDlg::blockText(type, refdes, name));
  const ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())),
      /*reqFileID=*/false);
  if (!result.ok) {
    qWarning("Add Hierarchical Entry: the new block did not parse");
    return;
  }

  // Floating under the pointer, dropped with a click -- and selected, as
  // any placement leaves what it dropped -- then back to Select.
  const QList<QGraphicsItem *> items =
      SchTreeBuilder::buildTopLevelItems(result.tree);
  if (items.isEmpty()) return;

  view->beginPlacement(items, /*keepFreeRefDes=*/true,
                       tr("Add Hierarchical Entry"));
}

void MainWin::onSchContextMenu(const QPoint &globalPos) {
  // A symbol's canvas has a menu of its own.
  if (docView != nullptr && docView->docType() == SchView::DocType::Sym) {
    onSymContextMenu(globalPos);
    return;
  }

  // Built from the SAME actions as the menu bar, so their shortcuts,
  // text and enabled state are defined once. The canvas menu is not a
  // subset of the Edit menu, though -- it carries the display toggles
  // and the simulation entries, and leaves out the clipboard -- so the
  // two are assembled separately from a common pool.
  QMenu menu(this);

  menu.addAction(ui->actRunSim);
  menu.addSeparator();

  menu.addAction(ui->actAddWire);
  menu.addAction(ui->actPlaceGnd);
  menu.addAction(ui->actPlaceNetName);
  menu.addAction(ui->actPlaceTxt);
  menu.addAction(ui->actPlaceBusTap);
  menu.addMenu(ui->menuDrawGraphicalAnnot);
  menu.addSeparator();

  menu.addAction(ui->actShowGrid);
  menu.addAction(ui->actMarkTextAnchors);
  menu.addAction(ui->actHideRefDes);
  menu.addSeparator();

  menu.addAction(ui->actHierEntry);
  menu.addAction(ui->actOpenParent);
  menu.addSeparator();

  menu.addAction(ui->actUndo);
  menu.addAction(ui->actRedo);
  menu.addSeparator();

  menu.addAction(ui->actCopyBitmap);
  menu.addAction(ui->actRecomputeOp);
  menu.addAction(ui->actSuspendOp);

  menu.exec(globalPos);
}

void MainWin::onSymContextMenu(const QPoint &globalPos) {
  // QSpice's symbol editor's, from the window's own actions: the drawing
  // tools and Pin in its order (Image after them -- QSpice's symbol editor
  // takes a pasted picture but has no entry for one), then Undo and Redo
  // and Copy Symbol to Clipboard; Mark Text Anchor Points; and Show Grid
  // with Allow Overlapping Pins last. The 4-point arc follows the 3-point one:
  // a symbol may hold either (Robert, 2026-11-20).
  QMenu menu(this);

  for (QAction *act :
       {ui->actAnnotArc, ui->actAnnotArc4P, ui->actAnnotBox, ui->actAnnotCoil,
        ui->actAnnotEllipse, ui->actAnnotLine, ui->actSymPin, ui->actPlaceTxt,
        ui->actAnnotTriangle, ui->actAnnotZigZag, ui->actAnnotImage})
    menu.addAction(act);
  menu.addSeparator();

  // The symbol's texts in a new order.
  if (docView != nullptr && docView->tree().root() != nullptr) {
    QAction *orderAct = menu.addAction(tr("Attribute Or&der..."));
    connect(orderAct, &QAction::triggered, this, [this]() {
      if (docView != nullptr)
        docView->showTextOrder(docView->tree().root(), NodePtr());
    });
    menu.addSeparator();
  }

  menu.addAction(ui->actUndo);
  menu.addAction(ui->actRedo);
  menu.addAction(ui->actSymCopyToClipboard);
  menu.addSeparator();

  menu.addAction(ui->actMarkTextAnchors);
  menu.addSeparator();

  // Last, after a separator (Robert, 2026-12-03).
  menu.addAction(ui->actShowGrid);
  menu.addAction(ui->actSymOverlapPins);

  menu.exec(globalPos);
}

void MainWin::focusCurrView() {
  if (SchView *currView = activeView()) currView->setFocus();
}

void MainWin::onSymFieldEdited(const NodePtr &node, int field,
                               const QString &oldValue,
                               const QString &newValue) {
  SchView *currView = activeView();
  if (currView == nullptr || currView->scene() == nullptr) return;

  // The component the edited record belongs to, so its drawing can be
  // repainted -- a changed refdes or pin net changes what is on screen.
  SchItemComp *comp = nullptr;
  for (QGraphicsItem *item : currView->scene()->selectedItems()) {
    if (SchItemComp *asComp = dynamic_cast<SchItemComp *>(item)) {
      comp = asComp;
      break;
    }
  }

  // Or the symbol of a selected ATTRIBUTE label, which the pane is also
  // showing -- see updtSymProps(). Without this the edit was recorded
  // but the symbol was not repainted.
  if (comp == nullptr)
    comp = dynamic_cast<SchItemComp *>(currView->activeAttrSymbol());

  // A new selection in a multiple-choice attribute of a placed LOOKUP
  // symbol rebuilds the symbol (LookupMergeCmd) in the same undo step.
  // Every LOOKUP is rebuilt, whichever attribute changed -- what QSpice
  // settles on when the schematic is next opened.
  const NodePtr symNode  = (node != nullptr) ? node->parent() : nullptr;
  const NodePtr compNode = (symNode != nullptr) ? symNode->parent() : nullptr;
  const bool    lookup =
      field == static_cast<int>(SetSymFieldCmd::Field::TextContent) &&
      currView->docType() == SchView::DocType::Sch && compNode != nullptr &&
      compNode->getEnumID() == QPI::COMP &&
      sch::progattr::parse(oldValue).kind == sch::progattr::Kind::Choice &&
      sch::progattr::hasLookup(symNode);

  if (lookup && (comp == nullptr || comp->node() != compNode)) {
    comp = nullptr;
    for (QGraphicsItem *item : currView->scene()->items()) {
      SchItemComp *asComp = dynamic_cast<SchItemComp *>(item);
      if (asComp == nullptr || asComp->node() != compNode) continue;
      comp = asComp;
      break;
    }
  }

  QUndoCommand *macro =
      (lookup && comp != nullptr) ? new QUndoCommand() : nullptr;

  SetSymFieldCmd *cmd =
      new SetSymFieldCmd(node, static_cast<SetSymFieldCmd::Field>(field),
                         oldValue, newValue, comp, macro);

  // A symbol document's records belong to the whole drawing: its type,
  // say, decides how every pin is drawn.
  if (currView->docType() == SchView::DocType::Sym)
    cmd->setRefreshScene(currView->scene());

  if (macro == nullptr) {
    currView->undoStack()->push(cmd);
    return;
  }

  macro->setText(cmd->text());
  LookupMergeCmd *merge = new LookupMergeCmd(comp, macro);
  currView->undoStack()->push(macro);

  const QString name = SchLookup::instanceName(compNode);
  const QString pins = merge->plan().pinCountNote(name);
  reportLookup(merge->plan().problems(name), QStringList(),
               pins.isEmpty() ? QStringList() : QStringList{pins});
}

void MainWin::reportLookup(const QStringList &problems,
                           const QStringList &changed,
                           const QStringList &notes) {
  for (const QString &line : changed)
    outputPnl->appendLine(OutputPnl::Console::Messages, line);
  for (const QString &line : problems)
    outputPnl->appendLine(OutputPnl::Console::Messages, line);
  for (const QString &line : notes)
    outputPnl->appendLine(OutputPnl::Console::Messages, line);

  const QStringList warnings = problems + notes;
  if (warnings.isEmpty()) return;

  // Shown, as QSpice's message area shows it, when something is wrong.
  ui->actViewOutput->setChecked(true);
  outputPnl->showConsole(OutputPnl::Console::Messages);
  ui->statBar->showMessage(warnings.constFirst(), 6000);
}

void MainWin::onHighlightPart(const NodePtr &partNode) {
  highlightPart(partNode, true);
}

void MainWin::highlightPart(const NodePtr &partNode, bool markSelected) {
  SchView *currView = activeView();
  if (currView == nullptr || currView->scene() == nullptr) return;

  markedPart = nullptr;
  if (partMarkTimer != nullptr) partMarkTimer->stop();
  currView->flashSelectedPart(nullptr);

  // Every pin and text in the view is told, so the previous highlight
  // clears without having to remember which one it was.
  // setHighlighted() only repaints on an actual change, so this costs
  // nothing when nothing moves.
  //
  // Matched by NODE, not by index: a part's position among the scene's
  // child items need not follow record order.
  //
  // Not a part already SELECTED: its selection box shows which it is, and
  // red would only hide its own color (Robert, 2026-11-20). When
  // `markSelected`, its selection outline flashes instead, to draw the eye
  // (Robert, 2026-12-03).
  for (QGraphicsItem *item : currView->scene()->items()) {
    SchItemBase *part = dynamic_cast<SchItemBase *>(item);

    // A pin with no record is Add Port's marker, lit for as long as it
    // shows: not this pane's to switch off.
    if (part == nullptr || part->node() == nullptr) continue;

    const bool match    = (partNode != nullptr && part->node() == partNode);
    const bool selected = currView->isPartSelected(part);
    const bool lit      = match && !selected;
    if (match && selected && markSelected) markedPart = partNode;
    if (SchItemPin *pin = dynamic_cast<SchItemPin *>(part))
      pin->setHighlighted(lit);
    else if (SchItemText *text = dynamic_cast<SchItemText *>(part))
      text->setHighlighted(lit);
  }

  if (markedPart == nullptr) return;

  currView->flashSelectedPart(markedPart);
  if (partMarkTimer == nullptr) {
    partMarkTimer = new QTimer(this);
    partMarkTimer->setSingleShot(true);
    connect(partMarkTimer, &QTimer::timeout, this, &MainWin::endPartMark);
  }
  partMarkTimer->start(kPartMarkMs);
}

void MainWin::endPartMark() {
  if (partMarkTimer != nullptr) partMarkTimer->stop();
  if (markedPart == nullptr) return;

  const NodePtr part = markedPart;
  markedPart         = nullptr;

  SchView *currView = activeView();
  if (currView == nullptr || currView->scene() == nullptr) return;
  currView->flashSelectedPart(nullptr);

  // Back to what the row asks for: no mark on a part still selected; the
  // mark on one deselected meanwhile, its row still current.
  for (QGraphicsItem *item : currView->scene()->items()) {
    SchItemBase *candidate = dynamic_cast<SchItemBase *>(item);
    if (candidate == nullptr || candidate->node() != part) continue;

    const bool lit = !currView->isPartSelected(candidate);
    if (SchItemPin *pin = dynamic_cast<SchItemPin *>(candidate))
      pin->setHighlighted(lit);
    else if (SchItemText *text = dynamic_cast<SchItemText *>(candidate))
      text->setHighlighted(lit);
  }
}

void MainWin::onPartChosen(const NodePtr        &partNode,
                           Qt::KeyboardModifiers mods) {
  SchView *currView = activeView();
  if (currView == nullptr) return;

  // Hidden parts cannot be selected: there is nothing to see or click.
  if (!currView->choosePart(partNode, mods)) {
    QApplication::beep();
    return;
  }

  // Selected now: the selection box shows it, so its red goes. It is not
  // brought back when the part is deselected -- only by clicking the row
  // again.
  highlightPart(partNode, false);
}

void MainWin::updtSymProps() {
  if (symPropsPnl == nullptr) return;

  // A SYMBOL document: the pane is always its own -- the selected pin or
  // text, if one, picked out in it. Not while content floats, as below.
  SchView *symView = activeView();
  if (symView != nullptr && symView->docType() == SchView::DocType::Sym) {
    symPropsPnl->setSchematicDir(
        symView->filePath().isEmpty()
            ? QString()
            : QFileInfo(symView->filePath()).absolutePath(),
        /*relativeLinks=*/false);

    if (symView->isPlacing()) {
      symPropsPnl->showComponent(nullptr);
      return;
    }

    symPropsPnl->showSymbol(symView->tree().root());
    symPropsPnl->selectPart(symView->activePartNode());
    return;
  }

  // Exactly one component selected: show it. Anything else -- nothing,
  // several things, a wire -- clears the pane, rather than leaving it
  // showing a component that is no longer the subject.
  NodePtr        component;
  QGraphicsItem *compItem = nullptr;

  // NOT floating content. An inserted component is selected while it is
  // being placed, and showing it here made its fields editable -- an
  // edit would record an undo command against an item that canceling
  // the placement then deletes.
  SchView *currView = activeView();
  if (currView != nullptr && currView->scene() != nullptr &&
      !currView->isPlacing()) {
    const QList<QGraphicsItem *> sel = currView->scene()->selectedItems();

    // A selected ATTRIBUTE label stands for its symbol: clicking a value
    // that sits away from the body shows that symbol, as clicking the
    // body does. Only with nothing else selected.
    QGraphicsItem *subject = (sel.size() == 1) ? sel.first() : nullptr;
    if (sel.isEmpty()) subject = currView->activeAttrSymbol();

    if (SchItemComp *comp = dynamic_cast<SchItemComp *>(subject)) {
      component = comp->node();
      compItem  = comp;
    }
  }

  // Where the Library File editor's file dialogs should open: beside the
  // schematic being edited, which is where its library files usually
  // live. An unsaved document has no folder yet, and the editor then
  // falls back to wherever the last load or save went.
  if (currView != nullptr && !currView->filePath().isEmpty())
    symPropsPnl->setSchematicDir(QFileInfo(currView->filePath()).absolutePath(),
                                 true);

  // The scene item goes with it: a pin's net usually comes from what is
  // wired to it rather than from the record.
  symPropsPnl->showComponent(component, compItem);

  // The selected or edited part -- a block pin, an attribute: its row.
  if (currView != nullptr && component != nullptr)
    symPropsPnl->selectPart(currView->activePartNode());
}

// Debug builds only: a top-level Debug menu, after Tools (Robert,
// 2026-11-16). Built in code so a Release build has no trace of it in the
// menus or the .ui.
//
//   Dump Connectivity  the sheet's connectivity as text, from the
//                      record-tree model (SchConnDump)
//   Re-Anchor Nets     TEMPORARY: the current net-anchor rules applied to
//                      every net, for comparing ours with QSpice's
//   Inspect Clipboard  what is on the clipboard and what Paste makes of
//                      it (ClipInspectDlg) -- symbols too, so the menu
//                      shows in every window and only the two above are
//                      a sheet's
void MainWin::addDebugMenu() {
  // A whole-body `if constexpr`, not an early return: in Release the
  // rest would otherwise be unreachable code (a warning).
  if constexpr (Version::kIsDebugBuild) {
    QMenu *debugMenu = new QMenu(tr("&Debug"), this);
    menuBar()->insertMenu(ui->menuPrefs->menuAction(), debugMenu);
    debugMenuAct = debugMenu->menuAction();

    QAction *dumpAct = debugMenu->addAction(tr("Dump &Connectivity"));
    dumpAct->setObjectName(QStringLiteral("actDumpConnectivity"));
    dumpAct->setToolTip(tr("Write this sheet's nets, junctions and "
                           "unconnected pins to <name>.conn.txt"));
    connect(dumpAct, &QAction::triggered, this, &MainWin::onDumpConnectivity);

    QAction *anchorAct = debugMenu->addAction(tr("Re-&Anchor Nets"));
    anchorAct->setObjectName(QStringLiteral("actReAnchorNets"));
    anchorAct->setToolTip(tr("Apply the current net-anchor rules to every "
                             "net (temporary, for testing)"));
    connect(anchorAct, &QAction::triggered, this, &MainWin::onReAnchorNets);

    debugMenu->addSeparator();
    QAction *inspectAct = debugMenu->addAction(tr("&Inspect Clipboard..."));
    inspectAct->setObjectName(QStringLiteral("actInspectClipboard"));
    inspectAct->setToolTip(
        tr("What is on the clipboard and what Paste makes of it"));
    connect(inspectAct, &QAction::triggered, this, [this]() {
      ClipInspectDlg::show(this, SchClpbrd::readClipboard());
    });
  }
}

void MainWin::onDumpConnectivity() {
  SchView *v = activeView();
  if (v == nullptr) return;

  const QString path  = v->filePath();
  const QString title = v->property(kBaseTabLblProp).toString();
  const QString name  = path.isEmpty() ? title : QFileInfo(path).fileName();

  const QString text = sch::core::conndump::dumpModel(
      sch::core::NetModel(v->tree().root()), name);

  // Beside the schematic, as <name>.conn.txt -- LF line ends, UTF-8, so
  // dumps from two builds compare byte for byte (and with the step-0
  // reference dumps). An unsaved document has nowhere to put it and is
  // only shown.
  QString dumpPath;
  if (!path.isEmpty()) {
    const QFileInfo info(path);
    dumpPath =
        QDir(info.absolutePath())
            .filePath(info.completeBaseName() + QStringLiteral(".conn.txt"));

    QFile      file(dumpPath);
    const bool ok = file.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
                    file.write(text.toUtf8()) >= 0;
    if (!ok) {
      ui->statBar->showMessage(tr("Could not write the connectivity dump"),
                               5000);
      dumpPath.clear();
    } else {
      ui->statBar->showMessage(tr("Connectivity written to %1")
                                   .arg(QDir::toNativeSeparators(dumpPath)),
                               5000);
    }
  }

  TextViewWin *win = newTextWin();
  win->setDocTitle(tr("Connectivity - %1").arg(name));
  win->setFileFilters({tr("Text Files (*.txt)"), tr("All Files (*.*)")});
  if (!dumpPath.isEmpty()) win->setSuggestedPath(dumpPath);
  win->setText(text);
  win->show();
}

void MainWin::onReAnchorNets() {
  SchView *v = activeView();
  if (v == nullptr) return;

  const int changed = v->reAnchorAllNets();
  ui->statBar->showMessage(tr("Re-Anchor Nets: %n net(s) changed", "", changed),
                           5000);
}

void MainWin::onDelete() {
  if (SchView *v = activeView()) v->deleteSel();
}

namespace {

// A component's «type:» -- "R", "QN", "Ø(.DLL)" -- which is what
// the help mapping keys on. NOT «symbol X», which is the symbol's name.
QString symbolTypeOf(const SchItemBase *comp) {
  if (comp == nullptr || comp->node() == nullptr) return QString();

  const NodePtr symNode = comp->node()->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  const NodePtr typeNode = symNode->findFirstOf(QPI::TYPE);
  if (typeNode == nullptr) return QString();

  const ItemTypePtr type = std::static_pointer_cast<ItemType>(typeNode->item());
  if (type == nullptr) return QString();

  return sch::core::decodeQSpiceString(type->text.getValue()).trimmed();
}

} // namespace

void MainWin::openHierSchematic(SchItemBase *comp, SchView *view) {
  if (comp == nullptr || view == nullptr) return;

  QString path;
  if (!sch::app::hierSchematicPath(this, comp->node(), view->filePath(), path))
    return;

  // A block naming the schematic it sits in.
  if (AppInstances::samePath(view->filePath(), path)) {
    QMessageBox::information(
        this, tr("Open Schematic"),
        tr("The block's schematic is the one shown here:\n\n%1")
            .arg(QDir::toNativeSeparators(path)));
    return;
  }

  if (checkOpenElsewhere(path, this)) return;

  // -copy: the check above has been made, and answered. -parent: where it
  // was entered from, for Open Parent Schematic.
  QStringList args = {path, QString::fromLatin1(AppInstances::kCopySwitch)};
  if (!view->filePath().isEmpty())
    args << QString::fromLatin1(AppInstances::kParentSwitch)
         << view->filePath();
  spawnInstance(args);
}

void MainWin::onOpenParent() {
  if (docView == nullptr || docView->docType() != SchView::DocType::Sch) return;

  const QString childPath = docView->filePath();
  if (childPath.isEmpty()) return;

  // Entered from a parent that is still open: straight back to it, as
  // QSpice does.
  if (!parentSchPath.isEmpty()) {
    const quintptr window =
        AppInstances::findWindowWithFile(this, parentSchPath);
    if (window != 0) {
      AppInstances::activate(window);
      return;
    }
  }

  // Otherwise the parents are found. The one it was entered from is
  // offered even if it is not where the search looks.
  QApplication::setOverrideCursor(Qt::WaitCursor);
  QStringList parents = sch::core::hier::findParents(childPath);
  QApplication::restoreOverrideCursor();

  if (!parentSchPath.isEmpty() && QFileInfo::exists(parentSchPath)) {
    bool listed = false;
    for (const QString &path : parents)
      listed = listed || AppInstances::samePath(path, parentSchPath);
    if (!listed) parents.prepend(parentSchPath);
  }

  QStringList openOnes;
  for (const QString &path : parents)
    if (AppInstances::findWindowWithFile(this, path) != 0) openOnes << path;

  ParentSchDlg dialog(parents, openOnes, childPath, this);
  if (dialog.exec() != QDialog::Accepted) return;

  if (dialog.choice() == ParentSchDlg::Choice::Create) {
    createParentSch();
    return;
  }

  if (dialog.choice() != ParentSchDlg::Choice::Open) return;

  const QString  path   = dialog.parentPath();
  const quintptr window = AppInstances::findWindowWithFile(this, path);
  if (window != 0) {
    AppInstances::activate(window);
    return;
  }

  // -copy: just checked, and not open anywhere.
  spawnInstance({path, QString::fromLatin1(AppInstances::kCopySwitch)});
}

void MainWin::createParentSch() {
  if (docView == nullptr) return;

  const QString title = tr("Create New Parent");

  // A block connects through its pins, one per port: no ports, nothing
  // to connect.
  if (sch::core::hier::portNames(docView->tree().root()).isEmpty()) {
    QMessageBox::information(
        this, title,
        tr("This schematic has no ports, so a block for it would have no "
           "pins.\n\nMark the net labels that connect to the outside as "
           "ports (right-click a net label > Port), then try "
           "again."));
    return;
  }

  // The block must match the file the parent will open.
  if (!docView->undoStack()->isClean()) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, title,
        tr("This schematic has unsaved changes. Save it first, so the new "
           "parent's block matches it?"),
        QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Save);
    if (answer != QMessageBox::Save || !saveDoc(docView)) return;
  }

  const QString   childPath = docView->filePath();
  const QFileInfo child(childPath);
  const QDir      childDir(child.absolutePath());
  QDir            aboveDir(child.absolutePath());
  const bool      hasAbove = aboveDir.cdUp();

  // QSpice's name, Parent.<child>.qsch, numbered when taken.
  QString suggested = childDir.filePath(
      QStringLiteral("Parent.%1.qsch").arg(child.completeBaseName()));
  for (int n = 2; QFileInfo::exists(suggested); ++n)
    suggested = childDir.filePath(QStringLiteral("Parent%1.%2.qsch")
                                      .arg(n)
                                      .arg(child.completeBaseName()));

  QString path;
  for (;;) {
    path = QFileDialog::getSaveFileName(this, title, suggested,
                                        tr("QSpice Schematics (*.qsch)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QStringLiteral(".qsch"), Qt::CaseInsensitive))
      path += QStringLiteral(".qsch");
    suggested = path;

    if (AppInstances::samePath(path, childPath)) {
      QMessageBox::information(this, title,
                               tr("That is this schematic. Choose another "
                                  "name."));
      continue;
    }

    if (AppInstances::findWindowWithFile(this, path) != 0) {
      QMessageBox::information(
          this, title,
          tr("%1 is open in another window. Choose another name, or close "
             "it first.")
              .arg(QDir::toNativeSeparators(path)));
      continue;
    }

    // The child's folder and the one above it are where Open Parent
    // looks; anywhere else works, but will not be found again.
    const QString folder = QFileInfo(path).absolutePath();
    const bool    searched =
        AppInstances::samePath(folder, childDir.absolutePath()) ||
        (hasAbove && AppInstances::samePath(folder, aboveDir.absolutePath()));
    if (searched) break;

    QMessageBox box(
        QMessageBox::Warning, title,
        tr("%1 is not where Open Parent Schematic looks for this "
           "schematic's parents -- its own folder and the one "
           "above it -- so it will not find this file later.\n\n"
           "The block will still open %2.")
            .arg(QDir::toNativeSeparators(folder), child.fileName()),
        QMessageBox::NoButton, this);
    QPushButton *saveBtn =
        box.addButton(tr("Save Here Anyway"), QMessageBox::AcceptRole);
    QPushButton *againBtn =
        box.addButton(tr("Choose Again"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(againBtn);
    box.exec();

    if (box.clickedButton() == saveBtn) break;
    if (box.clickedButton() != againBtn) return;
  }

  // Pin names measured as the schematic draws text, at font size 1.
  QFont font = sch::render::schematicFontFamily();
  font.setPixelSize(
      qMax(1, static_cast<int>(std::lround(sch::render::fontPixelSize(1.0)))));
  const QFontMetricsF metrics(font);

  const std::string text = sch::core::hier::parentSchematicText(
      docView->tree().root(), childPath, path, [&metrics](const QString &name) {
        return metrics.horizontalAdvance(name);
      });

  // Through the parser, so what is written is what QSchEdit itself would
  // save.
  const ItemTreeIO::ParseResult parsed = ItemTreeIO::readString(text, true);
  const std::string             out =
      parsed.ok ? ItemTreeIO::writeString(parsed.tree) : std::string();

  QFile file(path);
  if (out.empty() || !file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
      file.write(out.data(), static_cast<qint64>(out.size())) !=
          static_cast<qint64>(out.size())) {
    qWarning().noquote() << title << "not written:"
                         << (out.empty() ? QStringLiteral("no output")
                                         : file.errorString())
                         << "|" << logdetail::file(path);
    QMessageBox::critical(
        this, title,
        tr("Could not write %1.").arg(QDir::toNativeSeparators(path)));
    return;
  }
  file.close();

  spawnInstance({path, QString::fromLatin1(AppInstances::kCopySwitch)});
}

void MainWin::showSymbolMenu(const QPoint &globalPos, SchItemBase *comp,
                             SchView *view) {
  // The menu QSpice shows for a symbol, which is not the generic
  // element menu: a component has attributes, stuffing and an absolute
  // orientation, none of which mean anything for a box or a wire.
  QMenu menu(this);

  // A hierarchical block's schematic, first, as the menu's default entry
  // -- "Enter Schematic", QSpice's name for it. This menu is the only way
  // in: a double-click on the block's empty area opens its box for
  // resizing instead.
  const bool isBlock = sch::core::hier::isBlock(comp->node());
  if (isBlock) {
    QAction *openAct = menu.addAction(tr("Enter Schematic"));
    menu.setDefaultAction(openAct);
    connect(openAct, &QAction::triggered, this,
            [this, comp, view]() { openHierSchematic(comp, view); });
    menu.addSeparator();
  }

  QAction *addAttrAct = menu.addAction(addAttrIcon, tr("Add Attribute"));

  // The component's texts in a new order -- this instance's copy.
  if (const NodePtr symNode = comp->node()->findFirstOf(QPI::SYM)) {
    QAction *orderAct = menu.addAction(tr("Attribute Or&der..."));
    connect(orderAct, &QAction::triggered, this,
            [view, symNode]() { view->showTextOrder(symNode, NodePtr()); });
  }

  // The component's symbol, as the schematic holds it, opened as a new
  // symbol -- the Symbol & IP Browser's Open Copy & Edit.  A COPY: Nothing
  // done to it reaches this schematic; its first Save asks where.
  if (comp->node()->findFirstOf(QPI::SYM) != nullptr) {
    QAction *copyAct = menu.addAction(tr("Open Copy in Symbol Editor"));
    connect(copyAct, &QAction::triggered, this, [this, comp]() {
      openSymbolCopy(comp->node(), QString(), /*asText=*/false);
    });
  }

  // A DLL block is a block too, as far as its ports and stuffing go --
  // QSpice offers it Add Port and Disable Block.
  const bool portBlock = isBlock || DllBlock::isDllBlock(comp->node());

  // A block's new ports, placed one per click.
  if (portBlock) {
    QAction *addPortAct = menu.addAction(addPortIcon, tr("Add Port"));
    connect(addPortAct, &QAction::triggered, this, [view, comp]() {
      if (view->beginAddPort(comp)) view->setFocus();
    });
  }

  // --- Orientation, as an ABSOLUTE choice ---
  QMenu *orient = menu.addMenu(tr("Orientation"));

  QActionGroup *group = new QActionGroup(orient);
  group->setExclusive(true);

  // Rotation only: the mirror bit is left as it is, so mirroring a
  // symbol and then choosing "Rotated 90" keeps it mirrored.
  const int current = comp->orientCode();
  const int mirror  = (current >= 0) ? (current & 0x8) : 0;

  // MIRROR FIRST, above a separator: it is not one of the rotation
  // choices but a flag on top of whichever is current -- a symbol can
  // be mirrored at any of the four.
  QAction *mirrorAct = orient->addAction(tr("Mirrored"));
  mirrorAct->setCheckable(true);
  mirrorAct->setChecked(mirror != 0);

  connect(mirrorAct, &QAction::triggered, this, [view, comp, current]() {
    // Toggles the bit and leaves the rotation alone.
    view->setComponentOrient(comp, current ^ 0x8);
  });

  orient->addSeparator();

  const QList<QPair<QString, int>> choices = {
      {tr("Normal"), 0},
      {tr("Rotated -90°"), 6},
      {tr("Rotated 90°"), 2},
      {tr("Rotated 180°"), 4},
  };

  for (const QPair<QString, int> &choice : choices) {
    QAction *act = orient->addAction(choice.first);
    act->setCheckable(true);
    act->setChecked((current & 0x7) == choice.second);
    group->addAction(act);

    const int code = choice.second | mirror;
    connect(act, &QAction::triggered, this,
            [view, comp, code]() { view->setComponentOrient(comp, code); });
  }

  // The ODD codes, in their own submenu as QSpice has them.
  //
  // These need no library columns, unlike the quarter turns: QSpice
  // re-authors NOTHING for a 45-degree orientation. Setting one on four
  // transistors that were at 0, -90, +90 and 180 left every symbol
  // subtree byte-identical and changed only the component's rotation
  // code -- all four to 7. So a 45 is a pure rendering transform, with
  // the odd-code matrix, its sqrt(2) enlargement and slanted labels,
  // and it is ABSOLUTE rather than additive.
  //
  // They stay in a submenu because the result is cosmetically rough:
  // labels come out slanted, keeping whatever alignment they had.
  QMenu *inc45 = orient->addMenu(tr("45° Increments"));

  QActionGroup *group45 = new QActionGroup(inc45);
  group45->setExclusive(true);

  const QList<QPair<QString, int>> odds = {
      {tr("Rotated 45°"), 1},
      {tr("Rotated 135°"), 3},
      {tr("Rotated -135°"), 5},
      {tr("Rotated -45°"), 7},
  };

  for (const QPair<QString, int> &odd : odds) {
    QAction *act = inc45->addAction(odd.first);
    act->setCheckable(true);
    act->setChecked((current & 0x7) == odd.second);
    group45->addAction(act);

    const int code = odd.second | mirror;
    connect(act, &QAction::triggered, this,
            [view, comp, code]() { view->setComponentOrient(comp, code); });
  }

  // No "Show Symbol Properties", which QSpice has here: selecting the
  // symbol already shows it in the Symbol Properties pane.

  const bool isDll = DllBlock::isDllBlock(comp->node());

  // Netlist Subcircuit, a hierarchical block's: not implemented yet.
  if (isBlock) {
    QAction *netlistAct = menu.addAction(tr("&Netlist Subcircuit"));
    connect(netlistAct, &QAction::triggered, this, &MainWin::onNotImplemented);
  }

  if (isDll) addDllMenus(menu, comp, view);

  menu.addSeparator();

  // --- Stuffing ---
  const int stuff = comp->stuffCode();

  // The window's own commands, so the keys set for them in Keyboard
  // Shortcuts show here and work without the menu (Robert, 2026-12-25).
  // They act on the selected component, which this menu is for.
  //
  // A block's stuff code 1 is QSpice's "Disable Block" -- the same flag
  // under the name that fits a block, for as long as the menu is open.
  // A block is never stuffed with a jumper, so that entry is left out for
  // one, as it is for anything without two pins: A link across three pins
  // has no meaning.
  ui->actDoNotStuff->setText(portBlock ? tr("Disable Block")
                                       : tr("Do Not Stuff"));
  ui->actDoNotStuff->setChecked(stuff == 1);
  menu.addAction(ui->actDoNotStuff);

  const SchItemComp *asComp = dynamic_cast<const SchItemComp *>(comp);
  if (asComp != nullptr && canStuffWithJumper(asComp)) {
    ui->actStuffJumper->setChecked(stuff == 2);
    menu.addAction(ui->actStuffJumper);
  }

  // Buy Now, an ordinary part's: not implemented yet.
  if (!portBlock) {
    QAction *buyAct = menu.addAction(tr("&Buy Now"));
    connect(buyAct, &QAction::triggered, this, &MainWin::onNotImplemented);
  }

  // Resistors, capacitors and inductors only: a list of preferred values
  // for the component's value -- see StdValueDlg.
  StdValueDlg::Kind stdKind   = StdValueDlg::Kind::Resistor;
  QAction          *stdValAct = nullptr;
  if (StdValueDlg::kindOf(comp->node(), stdKind) &&
      StdValueDlg::valueNode(comp->node()) != nullptr)
    stdValAct = menu.addAction(tr("Standard Value"));

  // A part from QSpice's catalogs, for the kinds it has them for --
  // diodes, bipolar transistors, FETs. See SelGuideDlg.
  QAction *guideAct = nullptr;
  if (SelGuideDlg::available(comp))
    guideAct = menu.addAction(tr("Selection Guide"));

  menu.addSeparator();
  menu.addAction(ui->actCut);
  menu.addAction(ui->actCopy);
  menu.addAction(ui->actDelete);

  // QSpice's help on this component, last, as help is on every context
  // menu (Robert, 2026-12-13).  One label for every kind, where QSpice
  // has three.  The page follows the symbol's type -- the device's page,
  // the DLL block page, or Hierarchy.htm for a hierarchical block's blank
  // type (SchHelp::pageForSymbolType()).
  menu.addSeparator();
  QAction *helpAct = menu.addAction(tr("Related QSpice Help"));

  // The symbol's OWN help page, chosen from its type.
  connect(helpAct, &QAction::triggered, this, [this, comp]() {
    const QString page = SchHelp::pageForSymbolType(symbolTypeOf(comp));

    if (page.isEmpty()) {
      SchHelp::showContents(this);
      return;
    }

    SchHelp::showTopic(this, page);
  });

  if (stdValAct != nullptr)
    connect(stdValAct, &QAction::triggered, this, [this, view, comp]() {
      StdValueDlg::editValue(this, view->undoStack(), comp);
    });

  if (guideAct != nullptr)
    connect(guideAct, &QAction::triggered, this, [this, view, comp]() {
      // Unsaved, the sheet has no folder: QSpice's alone is searched.
      const QString path = view->filePath();
      SelGuideDlg::choosePart(this, view->undoStack(), comp,
                              path.isEmpty() ? QString()
                                             : QFileInfo(path).absolutePath());
    });

  connect(addAttrAct, &QAction::triggered, this, [view, comp]() {
    if (view->beginAddAttribute(comp)) view->setFocus();
  });

  menu.exec(globalPos);

  // Its name as Keyboard Shortcuts lists it, whatever the block called
  // it.
  ui->actDoNotStuff->setText(tr("Do Not Stuff"));
}

// ---------------------------------------------------------------------------
// Cross-probing
// ---------------------------------------------------------------------------

QString MainWin::opRawPath() const {
  const QString qraw = viewerQrawPath();
  if (qraw.isEmpty()) return QString();

  const QFileInfo info(qraw);
  return info.dir().filePath(info.completeBaseName() +
                             QStringLiteral(".qopraw"));
}

QString MainWin::probeTooltip(const QStringList &candidates) {
  // View > Suspend Operating Point Display: kept, not shown.
  if (ui->actSuspendOp->isChecked()) return QString();

  const OpPoint *op = opCache.get(opRawPath());
  if (op == nullptr) return QString();

  for (const QString &candidate : candidates) {
    double  value = 0.0;
    QString name;
    QString unit;
    if (!op->lookup(candidate, value, name, unit)) continue;

    return name + QLatin1Char('=') + OpPoint::format(value, unit);
  }

  return QString();
}

void MainWin::probePlot(const QStringList &candidates) {
  if (candidates.isEmpty() || !viewer.isOpen() || viewer.hwnd() == 0) return;

  // The first the viewer's data has -- a pin's current before its wire's
  // voltage.
  for (const QString &candidate : candidates) {
    if (!viewer.canPlot(candidate)) continue;
    if (viewer.plot(candidate)) return;

    qWarning().noquote() << "Probe: the waveform viewer did not plot"
                         << candidate;
    return;
  }

  ui->statBar->showMessage(
      tr("%1 is not in the waveform data").arg(candidates.first()), 4000);
}

// ---------------------------------------------------------------------------
// C++ DLL blocks
// ---------------------------------------------------------------------------

void MainWin::addDllMenus(QMenu &menu, SchItemBase *comp, SchView *view) {
  const DllBlock::Info info = DllBlock::info(comp->node(), view->filePath());

  // --- C++ Interface ---
  QMenu *cppMenu = menu.addMenu(tr("C++ Interface"));

  // Where things stand, first: whether there is a source, and whether
  // the DLL is current. Information, not a command.
  QAction *stateAct = cppMenu->addAction(DllBlock::describe(info));
  stateAct->setEnabled(false);
  cppMenu->addSeparator();

  QAction *openAct = cppMenu->addAction(tr("Open C++ Source"));
  openAct->setEnabled(info.hasSource());

  QAction *createAct = cppMenu->addAction(tr("Create C++ Template"));
  QAction *copyAct   = cppMenu->addAction(tr("Copy Port Definitions"));

  cppMenu->addSeparator();

  QAction *compileAct = cppMenu->addAction(
      info.hasSource() ? tr("Compile %1.cpp").arg(info.dllName)
                       : tr("Compile .DLL"));
  compileAct->setEnabled(info.hasSource());

  connect(openAct, &QAction::triggered, this, [this, info]() {
    openDllSource(info, DllTools::markedCompiler(info.files.cppPath),
                  tr("Open C++ Source"));
  });

  // Each first checks the block's ports (confirmPorts()).
  connect(createAct, &QAction::triggered, this, [this, comp, view]() {
    if (!confirmPorts(tr("Create C++ Template"),
                      incompletePorts({comp}, view->filePath()),
                      tr("Create Anyway")))
      return;
    createCppTemplate(comp, view);
  });

  connect(copyAct, &QAction::triggered, this, [this, comp, view]() {
    if (!confirmPorts(tr("Copy Port Definitions"),
                      incompletePorts({comp}, view->filePath()),
                      tr("Copy Anyway")))
      return;
    copyDllPortDefs(comp, view);
  });

  connect(compileAct, &QAction::triggered, this, [this, info, comp, view]() {
    if (!confirmPorts(tr("Compile"), incompletePorts({comp}, view->filePath()),
                      tr("Compile Anyway")))
      return;
    compileDll(info, true);
  });

  // --- Not implemented: one entry each ---
  QMenu   *verilogMenu = menu.addMenu(tr("Verilog Interface"));
  QAction *verilogAct  = verilogMenu->addAction(tr("Unimplemented"));
  connect(verilogAct, &QAction::triggered, this, [this]() {
    showDllUnimplemented(tr("The Verilog interface"), tr("Verilog Interface"));
  });

  QMenu   *socketMenu = menu.addMenu(tr("Berkeley Socket API"));
  QAction *socketAct  = socketMenu->addAction(tr("Unimplemented"));
  connect(socketAct, &QAction::triggered, this, [this]() {
    showDllUnimplemented(tr("The Berkeley Socket API"),
                         tr("Berkeley Socket API"));
  });
}

namespace {

// "#undef <name>" for each port: the names declared in QUX's variable
// lines ("double &Out = data[1].d; // output" declares Out).
QString undefLines(const QString &variables) {
  static const QRegularExpression nameRe(
      QStringLiteral(R"(([A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*=)"));

  QStringList lines;
  for (const QString &line : variables.split(QLatin1Char('\n'))) {
    const QRegularExpressionMatch m = nameRe.match(line);
    if (m.hasMatch()) lines.append(QStringLiteral("#undef ") + m.captured(1));
  }
  return lines.join(QLatin1Char('\n'));
}

// The template folders, in reading order: the shipped one beside the
// program -- or, from a build folder (x64\<Config>), the project's own --
// then the user's.
QStringList templateFolders(const Prefs &prefs) {
  const QDir appDir(QCoreApplication::applicationDirPath());
  QString    shipped = appDir.filePath(QStringLiteral("CodeGen"));
  if (!QFileInfo::exists(shipped))
    shipped = QDir::cleanPath(appDir.filePath(QStringLiteral("../../CodeGen")));

  return {shipped, prefs.userTemplateDir()};
}

} // namespace

void MainWin::createCppTemplate(SchItemBase *comp, SchView *view) {
  const QString caption = tr("Create C++ Template");
  const QString kind    = QStringLiteral("cpp");

  const DllBlock::Info info = DllBlock::info(comp->node(), view->filePath());

  if (info.state == DllBlock::State::NoName) {
    QMessageBox::warning(this, caption, tr("The block names no DLL."));
    return;
  }
  if (info.state == DllBlock::State::NoFolder) {
    QMessageBox::information(
        this, caption,
        tr("Save the schematic first: %1.cpp is written beside it.")
            .arg(info.dllName));
    return;
  }

  // The templates.
  QStringList                         problems;
  const QStringList                   folders = templateFolders(prefs);
  const QList<sch::codegen::Template> templates =
      sch::codegen::ofKind(sch::codegen::loadFolders(folders, problems), kind);

  for (const QString &problem : problems)
    qWarning().noquote() << "Code templates:" << problem;

  if (templates.isEmpty()) {
    QString text =
        tr("No C++ templates (*%1) were found in:\n\n%2")
            .arg(QString::fromLatin1(sch::codegen::kTemplateExtension),
                 QDir::toNativeSeparators(folders.first()));
    if (!problems.isEmpty())
      text += tr("\n\nProblems:\n") + problems.join(QLatin1Char('\n'));
    QMessageBox::critical(this, caption, text);
    return;
  }

  // The port declarations, from QUX -- the sheet as it is on screen.
  const QString quxExe = sch::link::install::quxExePath();
  if (quxExe.isEmpty()) {
    QMessageBox::critical(
        this, caption,
        tr("QUX.exe was not found, so the port declarations cannot be "
           "made."));
    return;
  }

  QByteArray content;
  if (!contentForQux(view, caption, content)) return;

  QString variables;
  QString error;

  QGuiApplication::setOverrideCursor(Qt::WaitCursor);
  const bool gotVariables = DllBlock::portDefinitions(
      quxExe, view->filePath(), view->property(kBaseTabLblProp).toString(),
      content, netlistTempPrefix(), info.designator, variables, error);
  QGuiApplication::restoreOverrideCursor();

  if (!gotVariables) {
    qWarning().noquote() << "Create C++ Template:" << error;
    QMessageBox::critical(this, caption, error);
    return;
  }

  // What the templates are filled in with.
  sch::codegen::Context context;
  context.values = {
      {QStringLiteral("PROGRAM"), QString::fromLatin1(Version::kProgramName)},
      // Never marked: QSchEdit's own build says nothing about the DLL's.
      {QStringLiteral("VERSION"), QString::fromStdString(Version::numberStr())},
      {QStringLiteral("NAME"), info.dllName},
      {QStringLiteral("FUNC"), info.dllName.toLower()},
      {QStringLiteral("STRUCT"), QStringLiteral("s") + info.dllName.toUpper()},
      {QStringLiteral("INSTANCE"), info.designator},
      {QStringLiteral("VARIABLES"), variables},
      {QStringLiteral("UNDEFS"), undefLines(variables)},
  };

  // The template and its options.
  const QString last    = Prefs::lastTemplate(kind);
  int           initial = 0;
  for (int i = 0; i < templates.size(); ++i)
    if (templates.at(i).title().compare(last, Qt::CaseInsensitive) == 0)
      initial = i;

  const DllTools::Settings tools = DllTools::load();

  CodeGenDlg dlg(tr("Advanced C++ Template Options"), templates, initial,
                 context, tools, info.files, this);
  if (dlg.exec() != QDialog::Accepted) return;

  const sch::codegen::Template &tmpl = templates.at(dlg.chosen());
  Prefs::setLastTemplate(kind, tmpl.title());

  context.on = dlg.optionsOn();
  // What the code is written for: the template says; Digital Mars, as
  // QSpice's own, when it does not.
  const QString compiler = tmpl.compiler().isEmpty()
                               ? QString::fromLatin1(DllTools::kDmcCompiler)
                               : tmpl.compiler();

  context.values.insert(QStringLiteral("TEMPLATE"), tmpl.title());
  context.values.insert(QStringLiteral("COMPILER"), compiler);
  context.values.insert(
      QStringLiteral("DATE"),
      sch::codegen::asctimeText(QDateTime::currentDateTime()));

  const QString text = tmpl.render(context, error);
  if (text.isEmpty()) {
    qWarning().noquote() << caption
                         << "| template not used:" << logdetail::quoted(error);
    QMessageBox::critical(
        this, caption, tr("The template could not be used:\n\n%1").arg(error));
    return;
  }

  // An existing source is replaced only when the user says so -- and
  // kept, as <name>.cpp.bak, replacing any older copy.
  const QString cppPath = info.files.cppPath;
  if (QFileInfo::exists(cppPath)) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, caption,
        tr("%1 already exists.\n\nReplace it? The current file is kept as %2.")
            .arg(QDir::toNativeSeparators(cppPath),
                 QFileInfo(cppPath).fileName() + QStringLiteral(".bak")),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer != QMessageBox::Yes) return;

    const QString bakPath = cppPath + QStringLiteral(".bak");
    QFile::remove(bakPath);
    if (!QFile::copy(cppPath, bakPath)) {
      qWarning().noquote() << caption << "| backup not made |"
                           << logdetail::file(cppPath) << "|"
                           << logdetail::file(bakPath);
      QMessageBox::critical(
          this, caption,
          tr("%1 could not be copied to %2, so it was not replaced.")
              .arg(QDir::toNativeSeparators(cppPath),
                   QDir::toNativeSeparators(bakPath)));
      return;
    }
  }

  if (!sch::codegen::writeFile(cppPath, text, error)) {
    qWarning().noquote() << caption
                         << "| not written:" << logdetail::quoted(error) << "|"
                         << logdetail::file(cppPath);
    QMessageBox::critical(this, caption,
                          tr("%1 could not be written:\n\n%2")
                              .arg(QDir::toNativeSeparators(cppPath), error));
    return;
  }

  qInfo().noquote() << "Create C++ Template: wrote"
                    << QDir::toNativeSeparators(cppPath) << "from"
                    << QDir::toNativeSeparators(tmpl.path());
  ui->statBar->showMessage(tr("%1 written").arg(QFileInfo(cppPath).fileName()),
                           5000);

  // clang-format, before any editor sees it -- and VS Code's format on
  // save set to match, when VS Code is here to read it.
  if (tools.useClangFormat) {
    QString    message;
    const bool formatted = DllTools::formatSource(tools, cppPath, message);
    outputPnl->appendLine(OutputPnl::Console::Compile, message);
    if (formatted) qInfo().noquote() << "Create C++ Template:" << message;
    else qWarning().noquote() << "Create C++ Template:" << message;
    if (!formatted) ui->statBar->showMessage(message, 8000);
  }

  if (!DllTools::vscodePath().isEmpty()) {
    QString settingsError;
    if (!DllTools::setFormatOnSave(tools, QFileInfo(cppPath).absolutePath(),
                                   tools.useClangFormat, settingsError))
      qWarning().noquote() << "Create C++ Template:" << settingsError;
  }

  // Straight into the editor chosen in the dialog, as QSpice opens its
  // own -- unless that was Don't Open.
  const QString editor = dlg.openIn();
  if (editor.isEmpty()) return;

  if (!DllTools::openSource(tools, info.files, editor, error)) {
    qWarning().noquote() << caption << "| written, not opened in" << editor
                         << ":" << logdetail::quoted(error);
    QMessageBox::warning(this, caption,
                         tr("%1 was written, but could not be opened:\n\n%2")
                             .arg(QDir::toNativeSeparators(cppPath), error));
  }
}

void MainWin::openDllSource(const DllBlock::Info &info, const QString &compiler,
                            const QString &caption) {
  const DllTools::Settings settings = DllTools::load();

  QString editor = DllTools::editorFor(settings, compiler);
  if (!DllTools::canOpen(editor, compiler) ||
      !DllTools::available(settings, editor, info.files)) {
    editor = chooseEditor(settings, info, compiler, editor, caption);
    if (editor.isEmpty()) return;
  }

  QString error;
  if (DllTools::openSource(settings, info.files, editor, error)) return;

  qWarning().noquote() << caption + QStringLiteral(":") << error;
  QMessageBox::critical(this, caption, error);
}

QString MainWin::chooseEditor(const DllTools::Settings &settings,
                              const DllBlock::Info     &info,
                              const QString &compiler, const QString &missing,
                              const QString &caption) {
  QMessageBox box(this);
  box.setWindowTitle(caption);
  box.setIcon(QMessageBox::Question);
  box.setText(
      tr("The editor set for %1 code, %2, was not found.")
          .arg(DllTools::isDmc(compiler) ? tr("Digital Mars") : compiler,
               DllTools::editorLabel(missing)));
  box.setInformativeText(
      tr("Open %1 in:").arg(QFileInfo(info.files.cppPath).fileName()));

  QList<QPair<QPushButton *, QString>> offered;
  QPushButton                         *first = nullptr;
  for (const DllTools::Setup &setup : settings.editors) {
    if (!DllTools::canOpen(setup.name, compiler)) continue;
    if (!DllTools::available(settings, setup.name, info.files)) continue;

    QPushButton *button = box.addButton(DllTools::editorLabel(setup.name),
                                        QMessageBox::AcceptRole);
    offered.append({button, setup.name});
    if (first == nullptr) first = button;
  }
  QPushButton *dontOpen =
      box.addButton(tr("Don't Open"), QMessageBox::RejectRole);

  box.setDefaultButton(first != nullptr ? first : dontOpen);
  box.setEscapeButton(dontOpen);
  box.exec();

  for (const QPair<QPushButton *, QString> &choice : offered)
    if (box.clickedButton() == choice.first) return choice.second;
  return QString();
}

// ---------------------------------------------------------------------------
// Preferences > Themes
// ---------------------------------------------------------------------------

void MainWin::onColorPrefs() {
  // Open here already: forward. (Normally unreachable -- the menus are
  // off while it is open.)
  if (colorPrefsDlg != nullptr) {
    colorPrefsDlg->raise();
    colorPrefsDlg->activateWindow();
    return;
  }

  // Open in another instance: that one, so two never edit at once.
  const quintptr owner = AppInstances::findColorPrefsDlgOwner(this);
  if (owner != 0) {
    AppInstances::activate(owner);
    ui->statBar->showMessage(tr("Themes is open in another QSchEdit window."),
                             5000);
    return;
  }

  // Not in the middle of something: a click on the schematic is about to
  // mean "this object's color".
  if (SchView *view = activeView()) {
    if (view->isBusy()) {
      ui->statBar->showMessage(
          tr("Finish what you are doing in the schematic first."), 5000);
      return;
    }
  }

  colorPrefsDlg = new ColorPrefsDlg(&prefs, this);
  colorPrefsDlg->setAttribute(Qt::WA_DeleteOnClose);
  colorPrefsDlg->setPreviewHandler(
      [this](const sch::app::themes::Values &values) { applyTheme(values); });
  connect(colorPrefsDlg, &QDialog::finished, this,
          [this](int result) { leaveColorPrefsMode(result); });

  enterColorPrefsMode();
  colorPrefsDlg->show();
}

bool MainWin::commandAllowedNow(const QAction *act) const {
  if (colorPrefsDlg != nullptr && !allowedDuringColorPrefs(act)) return false;

  // The schematic's own policy (InteractController::allows()): mid-gesture,
  // zoom and Abort only -- Delete, Rotate, Undo, Paste and the rest would
  // act on the items being dragged.
  const SchView *view = activeView();
  if (view != nullptr && !view->allows(commandOf(act))) return false;

  return true;
}

InteractController::Command MainWin::commandOf(const QAction *act) const {
  if (act == ui->actZoomToFit || act == ui->actZoomIn || act == ui->actZoomOut)
    return InteractController::Command::Zoom;

  // Run is Abort while a run is going.
  if (act == ui->actRunSim && simRun != nullptr)
    return InteractController::Command::Abort;

  return InteractController::Command::Other;
}

bool MainWin::allowedDuringColorPrefs(const QAction *act) const {
  if (act == ui->actZoomToFit || act == ui->actZoomIn || act == ui->actZoomOut)
    return true;

  // Abort, while a run is going: the Run command is Abort then.
  return act == ui->actRunSim && simRun != nullptr;
}

void MainWin::holdForColorPrefs(QWidget *widget) {
  if (widget == nullptr) return;

  colorPrefsHeld.append(
      qMakePair(QPointer<QWidget>(widget), widget->isEnabled()));
  widget->setEnabled(false);
}

void MainWin::enterColorPrefsMode() {
  colorPrefsHeld.clear();

  // The menus, whole; the toolbars button by button, so zoom -- and Abort
  // during a run -- stay usable; the panels that edit or insert.
  holdForColorPrefs(menuBar());
  for (QToolBar *toolBar : findChildren<QToolBar *>()) {
    for (QAction *act : toolBar->actions()) {
      if (allowedDuringColorPrefs(act)) continue;
      holdForColorPrefs(toolBar->widgetForAction(act));
    }
  }
  if (symIpDock != nullptr) holdForColorPrefs(symIpDock->widget());
  if (symPropsDock != nullptr) holdForColorPrefs(symPropsDock->widget());

  // A click on the schematic picks the color to edit.
  if (SchView *view = activeView()) {
    view->setColorPickCb([this, view](const QPointF &scenePos) {
      if (colorPrefsDlg == nullptr) return;
      const QString name = ColorPrefsDlg::colorNameAt(view, scenePos);
      if (!name.isEmpty()) colorPrefsDlg->selectColor(name);
    });
  }
}

void MainWin::leaveColorPrefsMode(int result) {
  for (const QPair<QPointer<QWidget>, bool> &held : colorPrefsHeld)
    if (held.first != nullptr) held.first->setEnabled(held.second);
  colorPrefsHeld.clear();

  if (SchView *view = activeView()) view->setColorPickCb({});

  // The dialog is on its way out (deleted on close); nothing below may
  // see it as open.
  const int committed =
      (colorPrefsDlg != nullptr) ? colorPrefsDlg->committedCount() : 0;
  colorPrefsDlg = nullptr;

  // Kept: The other windows read the themes again.
  if (result == QDialog::Accepted && committed > 0) {
    AppInstances::broadcastPrefsChanged(this);
    ui->statBar->showMessage(tr("%n theme setting(s) changed.", "", committed),
                             5000);
  }

  // Another window's Preferences, held while the preview owned the
  // drawing.
  if (prefsReloadDeferred) {
    prefsReloadDeferred = false;
    applyPrefsChanged(false);
  }
}

void MainWin::applyTheme(const sch::app::themes::Values &values) {
  // Remeasured BEFORE the style changes, while each element still
  // reports its old bounds (see SchItemBase::displayChanged()).
  if (SchView *view = activeView()) view->refreshTextDisplay();
  if (symIpPnl != nullptr) symIpPnl->refreshPreview();

  // The theme over the stock style, QSchEdit's own colors on top.
  prefs.applyThemeValues(values);
  RenderStyle style;
  sch::app::themes::applyTo(values, style);
  style.defaultTextSize = prefs.newTextSize();
  prefs.applyOwnColors(style);
  RenderStyle::setCurrent(style);

  // What the drawing can't read from Prefs itself -- see SchView's
  // constructor and this window's.
  SelHiLiteStyle::color      = prefs.selHiLiteColor();
  SelHiLiteStyle::markColor  = prefs.partMarkColor();
  SelHiLiteStyle::flashColor = prefs.selFlashColor();
  SchItemBase::setShowResistorOrient(prefs.showResistorOrient());
  SchItemBase::setDoNotStuffColor(prefs.doNotStuffColor());
  SchItemBase::setJumperWidthPx(prefs.jumperWidthPx());
  SchItemJunction::setRadiusLineWidths(prefs.junctionLineWidths());

  updtDrawIcons(); // the shapes' and comment's colors

  if (SchView *view = activeView()) {
    // The canvas color is the view's brush, set when it was made.
    view->setBackgroundBrush(RenderStyle::current().background);
    if (view->scene() != nullptr) view->scene()->update();
    view->viewport()->update();
  }
  if (symIpPnl != nullptr) symIpPnl->refreshPreview();
}

void MainWin::applyUserSymbolDirs() {
  const QString dirs = prefs.userSymbolDirectoriesText();
  const QString name = QStringLiteral("UserSymbolDirectories");
  if (dirs == sch::link::prefs::valueText(name)) return;

  sch::link::prefs::useValue(name, dirs);
  const QStringList problems =
      SymFolders::loadUser(sch::link::prefs::userSymbolDirectories());
  for (const QString &problem : problems) qWarning().noquote() << problem;
  if (symIpPnl != nullptr) symIpPnl->reload();
}

void MainWin::onDllTools() {
  // The current project: the active schematic's folder, once saved.
  QString projectDir;
  if (SchView *view = activeView();
      view != nullptr && !view->filePath().isEmpty())
    projectDir = QFileInfo(view->filePath()).absolutePath();

  DllToolsDlg dlg(DllTools::load(), projectDir, this);
  if (dlg.exec() != QDialog::Accepted) return;

  QString error;
  if (DllTools::saveUse(dlg.chosen(), error)) return;

  qWarning().noquote() << "Compilers and Editors:" << error;
  QMessageBox::critical(this, tr("Compilers and Editors"), error);
}

QList<ShortcutsDlg::Command> MainWin::contextMenuCommands() const {
  // Commands on no menu of the menu bar, only on a right-click menu,
  // are listed so their shortcuts can still be seen and changed.
  QList<ShortcutsDlg::Command> commands;

  const QList<QAction *> onCompMenu =
      orientActs() + QList<QAction *>{ui->actDoNotStuff, ui->actStuffJumper};
  for (QAction *act :
       onCompMenu +
           QList<QAction *>{ui->actSymOverlapPins, ui->actSymCopyToClipboard}) {
    ShortcutsDlg::Command command;
    command.action = act;
    command.id     = act->objectName();
    command.menu   = onCompMenu.contains(act) ? tr("Right-Click Menu")
                                              : tr("Symbol Right-Click Menu");
    command.text   = act->text().remove(QLatin1Char('&'));
    // One command under both of the menu's names: Disable Block is what a
    // hierarchical or DLL block calls it (Robert, 2026-12-25).
    if (act == ui->actDoNotStuff)
      command.text = tr("Do Not Stuff/Disable Block");
    if (act == ui->actStuffJumper)
      command.note = tr("For one selected two-pin component.");
    commands.append(command);
  }

  return commands;
}

void MainWin::fillShortcutKeys(QList<ShortcutsDlg::Command> &commands) const {
  using Set = ShortcutsDlg::Set;
  for (ShortcutsDlg::Command &command : commands) {
    if (command.action == nullptr) continue; // read-only rows

    command.available = {!symOnlyActs.contains(command.action),
                         !schOnlyActs.contains(command.action)};

    for (const Set set : {Set::Schematic, Set::Symbol}) {
      const Prefs::ShortcutSet prefsSet = (set == Set::Symbol)
                                              ? Prefs::ShortcutSet::Symbol
                                              : Prefs::ShortcutSet::Schematic;
      command.defaultKeys[set] = defaultShortcutsOf(prefsSet).value(command.id);
      command.keys[set]        = prefs.hasShortcutOverride(prefsSet, command.id)
                                     ? prefs.shortcutOverride(prefsSet, command.id)
                                     : command.defaultKeys[set];
    }
  }
}

void MainWin::onKeyboardShortcuts() { openShortcutsDlg(nullptr); }

QList<ShortcutsDlg::Command> MainWin::shortcutCommands() const {
  // The menu commands, then the right-click menus' own, each once.  A
  // command on both (Allow Overlapping Pins) is listed with its menu.
  QList<ShortcutsDlg::Command> commands = ShortcutsDlg::collect(menuBar());
  QSet<QString>                listed;
  for (const ShortcutsDlg::Command &command : commands)
    listed.insert(command.id);
  for (const ShortcutsDlg::Command &command : contextMenuCommands())
    if (!listed.contains(command.id)) commands.append(command);
  fillShortcutKeys(commands);

  // The component hotkeys, then, read-only, the view's own keys and the
  // text editor's, so the list covers the whole keyboard.
  commands += builtInCommands();
  commands += ShortcutsDlg::fixedCommands();
  return commands;
}

void MainWin::onKeyboardCheatsheet() {
  // One file, overwritten each time, so only one is ever left in %TEMP%.
  const QString path =
      QDir::temp().filePath(QStringLiteral("%1_Keyboard_Cheatsheet.html")
                                .arg(QLatin1String(Version::kProgramName)));

  const QString title = tr("%1 %2 Keyboard Cheatsheet")
                            .arg(QLatin1String(Version::kProgramName),
                                 QString::fromStdString(Version::versionStr()));
  const QByteArray html =
      ShortcutsDlg::cheatsheetHtml(shortcutCommands(), title).toUtf8();

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
      file.write(html) != html.size()) {
    qWarning().noquote() << "Keyboard Cheatsheet: cannot write"
                         << QDir::toNativeSeparators(path) << "|"
                         << file.errorString();
    QMessageBox::warning(this, tr("Keyboard Cheatsheet"),
                         tr("The cheatsheet could not be written:\n\n%1")
                             .arg(QDir::toNativeSeparators(path)));
    return;
  }
  file.close();

  if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
    QMessageBox::warning(this, tr("Keyboard Cheatsheet"),
                         tr("No browser opened the cheatsheet:\n\n%1")
                             .arg(QDir::toNativeSeparators(path)));
}

QString MainWin::reportOptionConflicts(
    const QList<sch::link::directives::Option> &options) {
  namespace directives                        = sch::link::directives;
  const QList<directives::Conflict> conflicts = directives::conflicts(options);
  if (conflicts.isEmpty()) return QString();

  for (const directives::Conflict &conflict : conflicts)
    outputPnl->appendLine(OutputPnl::Console::Messages,
                          directives::conflictLine(conflict));
  return directives::conflictSummary();
}

void MainWin::onOpenPrefsFolder() {
  // Missing only when it could not be made at startup, which was
  // reported then (reportSettingsProblem()).
  const QString folder = sch::app::settings::folder();
  if (!QFileInfo(folder).isDir()) {
    QString message = tr("The preferences folder does not exist:\n\n%1")
                          .arg(QDir::toNativeSeparators(folder));
    const QString problem = sch::app::settings::folderProblem();
    if (!problem.isEmpty()) message += QStringLiteral("\n\n") + problem + '.';
    QMessageBox::information(this, tr("Open Preferences Folder"), message);
    return;
  }

  QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

void MainWin::openShortcutsDlg(QWidget *over) {
  // Open here already: Forward.  Not from Preferences, which is modal
  // and so blocks it.
  if (shortcutsDlg != nullptr) {
    if (over != nullptr) {
      QMessageBox::information(
          over, tr("Keyboard Shortcuts"),
          tr("Keyboard Shortcuts is already open in this window. Close "
             "Preferences to use it."));
      return;
    }
    shortcutsDlg->raise();
    shortcutsDlg->activateWindow();
    return;
  }

  // Open in another instance: that one, so two never edit at once.
  const quintptr owner = AppInstances::findShortcutsDlgOwner(this);
  if (owner != 0) {
    AppInstances::activate(owner);
    if (over != nullptr)
      QMessageBox::information(
          over, tr("Keyboard Shortcuts"),
          tr("Keyboard Shortcuts is open in another window."));
    else
      ui->statBar->showMessage(
          tr("Keyboard Shortcuts is open in another window."), 5000);
    return;
  }

  // The letters that open a menu with Alt: Alt+<letter> warned about.
  QString mnemonics;
  for (QAction *top : menuBar()->actions()) {
    const QString   text = top->text();
    const qsizetype amp  = text.indexOf(QLatin1Char('&'));
    if (amp >= 0 && amp + 1 < text.size() &&
        text.at(amp + 1) != QLatin1Char('&'))
      mnemonics += text.at(amp + 1).toUpper();
  }

  const QList<ShortcutsDlg::Command> commands = shortcutCommands();

  // Modeless, so this window still answers the other instances.  Both
  // sets are shown, and this window's document's is edited first.
  const ShortcutsDlg::Set startSet =
      (shortcutSet() == Prefs::ShortcutSet::Symbol) ? ShortcutsDlg::Symbol
                                                    : ShortcutsDlg::Schematic;
  shortcutsDlg = new ShortcutsDlg(commands, mnemonics, startSet,
                                  over != nullptr ? over : this);
  shortcutsDlg->setApplyHandler(
      [this](const QList<ShortcutsDlg::Command> &changed, bool allReset) {
        applyShortcutChanges(changed, allReset);
      });
  if (over != nullptr) {
    shortcutsDlg->exec();
    return;
  }
  shortcutsDlg->show();
}

void MainWin::applyShortcutChanges(const QList<ShortcutsDlg::Command> &commands,
                                   bool allReset) {
  // Each set is stored as overrides of its defaults (only what differs)
  // and put into effect here for the set this window's document uses.
  using Set = ShortcutsDlg::Set;
  for (const Set set : {Set::Schematic, Set::Symbol}) {
    QMap<QString, QList<QKeySequence>> overrides;
    for (const ShortcutsDlg::Command &command : commands) {
      if (command.action == nullptr) continue; // read-only rows
      if (command.id.startsWith(QLatin1String(kBuiltInIdPrefix))) continue;
      if (command.keys[set] != command.defaultKeys[set])
        overrides.insert(command.id, command.keys[set]);
    }
    prefs.saveShortcutOverrides((set == Set::Symbol)
                                    ? Prefs::ShortcutSet::Symbol
                                    : Prefs::ShortcutSet::Schematic,
                                overrides);
  }

  // The component hotkeys that differ from their defaults, by file
  // name.  Those of files not loaded now are kept, unless Reset All was
  // used.
  QMap<QString, QList<QKeySequence>> hotkeys;
  if (!allReset) {
    const QMap<QString, QList<QKeySequence>> &stored = prefs.componentHotkeys();
    for (QMap<QString, QList<QKeySequence>>::const_iterator it =
             stored.constBegin();
         it != stored.constEnd(); ++it)
      if (SchBuiltIns::groupNamed(QFileInfo(it.key()).completeBaseName()) ==
          nullptr)
        hotkeys.insert(it.key(), it.value());
  }
  const qsizetype prefixLen =
      static_cast<qsizetype>(std::strlen(kBuiltInIdPrefix));
  for (const ShortcutsDlg::Command &command : commands) {
    if (!command.id.startsWith(QLatin1String(kBuiltInIdPrefix))) continue;
    if (command.keys[Set::Schematic] != command.defaultKeys[Set::Schematic])
      hotkeys.insert(command.id.mid(prefixLen), command.keys[Set::Schematic]);
  }
  prefs.saveComponentHotkeys(hotkeys);

  applyShortcutSet();
  applyBuiltInKeys();
  showRunState(simRun != nullptr);
  updtGroundLabel();

  // And in every other instance.
  AppInstances::broadcastShortcutsChanged(this);
}

void MainWin::reapplyShortcuts() {
  applyShortcutSet();
  applyBuiltInKeys();
  showRunState(simRun != nullptr);
  updtGroundLabel();
}

void MainWin::updtGroundLabel() {
  QAction *act = ui->actPlaceGnd;

  // The text after a tab is what a menu shows in the shortcut column.
  const QString             base = act->text().section(QLatin1Char('\t'), 0, 0);
  const SchBuiltIns::Group *ground =
      SchBuiltIns::groupNamed(QStringLiteral("G"));
  const QString groundKey =
      (ground == nullptr || ground->keys.isEmpty())
          ? QString()
          : ground->keys.first().toString(QKeySequence::NativeText);
  const bool showKey = act->shortcuts().isEmpty() && !groundKey.isEmpty();

  act->setText(showKey ? base + QLatin1Char('\t') + groundKey : base);

  // A tooltip of its own: Qt's default is made from the text, tab and
  // all. The key is shown as the Run button's is.
  QString tip = base;
  tip.remove(QLatin1Char('&'));
  if (showKey) tip += QStringLiteral(" (%1)").arg(groundKey);
  act->setToolTip(tip);
}

void MainWin::showDllUnimplemented(const QString &feature,
                                   const QString &menuName) {
  QMessageBox::information(this, tr("Not Implemented"),
                           tr("%1 is not implemented yet.\n\nUntil it is, "
                              "QSpice can create these files: "
                              "open this schematic in QSpice, right-click the "
                              "DLL block, and use its "
                              "\"%2\" menu.")
                               .arg(feature, menuName));
}

bool MainWin::compileDll(const DllBlock::Info &info, bool clearFirst) {
  const QString caption = tr("Compile");

  // A simulation has the DLL loaded: the linker could not replace it.
  if (simRun != nullptr) {
    QMessageBox::warning(
        this, caption,
        tr("A simulation is running, and has %1.dll loaded. Abort "
           "it, or let it finish, before compiling.")
            .arg(info.dllName));
    return false;
  }

  const DllTools::Settings settings = DllTools::load();

  ui->actViewOutput->setChecked(true);
  if (clearFirst) outputPnl->clear(OutputPnl::Console::Compile);
  outputPnl->showConsole(OutputPnl::Console::Compile);

  const DllTools::Output output = [this](const QString &text, bool ownLine) {
    if (ownLine) {
      outputPnl->appendLine(OutputPnl::Console::Compile, text);
      return;
    }
    outputPnl->append(OutputPnl::Console::Compile, text);
  };

  // The compiler the source's mark names -- or, with none, the one for
  // unmarked files.
  QString compiler;
  QString message;
  if (!DllTools::compilerFor(settings, info.files, compiler, message)) {
    outputPnl->appendLine(OutputPnl::Console::Compile, message);
    qWarning().noquote() << "Compile:" << message;
    QMessageBox::critical(this, caption, message);
    return false;
  }

  const DllTools::Result result =
      DllTools::compile(this, settings, info.files, compiler, output, message);

  outputPnl->appendLine(OutputPnl::Console::Compile, QString());
  outputPnl->appendLine(OutputPnl::Console::Compile, message);

  if (result == DllTools::Result::Built) {
    ui->statBar->showMessage(message, 5000);
    return true;
  }

  qWarning().noquote() << "Compile:" << message;

  if (result == DllTools::Result::Failed)
    QMessageBox::critical(
        this, caption,
        message + tr("\n\nThe compiler's messages are in the Output "
                     "pane's Compile tab."));
  return false;
}

QStringList MainWin::incompletePorts(const QList<QGraphicsItem *> &comps,
                                     const QString &docPath) const {
  QStringList lines;
  for (QGraphicsItem *comp : comps) {
    const SchItemBase *base = dynamic_cast<const SchItemBase *>(comp);
    if (base == nullptr || dynamic_cast<const SchItemComp *>(comp) == nullptr)
      continue;

    QString designator;
    for (QGraphicsItem *child : comp->childItems()) {
      const SchItemPin *pin = dynamic_cast<const SchItemPin *>(child);
      if (pin == nullptr) continue;
      const QString problem = pin->portProblem();
      if (problem.isEmpty()) continue;

      if (designator.isEmpty())
        designator = DllBlock::info(base->node(), docPath).designator;
      lines.append(
          tr("%1, pin \"%2\": %3").arg(designator, pin->pinLabel(), problem));
    }
  }
  return lines;
}

bool MainWin::confirmPorts(const QString &caption, const QStringList &lines,
                           const QString &goLabel) {
  if (lines.isEmpty()) return true;

  QMessageBox box(QMessageBox::Warning, caption,
                  tr("These DLL ports have incomplete port types:"),
                  QMessageBox::NoButton, this);
  box.setInformativeText(lines.join(QLatin1Char('\n')));
  QPushButton *goBtn     = box.addButton(goLabel, QMessageBox::AcceptRole);
  QPushButton *cancelBtn = box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(cancelBtn);
  box.exec();
  return box.clickedButton() == goBtn;
}

bool MainWin::checkDllsBeforeRun(SchView *view) {
  if (view == nullptr || view->docType() != SchView::DocType::Sch) return true;

  const DllTools::Settings settings = DllTools::load();
  if (!settings.checkBeforeRun) return true;

  const NetlistDeps::Graph graph = NetlistDeps::scan(
      this, view->tree(), view->filePath(), netlistTempPrefix());

  const QList<DllBlock::Info> stale = DllBlock::staleIn(graph);
  if (stale.isEmpty()) return true;

  QStringList lines;
  for (const DllBlock::Info &info : stale) {
    lines.append(info.state == DllBlock::State::NotBuilt
                     ? tr("%1  (not built yet)")
                           .arg(QDir::toNativeSeparators(info.files.dllPath))
                     : tr("%1  (older than its .cpp)")
                           .arg(QDir::toNativeSeparators(info.files.dllPath)));
  }

  QMessageBox box(QMessageBox::Warning, tr("Run Simulation"),
                  tr("These DLLs are not up to date with their C++ source:"),
                  QMessageBox::NoButton, this);
  box.setInformativeText(lines.join(QLatin1Char('\n')));

  QPushButton *compileBtn =
      box.addButton(tr("Compile First"), QMessageBox::AcceptRole);
  QPushButton *runBtn =
      box.addButton(tr("Run Anyway"), QMessageBox::ActionRole);
  box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(compileBtn);

  box.exec();

  if (box.clickedButton() == runBtn) return true;
  if (box.clickedButton() != compileBtn) return false; // Cancel, or closed

  // Each in turn, the first clearing the console; stopping at the first
  // that fails -- the run would only fail on it too.
  for (qsizetype i = 0; i < stale.size(); ++i)
    if (!compileDll(stale.at(i), i == 0)) return false;

  return true;
}

void MainWin::copyDllPortDefs(SchItemBase *comp, SchView *view) {
  const QString caption = tr("Copy Port Definitions");

  const QString quxExe = sch::link::install::quxExePath();
  if (quxExe.isEmpty()) {
    QMessageBox::critical(
        this, caption,
        tr("QUX.exe was not found, so the port definitions cannot be "
           "made."));
    return;
  }

  // QUX reads the sheet as it is on screen -- see contentForQux().
  QByteArray content;
  if (!contentForQux(view, caption, content)) return;

  const DllBlock::Info info = DllBlock::info(comp->node(), view->filePath());

  QString text;
  QString error;

  QGuiApplication::setOverrideCursor(Qt::WaitCursor);
  const bool ok = DllBlock::portDefinitions(
      quxExe, view->filePath(), view->property(kBaseTabLblProp).toString(),
      content, netlistTempPrefix(), info.designator, text, error);
  QGuiApplication::restoreOverrideCursor();

  if (!ok) {
    qWarning().noquote() << "Copy port definitions:" << error;
    QMessageBox::critical(this, caption, error);
    return;
  }

  QGuiApplication::clipboard()->setText(text);
  DllBlock::showCopied(this, text);
}

void MainWin::onElementContextMenu(const QPoint &globalPos) {
  // What you can DO to an element, rather than what you can add to the
  // schematic -- right-clicking a component and being offered "Add
  // Wire" was never useful.
  //
  // Not specialized per element type yet: every element supports these.
  // Type-specific entries (line style, fill, font) arrive with the
  // property model, and text already has its own orientation menu,
  // which is handled before this is reached.
  SchView *currView = activeView();

  // A COMPONENT gets its own menu -- see showSymbolMenu().
  if (currView != nullptr && currView->scene() != nullptr) {
    const QList<QGraphicsItem *> sel = currView->scene()->selectedItems();

    if (sel.size() == 1)
      if (SchItemComp *comp = dynamic_cast<SchItemComp *>(sel.first())) {
        showSymbolMenu(globalPos, comp, currView);
        return;
      }
  }

  QMenu menu(this);

  // A single wire or bus leads with Highlight Net, as a net label does.
  SchItemWire *wire = nullptr;
  if (currView != nullptr && currView->scene() != nullptr) {
    const QList<QGraphicsItem *> sel = currView->scene()->selectedItems();
    if (sel.size() == 1) wire = dynamic_cast<SchItemWire *>(sel.first());
  }

  if (wire != nullptr) {
    QAction *hiliteAct =
        menu.addAction(QIcon::fromTheme(QStringLiteral("edit-select-all")),
                       tr("&Highlight Net"));
    hiliteAct->setCheckable(true);
    hiliteAct->setChecked(currView->isNetHighlighted(wire));
    connect(hiliteAct, &QAction::triggered, this,
            [currView, wire](bool checked) {
              currView->highlightNet(wire, checked);
            });
    menu.addSeparator();
  }

  menu.addAction(ui->actCut);
  menu.addAction(ui->actCopy);
  menu.addAction(ui->actDelete);
  menu.addSeparator();

  menu.addAction(ui->actRotateCcw);
  menu.addAction(ui->actRotateCw);
  menu.addAction(ui->actMirrorX);

  // The property entries -- line width and style, line, fill and text
  // color, font size -- for whichever selected elements HAVE each:
  // a selection mixing a wire and a box offers the line entries and
  // applies them to the box alone. See PropMenu.
  QList<SchItemBase *> subjects;
  if (currView != nullptr && currView->scene() != nullptr)
    for (QGraphicsItem *item : currView->scene()->selectedItems())
      if (SchItemBase *schItem = dynamic_cast<SchItemBase *>(item))
        subjects.append(schItem);

  PropMenu::Target target;
  target.parent    = this;
  target.undoStack = (currView != nullptr) ? currView->undoStack() : nullptr;

  PropMenu props(subjects, target);

  menu.addSeparator();
  props.addLineStyle(menu);
  props.addLineColors(menu, QIcon(), QIcon());
  props.addTextColor(menu, toolicons::textColorIcon());
  props.addFontSize(menu, toolicons::fontSizeIcon());

  // A symbol's graphics: QSpice's last two entries. Hierarchical Block
  // is a box's own setting, offered only when the selection has one --
  // QSpice spells it "Hierarchal" (Robert, 2026-11-19).
  if (currView != nullptr && currView->docType() == SchView::DocType::Sym) {
    menu.addSeparator();

    // Associated Pin: one graphic at a time (Robert, 2026-11-19), and not
    // a text -- QSpice offers it on neither.
    SchItemBase *graphic =
        (subjects.size() == 1 && currView->scene()->selectedItems().size() == 1)
            ? subjects.first()
            : nullptr;
    const NodePtr graphicNode =
        (graphic != nullptr) ? graphic->node() : NodePtr();
    if (graphicNode != nullptr && graphicNode->getEnumID() != QPI::TEXT &&
        SymPinRefs::pinNdxOf(graphicNode) != nullptr)
      menu.addAction(tr("Associated &Pin..."), this,
                     [this, currView, graphic, graphicNode]() {
                       onAssocPin(currView, graphic, graphicNode);
                     });

    QList<SchItemRect *> rects;
    for (SchItemBase *subject : subjects)
      if (SchItemRect *rect = dynamic_cast<SchItemRect *>(subject))
        if (rect->node() != nullptr) rects.append(rect);

    if (!rects.isEmpty()) {
      // Checked when every one is a block; choosing it makes them all
      // the other way.
      bool allBlocks = true;
      for (const SchItemRect *rect : rects)
        if (!rect->isHierarchicalBlock()) allBlocks = false;

      QAction *hierAct = menu.addAction(tr("&Hierarchical Block"));
      hierAct->setCheckable(true);
      hierAct->setChecked(allBlocks);
      connect(
          hierAct, &QAction::triggered, this, [currView, rects, allBlocks]() {
            currView->undoStack()->push(new SymHierBlockCmd(rects, !allBlocks));
          });
    }
  }

  menu.exec(globalPos);
}

void MainWin::onAssocPin(SchView *view, QGraphicsItem *graphic,
                         const NodePtr &record) {
  int chosen = -1;
  if (!SymPinAssocDlg::chooseFor(this, record, chosen)) return;

  view->undoStack()->push(new SymPinNdxCmd(record, graphic, chosen));
}

void MainWin::onAnnotTool() {
  SchView *currView = activeView();
  if (currView == nullptr) return;

  // One slot for all of them: which tool to arm comes from the action,
  // so adding a shape is a table entry rather than another handler.
  QAction *act = qobject_cast<QAction *>(sender());
  if (act == nullptr) return;

  static const QHash<QString, SchTool> kTools = {
      {QStringLiteral("actAnnotLine"), SchTool::Line},
      {QStringLiteral("actAnnotBox"), SchTool::Box},
      {QStringLiteral("actAnnotEllipse"), SchTool::Ellipse},
      {QStringLiteral("actAnnotCoil"), SchTool::Coil},
      {QStringLiteral("actAnnotZigZag"), SchTool::Zigzag},
      {QStringLiteral("actAnnotArc"), SchTool::Arc3P},
      {QStringLiteral("actAnnotArc4P"), SchTool::Arc4P},
      {QStringLiteral("actAnnotTriangle"), SchTool::Triangle},

      // Text drops. The comment and the SPICE directive are the same
      // operation on the same record type, differing only by a flag,
      // which is why they share this table and this slot even though
      // QSpice lists them on different menus.
      {QStringLiteral("actAnnotCmnt"), SchTool::Comment},
      {QStringLiteral("actPlaceTxt"), SchTool::Text},

      // Fixed-size taps, dropped one per click.
      {QStringLiteral("actPlaceBusTap"), SchTool::BusTap},
  };

  const SchTool tool = kTools.value(act->objectName(), SchTool::None);
  if (tool == SchTool::None) return;

  currView->setTool(tool);
}

void MainWin::onAddWire() {
  if (SchView *currView = activeView()) currView->setTool(SchTool::Wire);
}

namespace {

// The most of the clipboard text the paste error shows.
constexpr qsizetype kPasteShownChars = 2000;

// Paste's error for text it cannot paste: what went wrong, if the text
// was records, and the text itself -- or its start, if it is long -- in a
// box of its own (ErrorDlg).
void showPasteProblem(QWidget *parent, const SchClpbrd::ClipContent &content,
                      const std::function<void()> &report) {
  errordlg::Message message;
  message.title = QObject::tr("Paste");
  message.text =
      content.problem.isEmpty()
          ? QObject::tr("The clipboard holds text that QSchEdit cannot paste: "
                        "It is not QSpice schematic or symbol records.")
          : QObject::tr("The clipboard holds QSpice records that could not be "
                        "read.\n\n%1")
                .arg(content.problem);
  message.detailsIntro =
      (content.text.size() > kPasteShownChars)
          ? QObject::tr("The first %L1 of its %L2 characters:")
                .arg(kPasteShownChars)
                .arg(content.text.size())
          : QObject::tr("The clipboard text:");
  message.details =
      (content.text.size() > kPasteShownChars)
          ? content.text.left(kPasteShownChars) + QChar(0x2026) // …
          : content.text;
  message.kept   = QObject::tr("the clipboard");
  message.report = report;
  message.helpId = QStringLiteral("file.parse");
  errordlg::show(parent, message);
}

} // namespace

void MainWin::onPaste() {
  SchView *currView = activeView();
  if (currView == nullptr) return;

  if (currView->textEditPaste()) return;

  const SchClpbrd::ClipContent content = SchClpbrd::readClipboard();
  switch (content.kind) {
  case SchClpbrd::ClipContent::Kind::Nothing:
    return;
  case SchClpbrd::ClipContent::Kind::Image:
    // Files copied in File Explorer: As if dropped, pictures and model
    // text alike.
    if (!content.files.isEmpty()) {
      dropContent(currView, content.files, tr("Paste"));
      return;
    }
    pasteImage(currView, content);
    return;
  case SchClpbrd::ClipContent::Kind::Unreadable:
    // SPICE model text: Autogenerate Symbol asks.
    if (ModelText::isModelText(content.text)) {
      autogenerateSymbol(currView, content.text, QString());
      return;
    }

    qWarning().noquote() << "Paste: records not read:" << content.problem << "|"
                         << logdetail::clipboard();
    logdetail::keepClipboardCopy();

    // A Debug build shows everything about the clipboard instead.
    if (Version::kIsDebugBuild) ClipInspectDlg::show(this, content);
    else showPasteProblem(this, content, reportAction(QString(), false));
    return;
  case SchClpbrd::ClipContent::Kind::Records:
    break;
  }

  const ItemTree &tree = content.tree;
  if (tree.empty()) return;

  // Pictures among the records: SVG pictures' PNGs redrawn to their size,
  // and BMPs -- QSpice's pasted pictures -- and TIFFs converted to PNG if
  // [Files] ConvertToPng says so.
  notePictureFixes(SchItemRect::fixPictures(tree.root(), prefs.convertToPng()));

  // A whole symbol -- Copy Symbol to Clipboard, QSpice's or QSchEdit's.
  // A schematic takes it as a part: wrapped in a component, as the
  // Symbol & IP Browser does with a symbol file, and pasted like any
  // other.  A symbol takes it whole if new and untouched; any other is
  // offered it as a new symbol of its own.
  const bool    isSym  = (currView->docType() == SchView::DocType::Sym);
  NodePtr       symbol = SchClpbrd::wholeSymbol(tree);

  // In a symbol, a single part copied from a schematic counts as its
  // symbol: The part's position and orientation are the schematic's.
  if (symbol == nullptr && isSym) symbol = SchClpbrd::componentSymbol(tree);

  if (symbol != nullptr) {
    // A symbol window that is new and untouched simply takes it; any
    // other would lose what it holds, so it is offered as a new symbol.
    if (isSym) {
      const bool untouched = currView->filePath().isEmpty() &&
                             currView->undoStack()->isClean() &&
                             currView->undoStack()->count() == 0;
      if (untouched) pasteSymbolInto(currView, symbol);
      else offerAsNewSymbol(symbol);
      return;
    }

    // Cloned into the component rather than moved: the node belongs to
    // the clipboard's tree.  The component's position is the placement
    // gesture's to set.
    NodePtr compNode = TreeNode::make(ItemCmp::makePtr());
    compNode->addLast(SchClpbrd::cloneSubtree(symbol));
    symbol->detach();
    tree.root()->addLast(compNode);
  }

  // What may not go into this kind of document is left out, and the
  // user told -- a dialog, not a status note, which is easily missed.
  const QList<sch::core::recordrules::Omitted> omitted =
      sch::core::recordrules::dropForbidden(
          tree.root(), isSym ? sch::core::recordrules::Dest::Symbol
                             : sch::core::recordrules::Dest::Schematic);
  if (!omitted.isEmpty()) {
    sch::core::recordrules::log(QStringLiteral("the clipboard"), omitted);
    SchOmittedDlg::warn(
        this, tr("Paste"),
        isSym ? tr("The clipboard holds records a symbol may not contain. "
                   "They were not pasted:")
              : tr("The clipboard holds records a schematic may not "
                   "contain where they are. They were not pasted:"),
        omitted, QString());
  }

  // Built but not committed: the view takes them, shows them following
  // the cursor, and only puts them into the document when the user
  // clicks. Nothing reaches the undo stack until then, so a paste that
  // is abandoned leaves no trace.
  const QList<QGraphicsItem *> newItems =
      SchTreeBuilder::buildTopLevelItems(tree);
  if (newItems.isEmpty()) return;

  // Designators free in this document are kept; only those that clash are
  // renumbered, as for a snippet dropped from the browser.
  currView->beginPlacement(newItems, /*keepFreeRefDes=*/true);
}

void MainWin::updtActsForCurrTab() {
  // RECONSTRUCTED -- see the note at the top of onTglShowGrid().
  SchView   *currView = activeView();
  const bool hasDoc   = (currView != nullptr);

  // What only one kind of document has is hidden in the other -- menus,
  // toolbars and, an action hidden being one that cannot fire, shortcuts.
  const bool isSym = hasDoc && currView->docType() == SchView::DocType::Sym;
  for (QAction *act : schOnlyActs) act->setVisible(!isSym);
  for (QAction *act : symOnlyActs) act->setVisible(isSym);
  if (isSym) ui->actViewOutput->setChecked(false);

  // Add Text places a SPICE directive on a schematic, but a symbol's text
  // is an attribute, not a directive (Robert, 2026-11-20).
  ui->actPlaceTxt->setText(isSym ? tr("Add &Text")
                                 : tr("Add &Text (SPICE Directive)"));
  ui->actPlaceTxt->setStatusTip(isSym ? tr("Add a text to the symbol")
                                      : tr("Add a SPICE directive text block"));

  // The keys this kind of document uses, and its panels.
  applyShortcutSet();
  applySymBrowserBar();
  applyCompBar();

  ui->actZoomToFit->setEnabled(hasDoc);
  ui->actAddWire->setEnabled(hasDoc);
  ui->actRotateCcw->setEnabled(hasDoc);
  ui->actRotateCw->setEnabled(hasDoc);
  ui->actMirrorX->setEnabled(hasDoc);
  ui->actDelete->setEnabled(hasDoc);
  ui->actZoomIn->setEnabled(hasDoc);
  ui->actZoomOut->setEnabled(hasDoc);
  ui->actSaveAs->setEnabled(hasDoc);
  ui->actShowGrid->setEnabled(hasDoc);

  // Save, Print and the rest: by what the document holds.
  updtContentActs();
}

void MainWin::applySymBrowserBar() {
  const bool barred =
      (docView != nullptr && docView->docType() == SchView::DocType::Sym);
  if (barred == symBrowserBarred || symIpDock == nullptr) return;
  symBrowserBarred = barred;

  // The dock alone, with its own toggle quiet: the View menu's entry --
  // the user's setting, and what is saved -- is left as it is, and the
  // handler that puts back a dock Qt hid is not woken.
  const QSignalBlocker quiet(symIpDock->toggleViewAction());
  symIpDock->setVisible(!barred && ui->actViewSymIpBrwsr->isChecked());

  // Nor offered on the toolbars' right-click menu, which lists every
  // dock's own toggle: Choosing it there would show the dock directly,
  // past the barring above (Robert, 2026-12-24).
  symIpDock->toggleViewAction()->setVisible(!barred);
}

void MainWin::applyCompBar() {
  const bool barred =
      (docView != nullptr && docView->docType() == SchView::DocType::Sym);
  if (compTbar == nullptr || barred == compBarred) return;
  compBarred = barred;

  // Nor offered on the toolbars' right-click menu while it cannot show.
  // The Arrange toolbar likewise: A symbol has no components.
  compTbar->toggleViewAction()->setVisible(!barred);
  ui->arrangeTbar->toggleViewAction()->setVisible(!barred);

  // isHidden(), not isVisible(): before the window is first shown,
  // nothing is visible.
  if (barred) {
    compBarShown    = !compTbar->isHidden();
    arrangeBarShown = !ui->arrangeTbar->isHidden();
    compTbar->setVisible(false);
    ui->arrangeTbar->setVisible(false);
    return;
  }
  compTbar->setVisible(compBarShown);
  ui->arrangeTbar->setVisible(arrangeBarShown);
}

void MainWin::updtContentActs() {
  SchView *currView = activeView();

  // Save: only once the document has CHANGED -- a saved one since its
  // file, an untitled one since it was opened. Unchanged, there is
  // nothing to write back; Save As is always there instead.
  const bool canSave = (currView != nullptr) &&
                       (currView->undoStack() != nullptr) &&
                       !currView->undoStack()->isClean();
  ui->actSave->setEnabled(canSave);

  // Anything to print, export, copy or find: one ELEMENT will do. The
  // scene's other items -- handles, the rubber band, markers -- are not
  // elements, and a child item is part of one.
  bool hasContent = false;
  if (currView != nullptr && currView->scene() != nullptr) {
    for (QGraphicsItem *item : currView->scene()->items()) {
      if (item->parentItem() != nullptr) continue;
      if (dynamic_cast<SchItemBase *>(item) == nullptr) continue;
      hasContent = true;
      break;
    }
  }

  ui->actPrint->setEnabled(hasContent);
  ui->actExportSvg->setEnabled(hasContent);
  ui->actCopyBitmap->setEnabled(hasContent);

  // The BOM and Renumber References: components to work on. The BOM's
  // command stays on while its window is open, so its key still switches
  // to it after the last part is deleted.
  const bool hasParts = hasComponents();
  const bool bomShown = (bomWin != nullptr) && bomWin->isVisible();
  ui->actInteractiveBom->setEnabled(hasParts || bomShown);
  ui->actRenumberRefs->setEnabled(hasParts);
}

bool MainWin::hasComponents() const {
  SchView *currView = activeView();
  if (currView == nullptr || currView->scene() == nullptr) return false;
  if (currView->docType() != SchView::DocType::Sch) return false;

  const NodePtr root = currView->tree().root();
  if (root == nullptr) return false;

  // A component floating under the cursor, not yet placed, is not one of
  // the document's.
  for (QGraphicsItem *item : currView->scene()->items()) {
    if (item->parentItem() != nullptr) continue;
    SchItemComp *comp = dynamic_cast<SchItemComp *>(item);
    if (comp != nullptr && comp->node() != nullptr &&
        comp->node()->parent() == root)
      return true;
  }
  return false;
}

void MainWin::onInteractiveBom() {
  if (docView == nullptr || docView->docType() != SchView::DocType::Sch) return;

  if (bomWin == nullptr) {
    BomWin::Hooks hooks;
    hooks.showOwner = [this]() {
      if (isMinimized()) showNormal();
      raise();
      activateWindow();
    };
    hooks.hidden    = [this]() { updtContentActs(); };
    hooks.switchAct      = ui->actInteractiveBom;
    hooks.untitledFolder = [this]() { return dialogFolder(); };

    bomWin = new BomWin(hooks);
    bomWin->setView(docView);
    bomWin->setDocTitle(docView->property(kBaseTabLblProp).toString(),
                        !docView->undoStack()->isClean());

    // The first time: a little below and right of this window's corner.
    bomWin->move(frameGeometry().topLeft() +
                 QPoint(kCascadeOffset * 2, kCascadeOffset * 2));
  }

  bomWin->showAndRaise();
  updtContentActs();
}

void MainWin::showBomButtonText() {
  for (QToolBar *toolBar : findChildren<QToolBar *>()) {
    QToolButton *button = qobject_cast<QToolButton *>(
        toolBar->widgetForAction(ui->actInteractiveBom));
    if (button != nullptr) button->setToolButtonStyle(Qt::ToolButtonTextOnly);
  }
}

void MainWin::updtUndoRedoActs() {
  // RECONSTRUCTED -- see the note at the top of onTglShowGrid().
  SchView *currView = activeView();

  // Every document change comes through here: Save and the commands
  // that need something to act on follow it.
  updtContentActs();

  // An open text edit owns Undo/Redo: they describe its own history,
  // not the document's. Enabled state is load-bearing, not cosmetic --
  // a disabled QAction never fires its shortcut, so a grayed-out Undo
  // would leave Ctrl+Z dead inside the edit box. The labels stay
  // generic: the session's steps aren't document commands and have no
  // command text to show.
  if (currView != nullptr && currView->isTextEditing()) {
    ui->actUndo->setEnabled(currView->textEditCanUndo());
    ui->actRedo->setEnabled(currView->textEditCanRedo());
    ui->actUndo->setText(tr("&Undo"));
    ui->actRedo->setText(tr("&Redo"));

    // Revert is disabled outright for the duration. It rewinds the
    // whole document stack, which can remove the very item being
    // edited -- leaving the open editor holding a pointer to a deleted
    // element and committing into it on Enter.
    ui->actRevert->setEnabled(false);
    return;
  }

  QUndoStack *stack = (currView != nullptr) ? currView->undoStack() : nullptr;

  if (stack == nullptr) {
    ui->actUndo->setEnabled(false);
    ui->actRedo->setEnabled(false);
    ui->actRevert->setEnabled(false);
    ui->actUndo->setText(tr("&Undo"));
    ui->actRedo->setText(tr("&Redo"));
    return;
  }

  ui->actUndo->setEnabled(stack->canUndo());
  ui->actRedo->setEnabled(stack->canRedo());

  // Labels name the command, so the menu reads "Undo Move Items".
  ui->actUndo->setText(stack->canUndo() ? tr("&Undo %1").arg(stack->undoText())
                                        : tr("&Undo"));
  ui->actRedo->setText(stack->canRedo() ? tr("&Redo %1").arg(stack->redoText())
                                        : tr("&Redo"));

  // Revert only means something while there is something to revert.
  // Untitled, there is no file to revert to.
  ui->actRevert->setEnabled(!stack->isClean() &&
                            !currView->filePath().isEmpty());
}

void MainWin::refreshAllTabGrids() {
  // RECONSTRUCTED -- see the note at the top of onTglShowGrid().
  //
  // The grid is drawn in drawBackground(), which nothing else
  // invalidates when a preference changes.
  if (SchView *view = activeView()) view->viewport()->update();
}

// RECONSTRUCTED. This function and the three above it were lost when
// the Paste rework replaced a span of this file that happened to
// include them; the linker caught three, and refreshAllTabGrids() only
// escaped notice because its sole caller went with it. Behavior here
// is rebuilt from the declarations' documentation in MainWin.h and from
// how the actions are used elsewhere -- worth diffing against an
// earlier build if anything about the Edit or View menus feels off.
// View > Raw Attributes: GLOBAL, for every open schematic and symbol.
// Shows overbar markers as characters instead of drawing the bars, and
// a placed component's Programmable Attributes as stored
// ("Value=<2K>Resistor Value") instead of as "Value=2K". Not saved --
// every session starts with it off.
void MainWin::onTglRawText(bool on) {
  // Text widths change, so every element re-measures -- told BEFORE the
  // switch flips, while each still reports its old bounds (see the
  // ordering note in SchItemBase.h). The repaint this asks for happens
  // later, with the new setting.
  if (SchView *view = activeView()) view->refreshTextDisplay();

  SchRawText::enabled = on;

  // Symbol Properties shows Programmable Attributes one way or the
  // other too.
  updtSymProps();
}

void MainWin::onTglShowGrid(bool visible) {
  prefs.storeGridVisible(visible); // written now -- see Prefs
  refreshAllTabGrids();
}

void MainWin::updtEditActs() {
  SchView *currView = activeView();

  // View > Raw Attributes is fixed while text is being edited: the
  // editor shows overbars as bars or as markers according to the mode it
  // opened in, and switching under it would change what it is editing.
  // Disabled, not hidden, so it is plain the command exists.
  ui->actViewRawAttrs->setEnabled(currView == nullptr ||
                                  !currView->isTextEditing());

  // Arrange: Enough components selected, in a schematic, with no text
  // being edited.
  const int comps = (currView != nullptr && !currView->isTextEditing())
                        ? currView->selectedComponentCount()
                        : 0;
  for (const QPair<QAction *, arrange::Op> &act : arrangeActs())
    act.first->setEnabled(comps >= arrange::minimumCount(act.second));

  // While an inline text edit is open, these actions describe the text
  // in the box. Keeping them enabled here is what keeps their shortcuts
  // alive -- a disabled QAction doesn't fire one -- so Ctrl+X/C/V go on
  // working inside the editor even though the scene selection is empty.
  if (currView != nullptr && currView->isTextEditing()) {
    const bool hasTextSel = currView->textEditHasSel();
    ui->actCut->setEnabled(hasTextSel);
    ui->actCopy->setEnabled(hasTextSel);
    ui->actPaste->setEnabled(SchEditText::clipboardHasText());
    return;
  }

  const bool hasSelection =
      (currView != nullptr) && !currView->scene()->selectedItems().isEmpty();

  // Floating content is selected but cannot be cut -- see onCut().
  ui->actCut->setEnabled(hasSelection && !currView->isPlacing());
  ui->actCopy->setEnabled(hasSelection);
  ui->actPaste->setEnabled(SchClpbrd::canPaste());
}

void MainWin::updtWindowTitle() {
  // Called whenever the document or its file changes -- so are these.
  updtPathActs();

  const QString program = QString::fromStdString(Version::winTitleStr());

  if (docView == nullptr) {
    setWindowTitle(program);
    return;
  }

  // "[*]" is Qt's placeholder for the modified marker: it shows as "*"
  // while setWindowModified(true), and disappears otherwise.
  const QString name = docView->property(kBaseTabLblProp).toString();
  // Program first, then the document: "QSchEdit v0.1.0 - Amp.qsch*".
  setWindowTitle(QStringLiteral("%1 - %2[*]").arg(program, name));
  setWindowModified(!docView->undoStack()->isClean());

  if (bomWin != nullptr)
    bomWin->setDocTitle(name, !docView->undoStack()->isClean());
}

void MainWin::onInsertImage() {
  SchView *view = activeView();
  if (view == nullptr) return;

  // Starts beside the document; otherwise wherever the dialog last was.
  QString startIn;
  if (!view->filePath().isEmpty())
    startIn = QFileInfo(view->filePath()).absolutePath();

  const QString path = QFileDialog::getOpenFileName(
      this, tr("Insert Image"), startIn,
      tr("Images (*.png *.bmp *.jpg *.jpeg *.gif *.tif *.tiff *.ico *.svg);;"
         "All Files (*)"));
  if (path.isEmpty()) return;

  // The file's bytes as they are -- a JPEG stays a JPEG, as in QSpice --
  // or for an SVG, a PNG drawn from it carrying the SVG
  // (SchItemRect::loadImageFile()).
  QByteArray bytes;
  QSize      pixels;
  QString    error;
  if (!SchItemRect::loadImageFile(path, bytes, pixels, error)) {
    qWarning().noquote() << "Insert Image:" << error << "|"
                         << logdetail::file(path, 16);
    logdetail::keepFileCopy(path);
    errordlg::Message message;
    message.title  = tr("Insert Image");
    message.text   = errordlg::fileMessage(tr("Could not use %1 as a picture."),
                                           path, error);
    message.path   = path;
    message.kept   = tr("the file");
    message.report = reportAction(path, false);
    message.helpId = QStringLiteral("file.parse");
    showFailure(message);
    return;
  }

  // A BMP or TIFF as PNG, and clear areas blended with the canvas color,
  // as [Files] ConvertToPng and BlendWithCanvas say.
  QList<QPair<QByteArray, QSize>> pictures = {{bytes, pixels}};
  convertNewPictures(pictures);

  // One unit per pixel, as QSpice places a picture.  Follows the cursor,
  // dropped with a click -- as a paste.
  view->placeImage(pictures.first().first, pictures.first().second);
}

void MainWin::onPrint() {
  // Always through the preview: what prints is what was seen. The title
  // is the document's display name -- for an untitled document, and as
  // the print job's name.
  if (docView == nullptr) return;

  const QString title = docView->property(kBaseTabLblProp).toString();

  // Every Print starts from QSchEdit.ini -- Preferences > Printing
  // Defaults -- whatever the last one changed, and with the printer
  // opened afresh (one that was asleep last time gets another try).
  schPrint->reloadDefaults();
  schPrint->ensurePrinter()->setDocName(title);

  SchPrintDlg dialog(schPrint.get(), docView, title, this);
  if (docView->filePath().isEmpty()) dialog.setUntitledFolder(dialogFolder());
  dialog.exec();
}

QList<QPair<QAction *, arrange::Op>> MainWin::arrangeActs() const {
  using arrange::Op;
  return {
      {ui->actAlignLeft, Op::Left},
      {ui->actAlignCenter, Op::Center},
      {ui->actAlignRight, Op::Right},
      {ui->actAlignTop, Op::Top},
      {ui->actAlignMiddle, Op::Middle},
      {ui->actAlignBottom, Op::Bottom},
      {ui->actDistributeH, Op::DistributeHorizontally},
      {ui->actDistributeV, Op::DistributeVertically},
  };
}

void MainWin::onArrange(arrange::Op op) {
  SchView *view = activeView();
  if (view == nullptr || view->docType() != SchView::DocType::Sch) return;

  if (!view->arrangeSelection(op))
    ui->statBar->showMessage(tr("Nothing to move: The components are "
                                "already arranged so."),
                             4000);
}

void MainWin::onCopyBitmap() {
  // What the view shows, as it would print -- no grid, no selection.
  if (docView == nullptr) return;

  const QImage image = docView->visibleImage();
  if (image.isNull()) return;

  QApplication::clipboard()->setImage(image);
  ui->statBar->showMessage(tr("Copied the visible schematic to the clipboard "
                              "(%1 x %2 pixels)")
                               .arg(image.width())
                               .arg(image.height()),
                           4000);
}

void MainWin::applyRefDesHidden() {
  if (docView == nullptr) return;

  sch::render::SchScene *scene =
      dynamic_cast<sch::render::SchScene *>(docView->scene());
  if (scene != nullptr) scene->setRefDesHidden(ui->actHideRefDes->isChecked());
}

// Mark Text Anchor Points, from the schematic's context menu: for the
// document shown, never saved, off when a document opens. Printed and
// exported as shown while on.
void MainWin::applyTextAnchorsMarked() {
  if (docView == nullptr) return;

  sch::render::SchScene *scene =
      dynamic_cast<sch::render::SchScene *>(docView->scene());
  if (scene != nullptr)
    scene->setTextAnchorsMarked(ui->actMarkTextAnchors->isChecked());
  docView->viewport()->update();
}

void MainWin::onExportSvg() {
  // Asks where, beside the schematic by default, then writes; failures
  // are reported here. The writing is SchPrint::writeSvg().
  if (docView == nullptr) return;

  const QString title = docView->property(kBaseTabLblProp).toString();

  if (docView->printableSceneRect().isEmpty()) {
    QMessageBox::information(this, tr("Export as SVG"),
                             tr("There is nothing to export."));
    return;
  }

  // Beside the schematic, under its own name; an untitled one in the
  // working folder -- as Print to PDF does.
  const QString schPath = docView->filePath();
  const QString suggested =
      schPath.isEmpty() ? QDir(dialogFolder())
                              .filePath(QFileInfo(title).completeBaseName() +
                                        QStringLiteral(".svg"))
                        : QDir(QFileInfo(schPath).absolutePath())
                              .filePath(QFileInfo(schPath).completeBaseName() +
                                        QStringLiteral(".svg"));

  QString path = QFileDialog::getSaveFileName(
      this, tr("Export as SVG"), suggested, tr("SVG Files (*.svg)"));
  if (path.isEmpty()) return;
  if (!path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive))
    path += QStringLiteral(".svg");

  if (SchPrint::writeSvg(path, docView, title, schPrint->settings(),
                         QString::fromLatin1(Version::kProgramName))) {
    qInfo().noquote() << "Exported" << QDir::toNativeSeparators(path) << "-"
                      << QFileInfo(path).size() << "bytes";
    return;
  }

  qWarning().noquote() << "Export as SVG failed |" << logdetail::file(path)
                       << "|"
                       << logdetail::file(QFileInfo(path).absolutePath());
  QMessageBox::critical(
      this, tr("Export as SVG"),
      tr("Could not write %1.").arg(QDir::toNativeSeparators(path)));
}

void MainWin::updtPathActs() {
  // Only a document with a file has a place to show.
  const bool hasPath = docView != nullptr && !docView->filePath().isEmpty();
  ui->actOpenInExplorer->setEnabled(hasPath);

  // A saved schematic only: a symbol has no parent, and an untitled one
  // nowhere to search.
  ui->actOpenParent->setEnabled(hasPath &&
                                docView->docType() == SchView::DocType::Sch);

  // A different file -- or a first one -- may have a .qraw beside it.
  updtReopenViewerAct();
}

void MainWin::onOpenInExplorer() {
  if (docView == nullptr || docView->filePath().isEmpty()) return;

  const QString path = QDir::toNativeSeparators(
      QFileInfo(docView->filePath()).absoluteFilePath());

  // Deleted or moved since it was opened: show the folder, if that is
  // still there, rather than nothing.
  if (!QFileInfo::exists(path)) {
    const QString folder = QFileInfo(path).absolutePath();
    if (!QFileInfo(folder).isDir()) {
      QMessageBox::information(this, tr("Open in Explorer"),
                               tr("The file and its folder no longer "
                                  "exist:\n\n%1")
                                   .arg(path));
      return;
    }

    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QDir::toNativeSeparators(folder)});
    return;
  }

#ifdef Q_OS_WIN
  // The folder, with the file selected. "/select," and the quoted path
  // must be ONE argument as Explorer reads it -- built by hand, since
  // QProcess would quote the comma-joined whole.
  QProcess explorer;
  explorer.setProgram(QStringLiteral("explorer.exe"));
  explorer.setNativeArguments(QStringLiteral("/select,\"%1\"").arg(path));
  explorer.startDetached();
#else
  QProcess::startDetached(QStringLiteral("xdg-open"),
                          {QFileInfo(path).absolutePath()});
#endif
}

// ---------------------------------------------------------------------------
// Status bar updates
// ---------------------------------------------------------------------------

void MainWin::onCursorPosChanged(QPointF scenePos) {
  // Whole schematic units, as positions in a schematic are.
  cursorPosLbl->setText(tr("(%1, %2)")
                            .arg(std::lround(scenePos.x()))
                            .arg(std::lround(scenePos.y())));
}

void MainWin::pollCapsLockState() {
  bool capsLockOn = false;

#ifdef Q_OS_WIN
  capsLockOn = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
#endif

  capsLockLbl->setEnabled(capsLockOn);
}

bool MainWin::selKeyOutsideView(const QObject   *watched,
                                const QKeyEvent *keyEvent) const {
  const QWidget *widget = qobject_cast<const QWidget *>(watched);
  if (widget == nullptr || widget->window() != this) return false;

  // Decided by where the FOCUS is, not by `watched`: an override nobody
  // takes travels up the parents, and the schematic's own reaches its
  // container next -- which is not the schematic.
  const QWidget *focused = QApplication::focusWidget();
  if (focused == nullptr) return false;

  // The schematic itself, or anything inside it: its own business.
  const SchView *view = activeView();
  if (view != nullptr && (focused == view || view->isAncestorOf(focused)))
    return false;

  // Undo and Redo stay window-wide: the panes' edits are on the same
  // stack. Tools and zoom are harmless anywhere.
  // The component hotkeys too, as when the schematic took the keys
  // itself.
  QList<const QAction *> selCmds = {
      ui->actCut,       ui->actCopy,     ui->actPaste,
      ui->actRotateCcw, ui->actRotateCw, ui->actMirrorX,
  };
  for (const QAction *act : builtInActs) selCmds.append(act);

  const QKeySequence pressed(keyEvent->keyCombination());
  for (const QAction *act : selCmds)
    for (const QKeySequence &keys : act->shortcuts())
      if (keys.matches(pressed) == QKeySequence::ExactMatch) return true;

  return false;
}

void MainWin::endLiveForPress(const QObject *watched) {
  const QWidget *widget = qobject_cast<const QWidget *>(watched);
  if (widget == nullptr || docView == nullptr) return;

  // In this window, or a pane floated off it -- not a dialog or a popup
  // menu: what opened those has had its say.
  const QWidget *top = widget->window();
  if (top != this && qobject_cast<const QDockWidget *>(top) == nullptr) return;

  // The schematic itself, scroll bars included, is the mode's own.
  if (widget == docView || docView->isAncestorOf(widget)) return;

  docView->endLiveMode(true);
}

void MainWin::endLiveForShortcut(const QAction *act) {
  if (docView == nullptr || keepsLiveMode(act)) return;
  docView->endLiveMode(false);
}

void MainWin::endLiveForMenu(const QObject *watched) {
  const QMenu *menu = qobject_cast<const QMenu *>(watched);
  if (menu == nullptr || docView == nullptr) return;
  if (!menuBar()->actions().contains(menu->menuAction())) return;

  docView->endLiveMode(true);
}

bool MainWin::keepsLiveMode(const QAction *act) const {
  // Looking, not editing: zoom, the grid and display toggles, the panes.
  const QList<const QAction *> viewActs = {
      ui->actZoomIn,
      ui->actZoomOut,
      ui->actZoomToFit,
      ui->actShowGrid,
      ui->actHideRefDes,
      ui->actSuspendOp,
      ui->actMarkTextAnchors,
      ui->actViewRawAttrs,
      ui->actViewSymIpBrwsr,
      ui->actViewSymProps,
      ui->actViewOutput,
      ui->actViewStatBar,
      ui->actViewTbar,
      symIpDock->toggleViewAction(),
      symPropsDock->toggleViewAction(),
  };
  if (viewActs.contains(act)) return true;

  // A component hotkey during a placement: The same group again cycles
  // it, so it must stay.  During a text edit: The edit stays and the
  // hotkey does nothing (onBuiltInHotkey()), as when the schematic took
  // the keys itself.
  if (docView->isPlacing() || docView->isTextEditing())
    for (const QAction *builtIn : builtInActs)
      if (builtIn == act) return true;

  // Stopping a simulation run has nothing to do with the schematic.
  if (commandOf(act) == InteractController::Command::Abort) return true;

  // Rotate and Mirror, when they turn the floating content or the tap.
  const bool turnAct = act == ui->actRotateCcw || act == ui->actRotateCw ||
                       act == ui->actMirrorX;
  return turnAct && docView != nullptr && docView->ownsTurnKeys();
}

bool MainWin::eventFilter(QObject *watched, QEvent *event) {
  // A command's shortcut, refused when now is not the time for it --
  // see commandAllowedNow(). Taken at the action, so a command
  // re-enabled meanwhile by some update still cannot fire.
  if (event->type() == QEvent::Shortcut) {
    const QAction *act = qobject_cast<const QAction *>(watched);
    if (act != nullptr) {
      endLiveForShortcut(act);
      if (!commandAllowedNow(act)) return true;
    }
  }

  // The schematic's live mode ends before anything but its own input --
  // see endLiveForPress().
  if (event->type() == QEvent::MouseButtonPress ||
      event->type() == QEvent::NonClientAreaMouseButtonPress)
    endLiveForPress(watched);
  if (event->type() == QEvent::Show) endLiveForMenu(watched);

  // ...and when another QSchEdit window takes over. Another program
  // taking over is SchView's (cancelForFocusLoss()). Which window has
  // taken over is known only once the change is through.
  if (event->type() == QEvent::WindowDeactivate && watched == this)
    QTimer::singleShot(0, this, [this]() {
      const QWidget *now = QApplication::activeWindow();
      if (now == this || qobject_cast<const MainWin *>(now) == nullptr) return;
      if (docView != nullptr) docView->endLiveMode(false);
    });

  // DIAGNOSTIC (WATCH: panels found closed after a restart). The user
  // hides a dock with hide() -- its title-bar button and menu -- never
  // close(), so a Close event on a dock is Qt's doing. Logged, and let
  // through: only the user's changes are saved (onUserPanelChange).
  if (event->type() == QEvent::Close &&
      (watched == symIpDock || watched == symPropsDock))
    qInfo("Dock closed by Qt (pid %lld): %s, spontaneous=%d, window "
          "visible=%d",
          static_cast<long long>(QCoreApplication::applicationPid()),
          qPrintable(watched->objectName()), event->spontaneous() ? 1 : 0,
          isVisible() ? 1 : 0);

  // While text is being EDITED, the editor's own keys go to it, not to
  // commands.
  //
  // Single-letter shortcuts -- W, G, N, T -- are QAction shortcuts, and
  // those fire before any key handler in the view, so typing "t" into a
  // SPICE directive armed the Add Text tool instead of inserting a "t".
  // Qt offers ShortcutOverride for exactly this: accepting it stops the
  // shortcut and lets the keystroke through as an ordinary key press.
  //
  // The editor names its keys (SchEditText::ownsKey()): Every plain
  // key, Ctrl+M for a line break rather than Mirror, Ctrl+A for Select
  // All rather than Arc, and a few more.  The other Ctrl and Alt
  // combinations stay live, so Ctrl+Z and friends still work.
  if (event->type() == QEvent::ShortcutOverride) {
    QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
    SchView   *currView = activeView();

    if (currView != nullptr && currView->isTextEditing() &&
        SchEditText::ownsKey(keyEvent->key(), keyEvent->modifiers())) {
      event->accept();
      return true;
    }
  }

  // The SELECTION's commands from the keyboard reach the schematic only
  // while it has the focus. Elsewhere in this window -- a panel, its cell
  // editor -- the keystroke goes to that widget instead: an open cell
  // cuts, copies and pastes its own text, and a panel row merely
  // selected no longer cuts or rotates the schematic behind it. The
  // menus and toolbar buttons are untouched.
  if (event->type() == QEvent::ShortcutOverride &&
      selKeyOutsideView(watched, static_cast<QKeyEvent *>(event))) {
    event->accept();
    return true;
  }

  if (event->type() == QEvent::KeyPress) {
    QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
    if (keyEvent->key() == Qt::Key_Insert) {
      insertMode = !insertMode;
      insertModeLbl->setText(insertMode ? tr("INS") : tr("OVR"));
    }
  }

  return QMainWindow::eventFilter(watched, event);
}

// ---------------------------------------------------------------------------
// View menu toggles
// ---------------------------------------------------------------------------

void MainWin::onTglOutputPnl(bool visible) {
  // Never for a symbol, whatever asks for it.
  if (visible && docView != nullptr &&
      docView->docType() == SchView::DocType::Sym) {
    const QSignalBlocker block(ui->actViewOutput);
    ui->actViewOutput->setChecked(false);
    visible = false;
  }

  outputPnl->setVisible(visible);
  if (!visible) return;

  // DEFERRED: the splitter takes the newly shown panel into account
  // only once it has been laid out again.
  QTimer::singleShot(0, this, &MainWin::applyOutputHeight);
}

void MainWin::applyOutputHeight() {
  if (!outputPnl->isVisible()) return;

  const QList<int> sizes = innerVertSplitter->sizes();
  if (sizes.size() < 2) return;

  // Not laid out yet: nothing sensible to divide.
  const int total = sizes.at(0) + sizes.at(1);
  if (total < kMinDocHeight + kMinOutputHeight) return;

  const int output =
      qBound(kMinOutputHeight, outputHeight, total - kMinDocHeight);
  innerVertSplitter->setSizes({total - output, output});
}

void MainWin::onSplitterMoved() {
  // Only a split the user can see is theirs: a hidden panel's height
  // is zero, not a choice.
  if (!outputPnl->isVisible()) return;

  const QList<int> sizes = innerVertSplitter->sizes();
  if (sizes.size() < 2 || sizes.at(1) < kMinOutputHeight) return;

  outputHeight = sizes.at(1);
  saveOutputHeight();
}

void MainWin::onTglStatBar(bool visible) { ui->statBar->setVisible(visible); }

void MainWin::onTglTbars(bool visible) {
  ui->fileTbar->setVisible(visible);
  ui->editTbar->setVisible(visible);
  ui->viewTbar->setVisible(visible);

  // Kept out of sight with a symbol; shown or not when a schematic comes.
  if (compBarred) arrangeBarShown = visible;
  else ui->arrangeTbar->setVisible(visible);
  if (compTbar == nullptr) return;
  if (compBarred) compBarShown = visible;
  else compTbar->setVisible(visible);
}

// ---------------------------------------------------------------------------
// Help
// ---------------------------------------------------------------------------

void MainWin::onHelp() { showHelp(sch::app::contextId(this)); }

QString MainWin::helpPage(const QString &helpId) {
  // The help IDs QSchEdit uses, and the page for each (Maintaining_Help.md
  // in the project folder). Any other ID, or none, opens the contents.
  static const QHash<QString, QString> pages = {
      // Panes and canvases.
      {QStringLiteral("schematic.canvas"), QStringLiteral("schematic.html")},
      {QStringLiteral("symbol.canvas"), QStringLiteral("symbols.html")},
      {QStringLiteral("symbol.browser"), QStringLiteral("browser.html")},
      {QStringLiteral("symbol.properties"), QStringLiteral("symprops.html")},
      {QStringLiteral("output.pane"), QStringLiteral("simulation.html")},
      {QStringLiteral("components.toolbar"), QStringLiteral("placing.html")},

      // QSchEdit's own windows (DlgHelp.h). The text window's other uses
      // (Connectivity, a debugging aid) open the contents.
      {QStringLiteral("bom"), QStringLiteral("bom.html")},
      {QStringLiteral("about"), QStringLiteral("project.html")},
      {QStringLiteral("netlist.view"), QStringLiteral("netlist.html")},
      {QStringLiteral("symbol.text"), QStringLiteral("symbols.html")},

      // QSchEdit's own dialogs (DlgHelp.h).
      {QStringLiteral("new.file"), QStringLiteral("files.html")},
      {QStringLiteral("dll.tools"), QStringLiteral("cblocks.html")},
      {QStringLiteral("codegen"), QStringLiteral("cblocks.html")},
      {QStringLiteral("dll.copied"), QStringLiteral("cblocks.html")},
      {QStringLiteral("color.prefs"), QStringLiteral("colors.html")},
      {QStringLiteral("shortcuts"), QStringLiteral("shortcuts.html")},
      {QStringLiteral("font.size"), QStringLiteral("preferences.html")},
      {QStringLiteral("user.symdirs"), QStringLiteral("browser.html")},
      {QStringLiteral("std.values"), QStringLiteral("properties.html")},
      {QStringLiteral("lib.file"), QStringLiteral("libfiles.html")},
      {QStringLiteral("auto.symbol"), QStringLiteral("spicemodels.html")},
      {QStringLiteral("model.text"), QStringLiteral("spicemodels.html")},
      {QStringLiteral("lib.omitted"), QStringLiteral("libfiles.html")},
      {QStringLiteral("report.problem"), QStringLiteral("diagnostics.html")},
      {QStringLiteral("file.parse"), QStringLiteral("parsing.html")},
      {QStringLiteral("settings.folder"), QStringLiteral("installing.html")},
      {QStringLiteral("preferences"), QStringLiteral("preferences.html")},
      {QStringLiteral("selection.guide"), QStringLiteral("properties.html")},
      {QStringLiteral("fill.color"), QStringLiteral("annotations.html")},
      {QStringLiteral("image.props"), QStringLiteral("annotations.html")},
      {QStringLiteral("parent.schematic"), QStringLiteral("hierarchy.html")},
      {QStringLiteral("hier.entry"), QStringLiteral("hierarchy.html")},
      {QStringLiteral("port.description"), QStringLiteral("hierarchy.html")},
      {QStringLiteral("pin.order"), QStringLiteral("pins.html")},
      {QStringLiteral("pin.assoc"), QStringLiteral("pins.html")},

      // SchOutput's dialogs: generic IDs, shared with QSchView.
      {QStringLiteral("print.dialog"), QStringLiteral("printing.html")},
      {QStringLiteral("print.defaults"), QStringLiteral("printdefaults.html")},
      {QStringLiteral("print.headerFooter"),
       QStringLiteral("headerfooter.html")},
  };
  return pages.value(helpId, QStringLiteral("index.html"));
}

void MainWin::showHelp(const QString &helpId) {
  // The page in whatever browser opens .html files. No dialog can block a
  // browser, and every QSchEdit window shares it.
  const QString folder = Prefs::helpFolder();
  const QString title =
      tr("%1 Help").arg(QString::fromLatin1(Version::kProgramName));

  QString path = QDir(folder).filePath(helpPage(helpId));
  if (!QFileInfo::exists(path))
    path = QDir(folder).filePath(QStringLiteral("index.html"));
  if (!QFileInfo::exists(path)) {
    qInfo().noquote() << "Help not found:" << QDir::toNativeSeparators(folder);
    QMessageBox::information(
        this, title,
        tr("The help was not found. It should be the folder:\n\n%1")
            .arg(QDir::toNativeSeparators(folder)));
    return;
  }

  if (QDesktopServices::openUrl(QUrl::fromLocalFile(path))) return;

  // Found, but nothing on this machine opened it.
  qWarning().noquote() << "Help could not be opened:"
                       << QDir::toNativeSeparators(path);
  QMessageBox::critical(this, title,
                        tr("Could not open the help in a web browser:\n\n%1")
                            .arg(QDir::toNativeSeparators(path)));
}

void MainWin::onAbout() {
  // The name, version, linked libraries and icon -- SchApp's, shared
  // with every program.  Its Help opens the Project page, which says where
  // to report problems.
  showAbout(this, QString::fromLatin1(Version::kProgramName),
            QString::fromStdString(Version::aboutVersionStr()),
            QStringLiteral("about"));
}

// ---------------------------------------------------------------------------
// Diagnostic report (Robert, 2026-12-17)

namespace {

// Files a sheet names as libraries: Its symbols' «lib» records that name
// a file, and the files of .lib, .inc, and .include lines in its text --
// as found beside the sheet or at their full path.
QStringList libFilesOf(const ItemTree &tree, const QString &sheetPath) {
  const QDir  dir = QFileInfo(sheetPath).absoluteDir();
  QStringList found;

  const std::function<void(QString)> addIfFile = [&dir, &found](QString name) {
    name = name.trimmed();
    if (name.size() >= 2 && name.startsWith(QLatin1Char('"')) &&
        name.endsWith(QLatin1Char('"')))
      name = name.mid(1, name.size() - 2);
    if (name.isEmpty()) return;
    const QString path =
        QFileInfo(name).isAbsolute() ? name : dir.absoluteFilePath(name);
    if (QFileInfo(path).isFile() && !found.contains(path)) found.append(path);
  };

  tree.preOrder([&](const NodePtr &node, int) {
    if (node == nullptr || node->item() == nullptr) return;

    if (node->getEnumID() == QPI::LIB) {
      const ItemLibPtr lib = std::static_pointer_cast<ItemLib>(node->item());
      const QString    raw =
          sch::core::decodeQSpiceString(lib->libText.getValue());
      if (!SchLibFileDlg::isEmbedded(raw)) addIfFile(raw);
      return;
    }

    if (node->getEnumID() != QPI::TEXT) return;
    const ItemTextPtr text = std::static_pointer_cast<ItemText>(node->item());
    QString all = sch::core::decodeQSpiceString(text->text.getValue());
    all.replace(QStringLiteral("\\n"), QStringLiteral("\n"));
    for (const QString &line : all.split(QLatin1Char('\n'))) {
      const QString trimmed = line.trimmed();
      const QString lower   = trimmed.toLower();
      if (!lower.startsWith(QStringLiteral(".lib")) &&
          !lower.startsWith(QStringLiteral(".inc")))
        continue;
      const qsizetype space =
          trimmed.indexOf(QRegularExpression(QStringLiteral("\\s")));
      if (space < 0) continue;
      QString rest = trimmed.mid(space).trimmed();
      if (!rest.startsWith(QLatin1Char('"')))
        rest = rest.section(QRegularExpression(QStringLiteral("\\s")), 0, 0);
      else rest = rest.section(QLatin1Char('"'), 1, 1);
      addIfFile(rest);
    }
  });
  return found;
}

} // namespace

QList<sch::app::report::Item> MainWin::diagReportItems(bool documentOff) const {
  using sch::app::report::Entry;
  using sch::app::report::Item;

  QList<Item> items;

  Item logItem;
  logItem.label   = tr("The log");
  logItem.note    = tr("What QSchEdit did and reported this session");
  logItem.always  = true;
  logItem.entries = []() {
    return QList<Entry>{{sch::app::log::reportFileName(), QString(),
                         sch::app::log::contents()}};
  };
  items.append(logItem);

  QPointer<OutputPnl> output = outputPnl;
  Item                outItem;
  outItem.label   = tr("Output window");
  outItem.note    = tr("The Simulation, Post Process, Compile, and Messages "
                          "consoles as they are now");
  outItem.entries = [output]() {
    QList<Entry> entries;
    if (output == nullptr) return entries;
    const QList<QPair<OutputPnl::Console, QString>> consoles = {
        {OutputPnl::Console::Simulation, QStringLiteral("Simulation")},
        {OutputPnl::Console::PostProcess, QStringLiteral("Post Process")},
        {OutputPnl::Console::Compile, QStringLiteral("Compile")},
        {OutputPnl::Console::Messages, QStringLiteral("Messages")}};
    for (const QPair<OutputPnl::Console, QString> &console : consoles)
      entries.append({QStringLiteral("Output_%1.txt").arg(console.second),
                      QString(), output->text(console.first).toUtf8()});
    return entries;
  };
  items.append(outItem);

  SchView *view = docView;
  if (view == nullptr) return items;

  const QString    path  = view->filePath();
  const bool       isSym = view->docType() == SchView::DocType::Sym;
  const QString    name  = !path.isEmpty()
                               ? QFileInfo(path).fileName()
                               : (isSym ? QStringLiteral("Untitled.qsym")
                                        : QStringLiteral("Untitled.qsch"));
  const QByteArray content =
      QByteArray::fromStdString(ItemTreeIO::writeString(view->tree()));

  Item docItem;
  docItem.label   = isSym ? tr("The symbol: %1").arg(name)
                          : tr("The schematic: %1").arg(name);
  docItem.note    = view->undoStack()->isClean() && !path.isEmpty()
                        ? QString()
                        : tr("As it is now, unsaved changes included");
  docItem.checked = !documentOff;
  docItem.entries = [name, content]() {
    return QList<Entry>{
        {QStringLiteral("Document/") + name, QString(), content}};
  };
  items.append(docItem);

  if (!isSym) {
    // Gathered now, from the hierarchy as it stands.
    const NetlistDeps::Graph graph =
        NetlistDeps::scan(this, view->tree(), path, netlistTempPrefix());

    QStringList used;
    for (int i = 0; i < graph.sheets.size(); ++i) {
      const NetlistDeps::Sheet &sheet = graph.sheets.at(i);
      if (i > 0 && !sheet.path.isEmpty() && !used.contains(sheet.path))
        used.append(sheet.path);
      const QString sheetPath = (i == 0) ? path : sheet.path;
      if (sheetPath.isEmpty()) continue;

      for (const QString &lib : libFilesOf(sheet.tree, sheetPath))
        if (!used.contains(lib)) used.append(lib);

      sheet.tree.preOrder([&used, &sheetPath](const NodePtr &node, int) {
        if (!DllBlock::isDllBlock(node)) return;
        const DllBlock::Info block = DllBlock::info(node, sheetPath);
        if (block.hasSource() && !used.contains(block.files.cppPath))
          used.append(block.files.cppPath);
      });
    }

    Item usedItem;
    usedItem.label       = tr("Files the schematic uses");
    usedItem.recommended = true;
    usedItem.checked     = !documentOff;
    usedItem.note        = used.isEmpty() ? tr("None found")
                                          : tr("%1: Child schematics, library files, "
                                                      "and C++ DLL sources")
                                         .arg(used.size());
    usedItem.entries     = [used]() {
      QList<Entry> entries;
      for (const QString &file : used)
        entries.append({QStringLiteral("Uses/") + QFileInfo(file).fileName(),
                        file, QByteArray()});
      return entries;
    };
    items.append(usedItem);
  }

  // Files with problems this session: Copies kept when QSchEdit could
  // not use them (Robert, 2026-12-18: Not read errors -- parsing and
  // the like).
  const QStringList unreadable = sch::app::log::copyNames();
  if (!unreadable.isEmpty()) {
    // The note names the files; a failed paste's are "the clipboard".
    QStringList shown;
    QStringList pastes; // the clipboard folders
    for (const QString &copyName : unreadable) {
      const QString part = copyName.section(QLatin1Char('/'), 1);
      if (!part.contains(QLatin1Char('/'))) {
        shown.append(part);
        continue;
      }
      const QString folder = part.section(QLatin1Char('/'), 0, 0);
      if (!pastes.contains(folder)) pastes.append(folder);
    }
    if (pastes.size() == 1) shown.append(tr("the clipboard"));
    if (pastes.size() > 1)
      shown.append(tr("the clipboard (%1 pastes)").arg(pastes.size()));
    Item copiesItem;
    copiesItem.label = tr("Files with problems");
    copiesItem.note = tr("Copies as they were when QSchEdit tried to use them: "
                         "%1")
                          .arg(shown.join(QStringLiteral(", ")));
    copiesItem.entries = []() {
      QList<Entry> entries;
      for (const QPair<QString, QByteArray> &copy : sch::app::log::copies())
        entries.append({copy.first, QString(), copy.second});
      return entries;
    };
    items.insert(1, copiesItem);
  }

  Item settingsItem;
  settingsItem.label   = tr("QSchEdit's settings files");
  settingsItem.entries = []() {
    // The files in the Preferences folder, as saved -- not the state
    // file: Window layout, recent files, and last folders say nothing
    // about a problem and may name the user's own files.
    const QString state = Prefs::folderFilePath(Prefs::SettingsFile::State);
    QList<Entry>  entries;
    for (const QString &file : sch::app::settings::existingFiles()) {
      if (QFileInfo(file) == QFileInfo(state)) continue;
      entries.append({QStringLiteral("Settings/") + QFileInfo(file).fileName(),
                      file, QByteArray()});
    }
    return entries;
  };
  items.append(settingsItem);

  return items;
}

void MainWin::onSaveDiagReport() { saveDiagReport(reportFolder(), false); }

void MainWin::onPreferences() {
  PrefsDlg::Hooks hooks;
  hooks.loadPanels = [this]() {
    const PanelFlags flags = savedPanelFlags();
    PrefsDlg::Panels panels;
    panels.symBrowser = flags.symBrowser;
    panels.symProps   = flags.symProps;
    panels.toolbars   = flags.toolbars;
    panels.statBar    = flags.statBar;
    return panels;
  };
  hooks.savePanels = [this](const PrefsDlg::Panels &panels) {
    PanelFlags flags;
    flags.symBrowser = panels.symBrowser;
    flags.symProps   = panels.symProps;
    flags.toolbars   = panels.toolbars;
    flags.statBar    = panels.statBar;
    savePanelFlags(flags);
  };
  hooks.applied       = [this]() { applyPrefsChanged(true); };
  hooks.openShortcuts = [this](QWidget *over) { openShortcutsDlg(over); };

  // The Printing page: What Print opens with, saved to QSchEdit.ini --
  // the panel of the dialog QSchView's Options menu opens (SchOutput;
  // Robert, 2026-11-21 and 2026-12-22).  Its Headers/Footers... button
  // opens that dialog.  The Print dialog itself changes nothing
  // permanently.
  hooks.makePrintPanel = [this](QWidget *parent) {
    return new SchPrintDefaultsPanel(
        schPrint.get(), docView != nullptr ? docView->filePath() : QString(),
        parent);
  };

  PrefsDlg dialog(prefs, hooks, this);
  dialog.exec();
}

void MainWin::applyPrefsChanged(bool announce) {
  // This window's grid is View > Show Grid's: The saved choice is only
  // where new windows start.
  const bool gridShown = ui->actShowGrid->isChecked();
  prefs.load();
  prefs.setGridVisible(gridShown);

  applyPrefsToDrawing();
  applyUserSymbolDirs();
  rebuildRecentFilesMenu();

  // A new built-ins folder: Read.  Each instance does so on its own
  // PrefsChanged.
  if (Prefs::expandBuiltInsPath(prefs.builtInsPath()) != SchBuiltIns::folder())
    reloadBuiltIns(false);
  applyDragThreshold();

  // The panels new windows start with: Closing this window writes its
  // own, so it takes the saved ones as its own -- see closeEvent().
  panelFlags = savedPanelFlags();

  if (announce) AppInstances::broadcastPrefsChanged(this);
}

void MainWin::applyPrefsToDrawing() {
  // The whole window light or dark to match the Screen theme setting --
  // or Windows', for Follow Windows -- and then the screen's theme as the
  // file has it.
  sch::app::themes::applyAppScheme(prefs.screenThemeChoice());
  applyTheme(Prefs::readTheme(prefs.screenTheme()));
}

void MainWin::changeEvent(QEvent *event) {
  QMainWindow::changeEvent(event);

  // Light to dark or back: The toolbar's painted icons drawn again for
  // it (Robert, 2026-12-24).
  if (event->type() == QEvent::PaletteChange) createToolIcons();
}

void MainWin::reportSettingsProblem(const QString &reason) {
  if (reason.isEmpty()) return;

  // Once while any QSchEdit is running: The first to get here holds the
  // lock until it exits, and later windows find it held.
  static QLockFile said(
      QDir(QDir::tempPath())
          .filePath(QStringLiteral("%1_Settings_Warned.lock")
                        .arg(QString::fromLatin1(Version::kProgramName))));
  if (!said.tryLock(0)) return;

  const QString program = QString::fromLatin1(Version::kProgramName);

  errordlg::Message message;
  message.kind  = errordlg::Kind::Warning;
  message.title = tr("Settings");
  message.text =
      tr("%1 can't save settings because it can't write to its Preferences "
         "folder (%2).\n\n%1 uses the settings already there or the "
         "defaults. Changes to them last only until it closes.")
          .arg(program, reason);
  message.path   = QDir::toNativeSeparators(sch::app::settings::folder());
  message.helpId = QStringLiteral("settings.folder");
  showFailure(message);
}

void MainWin::saveDiagReport(const QString &folder, bool documentOff) {
  sch::app::report::save(this, QString::fromLatin1(Version::kProgramName),
                         diagReportItems(documentOff), folder);
}

QString MainWin::reportFolder() const {
  if (docView != nullptr && !docView->filePath().isEmpty())
    return QFileInfo(docView->filePath()).absolutePath();
  if (!lastFailedPath.isEmpty())
    return QFileInfo(lastFailedPath).absolutePath();
  return dialogFolder();
}

// ---------------------------------------------------------------------------
// Files dropped from Explorer
// ---------------------------------------------------------------------------

void MainWin::openDroppedFiles(const QStringList &paths) {
  // DEFERRED until the drop has finished: opening into this window
  // replaces -- deletes -- the view, and the drop may have come from
  // that very view's dropEvent().
  //
  // As File > Open's selection: a file open elsewhere ASKS, now (Robert,
  // 2026-11-18) -- once for all with "Apply to all".
  QTimer::singleShot(0, this, [this, paths]() { openFiles(paths); });
}

// ---------------------------------------------------------------------------
// Messages from other processes
// ---------------------------------------------------------------------------

bool MainWin::nativeEvent(const QByteArray &eventType, void *message,
                          qintptr *result) {
  // Another instance asking about, or asking for, this window's file.
  // The answer is the return value of its SendMessage.
  AppInstances::Request request;
  if (AppInstances::parseRequest(message, request)) {
    *result = answerInstanceRequest(request);
    return true;
  }

#ifdef Q_OS_WIN
  // The simulator's and QPOST's messages -- see IpcMsg.
  if (eventType == "windows_generic_MSG") {
    const MSG *msg = static_cast<const MSG *>(message);
    if (simMessage(msg->message, static_cast<quint64>(msg->wParam),
                   static_cast<qint64>(msg->lParam), result))
      return true;
  }
#endif

  return QMainWindow::nativeEvent(eventType, message, result);
}

qintptr MainWin::answerInstanceRequest(const AppInstances::Request &request) {
  const bool mine = (docView != nullptr) &&
                    AppInstances::samePath(docView->filePath(), request.path);

  switch (request.kind) {
  case AppInstances::RequestKind::IsOpen:
    return mine ? 1 : 0;

  case AppInstances::RequestKind::State:
    if (!mine) return AppInstances::kStateNotMine;
    return docView->undoStack()->isClean() ? AppInstances::kStateClean
                                           : AppInstances::kStateModified;

  case AppInstances::RequestKind::Export: {
    // The document as it is now, for another window's netlist. Not a
    // save: the file and the modified state are left alone. No dialog --
    // the asker is waiting.
    if (!mine || docView->tree().empty()) return 0;

    const std::string data = ItemTreeIO::writeString(docView->tree());
    if (data.empty()) return 0;

    QFile file(request.target);
    if (!file.open(QIODevice::WriteOnly)) return 0;

    const qint64 want    = static_cast<qint64>(data.size());
    const qint64 written = file.write(data.data(), want);
    file.close();
    return (written == want) ? 1 : 0;
  }

  case AppInstances::RequestKind::Save: {
    // Another window netlisting this sheet asked for it to be saved.
    // No dialog -- the asker is waiting, and reports a failure itself.
    if (!mine || docView->tree().empty()) return 0;

    QString error;
    if (writeDoc(docView, error)) return 1;

    qWarning().noquote() << "Save requested by another window failed:" << error;
    return 0;
  }

  case AppInstances::RequestKind::ShortcutsChanged:
    // Another instance applied new shortcuts: read and used here too --
    // after answering, so the sender is not kept waiting.
    QTimer::singleShot(0, this, [this]() {
      prefs.reloadShortcutOverrides();
      reapplyShortcuts();
    });
    return 1;

  case AppInstances::RequestKind::BuiltInsChanged:
    // Reload Built-ins in another instance: The folder read again here
    // too, after answering.
    QTimer::singleShot(0, this, [this]() { reloadBuiltIns(false); });
    return 1;

  case AppInstances::RequestKind::QSpiceSettingsChanged:
    // No longer sent: QSchEdit keeps no copies of QSpice's settings
    // (Robert, 2026-12-24).  Answered, for an older build's message.
    return 1;

  case AppInstances::RequestKind::PrefsChanged:
    // Another window's Preferences dialog saved settings: read and used
    // here too -- after answering.
    // Held while Themes is open here: Its preview owns the drawing.
    QTimer::singleShot(0, this, [this]() {
      if (colorPrefsDlg != nullptr) {
        prefsReloadDeferred = true;
        return;
      }
      applyPrefsChanged(false);
    });
    return 1;

  case AppInstances::RequestKind::LibLinkKindChanged:
    // Another window linked a library file: the next Link here repeats
    // the same kind.
    SchLibFileDlg::setLinkKind(request.path.toInt());
    return 1;

  case AppInstances::RequestKind::RecentColorsChanged:
    // Another window saved a color to Recent: any color dialog open here
    // shows it -- after answering.
    QTimer::singleShot(0, this, []() { SchColorDlg::reloadRecent(); });
    return 1;

  case AppInstances::RequestKind::ColorPrefsDlgOpen:
    if (colorPrefsDlg == nullptr) return 0;
    QTimer::singleShot(0, this, [this]() {
      if (colorPrefsDlg == nullptr) return;
      colorPrefsDlg->raise();
      colorPrefsDlg->activateWindow();
    });
    return 1;

  case AppInstances::RequestKind::ShortcutsDlgOpen:
    if (shortcutsDlg == nullptr) return 0;
    QTimer::singleShot(0, this, [this]() {
      if (shortcutsDlg == nullptr) return;
      shortcutsDlg->raise();
      shortcutsDlg->activateWindow();
    });
    return 1;

  case AppInstances::RequestKind::None:
    break;
  }

  return 0;
}

// ---------------------------------------------------------------------------
// Shutdown
// ---------------------------------------------------------------------------

void MainWin::closeEvent(QCloseEvent *event) {
  // Themes first: Its changes are kept or dropped before anything else
  // is asked.
  if (colorPrefsDlg != nullptr) {
    QMessageBox  box(QMessageBox::Question, tr("Themes"),
                     tr("Themes is open. Keep the theme changes?"),
                     QMessageBox::NoButton, this);
    QPushButton *keepBtn = box.addButton(tr("Keep"), QMessageBox::AcceptRole);
    QPushButton *discardBtn =
        box.addButton(tr("Discard"), QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(keepBtn);
    box.exec();

    if (box.clickedButton() == keepBtn) {
      colorPrefsDlg->accept();
    } else if (box.clickedButton() == discardBtn) {
      colorPrefsDlg->done(QDialog::Rejected); // asked already
    } else {
      event->ignore();
      return;
    }
  }

  // The BOM's edits not yet applied: applied, discarded, or the close
  // canceled -- before the question about unsaved changes, which an
  // Apply makes.
  if (bomWin != nullptr && !bomWin->settlePending()) {
    event->ignore();
    return;
  }

  // What is live in the schematic ends, as for a click outside it: text
  // being edited is committed, so the question below counts it.
  if (docView != nullptr) docView->endLiveMode(true);

  // FIRST: no panel change from here on is the user's. Qt may already
  // have closed the docks on the way here; a canceled close puts them
  // back (restoreAfterCancel).
  const bool wasLive = panelSaveLive;
  panelSaveLive      = false;

  const auto restoreAfterCancel = [this, wasLive]() {
    applyPanelFlags();
    panelSaveLive = wasLive;
  };

  // The help window belongs to this process, so it would otherwise
  // outlive the window that opened it -- visible, and with nothing left
  // to close it.
  SchHelp::closeAll();

  if (!confirmCloseTab(activeView())) {
    restoreAfterCancel();
    event->ignore();
    return;
  }

  // A run in progress belongs to this window: its messages come here.
  if (simRun != nullptr) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Run Simulation"),
        tr("A simulation is running. Abort it and close?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (answer != QMessageBox::Yes) {
      restoreAfterCancel();
      event->ignore();
      return;
    }

    simRun->onNote         = nullptr;
    simRun->onDone         = nullptr;
    simRun->onNetlistReady = nullptr;
    simRun->onQrawReady = nullptr;
    simRun->onSimExited = nullptr;
    recordRunFiles(simRun->qrawPath());
    delete simRun; // stops whatever is running
    simRun = nullptr;
  }

  // The viewer talks to this window; without it, it would be left
  // orphaned -- so it closes with the schematic. When the run files are
  // to go, its process is given a moment to exit first: while it runs,
  // it may hold the .qraw open.
  const bool deleting = prefs.autoDeleteRawFiles() && !runFiles.isEmpty();
  if (viewer.isOpen()) viewer.closeViewer(deleting ? kViewerExitWaitMs : 0);
  if (deleting) deleteRunFiles();

  // Only once the close is certain: a close canceled at the "save
  // changes?" prompt leaves the window open, and saving then would record
  // a layout the user is still in the middle of changing.
  //
  // Toggle-saving stopped at the top of this function: tearing the
  // window down must not be recorded as the user closing panels.
  saveLayout();

  // The BOM goes with its schematic, and so do the text windows.
  if (bomWin != nullptr) bomWin->hide();
  for (const QPointer<TextViewWin> &win : textWins)
    if (win != nullptr) win->close();

  // Nothing else is written at exit: every runtime setting was saved
  // when it changed -- see Prefs::writeMissingDefaults().
  QMainWindow::closeEvent(event);
}

namespace {

constexpr const char *kWindowsGroup     = "Windows";
constexpr const char *kMainGeometryKey  = "MainGeometry";
constexpr const char *kMainStateKey     = "MainState";
constexpr const char *kInnerSplitterKey = "InnerVertSplitter"; // obsolete
constexpr const char *kOutputHeightKey  = "OutputHeight";
constexpr const char *kViewerRectKey    = "ViewerRect";
constexpr const char *kShowSymBrowseKey = "ShowSymbolBrowser";
constexpr const char *kShowSymPropsKey  = "ShowSymbolProperties";
constexpr const char *kShowOutputKey    = "ShowOutput"; // obsolete
constexpr const char *kShowStatBarKey   = "ShowStatusBar";
constexpr const char *kShowToolbarsKey  = "ShowToolbars";

} // namespace

void MainWin::saveLayout() const {
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));

  // Geometry covers position, size, maximized state and which screen;
  // state covers toolbars. Both are Qt's own opaque blobs, which is what
  // lets a restored window land sensibly even if the monitor it was on
  // has since gone.
  settings.setValue(kMainGeometryKey, saveGeometry());
  settings.setValue(kMainStateKey, saveState());

  // The docks' positions, sizes and floating state are part of
  // saveState() above. The Output panel's height is saved as it is
  // changed -- see onSplitterMoved() -- and its visibility not at all:
  // it is shown by a simulation, not by a saved layout.
  //
  // The old whole-splitter entry and visibility flag are dropped.
  settings.remove(kInnerSplitterKey);
  settings.remove(kShowOutputKey);

  settings.endGroup();
  settings.sync();

  savePanelFlags();
  logPanelFlags("saved at close");
}

void MainWin::savePanelFlags() const {
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));

  settings.setValue(kShowSymBrowseKey, panelFlags.symBrowser);
  settings.setValue(kShowSymPropsKey, panelFlags.symProps);
  settings.setValue(kShowStatBarKey, panelFlags.statBar);
  settings.setValue(kShowToolbarsKey, panelFlags.toolbars);

  settings.endGroup();
  settings.sync();
}

void MainWin::applyDragThreshold() {
  // Windows' own distance, as Qt had it before anything here changed it.
  static const int windowsDistance = QApplication::startDragDistance();
  const int        chosen          = prefs.dragThreshold();
  QApplication::setStartDragDistance(chosen > 0 ? chosen : windowsDistance);
}

MainWin::PanelFlags MainWin::savedPanelFlags() const {
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));
  PanelFlags flags;
  flags.symBrowser =
      settings.value(kShowSymBrowseKey, flags.symBrowser).toBool();
  flags.symProps = settings.value(kShowSymPropsKey, flags.symProps).toBool();
  flags.statBar  = settings.value(kShowStatBarKey, flags.statBar).toBool();
  flags.toolbars = settings.value(kShowToolbarsKey, flags.toolbars).toBool();
  settings.endGroup();
  return flags;
}

void MainWin::savePanelFlags(const PanelFlags &flags) {
  panelFlags = flags;
  savePanelFlags();
}

void MainWin::onUserPanelChange(QAction *act) {
  if (!panelSaveLive || !isVisible()) return;

  capturePanelFlags();
  savePanelFlags();

  qInfo("Panel set by the user (pid %lld): %s = %d -- saved",
        static_cast<long long>(QCoreApplication::applicationPid()),
        qPrintable(act->objectName()), act->isChecked() ? 1 : 0);
}

void MainWin::capturePanelFlags() {
  panelFlags.symBrowser = ui->actViewSymIpBrwsr->isChecked();
  panelFlags.symProps   = ui->actViewSymProps->isChecked();
  panelFlags.statBar    = ui->actViewStatBar->isChecked();
  panelFlags.toolbars   = ui->actViewTbar->isChecked();
}

void MainWin::applyPanelFlags() {
  // Through the actions, which drive the panels; the docks are set
  // directly as well, since an action already at the value emits
  // nothing.
  ui->actViewSymIpBrwsr->setChecked(panelFlags.symBrowser);
  ui->actViewSymProps->setChecked(panelFlags.symProps);
  ui->actViewStatBar->setChecked(panelFlags.statBar);
  ui->actViewTbar->setChecked(panelFlags.toolbars);
  symIpDock->setVisible(panelFlags.symBrowser && !symBrowserBarred);
  symPropsDock->setVisible(panelFlags.symProps);
}

void MainWin::saveOutputHeight() const {
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));
  settings.setValue(kOutputHeightKey, outputHeight);
  settings.endGroup();
  settings.sync();
}

void MainWin::saveViewerRect() const {
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));
  settings.setValue(kViewerRectKey, viewerRect.toString());
  settings.endGroup();
  settings.sync();
}

void MainWin::logPanelFlags(const char *when) const {
  // The flags as SAVED, and -- where they differ -- what the View menu
  // shows right now.
  qInfo("Layout %s (pid %lld): browser=%d props=%d statbar=%d toolbars=%d "
        "(menu now: browser=%d props=%d)",
        when, static_cast<long long>(QCoreApplication::applicationPid()),
        panelFlags.symBrowser ? 1 : 0, panelFlags.symProps ? 1 : 0,
        panelFlags.statBar ? 1 : 0, panelFlags.toolbars ? 1 : 0,
        ui->actViewSymIpBrwsr->isChecked() ? 1 : 0,
        ui->actViewSymProps->isChecked() ? 1 : 0);
}

void MainWin::restoreLayout() {
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));

  // Each value is applied only if it was actually saved, so a first run
  // -- or a settings file from before this existed -- keeps the defaults
  // rather than having them replaced by empty state.
  const auto restoreBytes =
      [&settings](const char                                    *key,
                  const std::function<void(const QByteArray &)> &apply) {
        const QByteArray bytes = settings.value(key).toByteArray();
        if (!bytes.isEmpty()) apply(bytes);
      };

  // Never maximized -- see restoreWindowGeometry().
  restoreBytes(kMainGeometryKey, [this](const QByteArray &b) {
    sch::app::restoreWindowGeometry(this, b);
  });
  restoreBytes(kMainStateKey, [this](const QByteArray &b) { restoreState(b); });

  // restoreState() may have shown the Components toolbar while a symbol
  // is in this window: what it restored is kept for a schematic.
  if (compTbar != nullptr && compBarred) {
    compBarShown = !compTbar->isHidden();
    compTbar->setVisible(false);
  }
  if (compBarred) {
    arrangeBarShown = !ui->arrangeTbar->isHidden();
    ui->arrangeTbar->setVisible(false);
  }

  // Where the waveform viewer last was, in screen pixels.
  viewerRect =
      ipcmsg::Rect::fromString(settings.value(kViewerRectKey).toString());

  // The Output panel's height for when it is next shown. The panel
  // itself starts hidden whatever was saved -- see installDocView().
  {
    bool      ok     = false;
    const int height = settings.value(kOutputHeightKey).toInt(&ok);
    if (ok && height >= kMinOutputHeight) outputHeight = height;
  }

  // Through the ACTIONS, not the panels directly, so the View menu's
  // checkmarks and the panels cannot disagree -- the toggled() handlers
  // do the showing and hiding.
  const auto restoreCheck = [&settings](const char *key, QAction *act) {
    const QVariant value = settings.value(key);
    if (value.isValid()) act->setChecked(value.toBool());
  };

  // What the FILE says, logged before anything is applied -- with the
  // "restored" line below, a mismatch shows whether the file or the
  // restore was wrong. See the WATCH item in the checkpoint.
  qInfo("Layout read (pid %lld): browser=%s props=%s statbar=%s "
        "toolbars=%s",
        static_cast<long long>(QCoreApplication::applicationPid()),
        qPrintable(settings.value(kShowSymBrowseKey).toString()),
        qPrintable(settings.value(kShowSymPropsKey).toString()),
        qPrintable(settings.value(kShowStatBarKey).toString()),
        qPrintable(settings.value(kShowToolbarsKey).toString()));

  restoreCheck(kShowSymBrowseKey, ui->actViewSymIpBrwsr);
  restoreCheck(kShowSymPropsKey, ui->actViewSymProps);

  // restoreState() above may have shown or hidden a dock WITHOUT the
  // action changing -- setChecked() to the value it already has emits
  // nothing -- leaving the menu tick and the panel disagreeing. The
  // actions are the truth; the docks are made to match.
  symIpDock->setVisible(ui->actViewSymIpBrwsr->isChecked() &&
                        !symBrowserBarred);
  symPropsDock->setVisible(ui->actViewSymProps->isChecked());

  // The docks may have come back on other sides.
  updtPanelIcons();

  restoreCheck(kShowStatBarKey, ui->actViewStatBar);
  restoreCheck(kShowToolbarsKey, ui->actViewTbar);

  settings.endGroup();

  capturePanelFlags();
  logPanelFlags("restored");

  // From here on, a toggle is saved as it happens.
  panelSaveLive = true;
}
