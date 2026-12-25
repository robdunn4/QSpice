#pragma once

#include <QDateTime>
#include <QHash>
#include <QIcon>
#include <QKeySequence>
#include <QList>
#include <QMainWindow>
#include <QMessageBox>
#include <QPointF>
#include <QPointer>
#include <QStringList>

#include <functional>
#include <memory>

#include <DiagReport.h>
#include <ErrorDlg.h>
#include <IpcMsg.h>
#include <IpcViewer.h>
#include <SchItemRect.h>
#include <SchRecordRules.h>

#include "AppInstances.h"
#include "Arrange.h"
#include "ColorPrefsDlg.h"
#include "InputPrefs.h"
#include "OpPoint.h"
#include "SchView.h"
#include "ShortcutsDlg.h"

#include <SpiceDirectives.h>

namespace Ui {
class MainWin;
}

class QCloseEvent;
class QGraphicsItem;
class QLabel;
class QDockWidget;
class QKeyEvent;
#include <ItemTree.h>

class QMenu;
namespace sch::render {
class SchItemBase;
class SchItemComp;
} // namespace sch::render
class ComponentBar;
namespace SchBuiltIns {
struct Group;
}
class QSplitter;
class QStackedWidget;
class QTimer;
class QUndoStack;

namespace sch::link {
class IpcSimRun;
struct NetlistDependents;
} // namespace sch::link
namespace AppInstances {
struct Request;
}
namespace DllBlock {
struct Info;
}
namespace DllTools {
struct Settings;
}
namespace sch::output {
class SchPrint;
}
class OutputPnl;
class BomWin;
class SymPropsPnl;
class SymIpPnl;
class SymPreview;
class TextViewWin;

namespace SchClpbrd {
struct ClipContent;
}

// Top-level application window. Menu bar, actions, and the four grouped
// dockable toolbars (one per top-level menu) are defined declaratively in
// MainWin.ui and accessed through `ui`. Everything driven by runtime
// state — the splitter/panel layout, the document host, the output
// panel, and the status bar — is built here in code.
//
// ONE DOCUMENT PER WINDOW, and one window per process, as QSpice runs one
// QUX.exe per schematic. Opening or creating another document starts a
// new instance unless this window's own document is untitled and
// untouched -- see canReuseWindow() and AppInstances.
//
// Layout:
//
//   symIpDock      (left dock)   SymIpPnl    -- symbol & IP browser
//   symPropsDock   (right dock)  SymPropsPnl -- symbol properties grid
//   central widget: innerVertSplitter
//     |- docHost                             (the one schematic/symbol/ASCII
//     view)
//     `- OutputPnl                           (hidden by default)
//
// The side panels are QDockWidgets, as QSpice's are: they float, dock,
// and are remembered by saveState() along with the rest of the layout.
// Because they take the full height of their sides, the output panel
// sits between them rather than extending under either.
class MainWin : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWin(QWidget *parent = nullptr);
  ~MainWin() override;

  // Applies the command line, BEFORE the window is shown.  It was read
  // and checked in main() (AppInstances::parseStartArgs()).
  // Returns false when this instance should exit without appearing --
  // the file is open elsewhere and the user chose to bring that window
  // to the front instead.
  bool startWith(const AppInstances::StartArgs &args);

  // The Preferences folder can't be written (`reason`; empty: it can):
  // Said once while any QSchEdit is running, not in every window.
  void reportSettingsProblem(const QString &reason);

protected:
  // How many unsaved changes, as a sentence: "This file has 3 unsaved
  // changes." -- or no number where none is meaningful.
  static QString unsavedChangesText(const QUndoStack *stack);

  // The one question about unsaved changes, worded for its purpose:
  //   Revert  "... Are you sure that you want to revert?"  Revert/Cancel
  //   Close   "... Do you want to save them before closing?"
  //           Save/Discard/Cancel
  // Cancel is the default. Returns Save, Discard (Revert's answer too)
  // or Cancel -- anything but an explicit choice is Cancel.
  enum class UnsavedAsk { Revert, Close };
  QMessageBox::StandardButton askUnsaved(const SchView *view,
                                         UnsavedAsk     purpose);

  // The "records left out" notice -- after a load, and after a Revert that
  // reads the file again.  A copy of the file at `path` is kept for a
  // report.
  void warnOmitted(const QString                                &path,
                   const QList<sch::core::recordrules::Omitted> &omitted);

  // A failure's message (ErrorDlg) over this window -- after the window
  // is shown, if it is not yet (a file that failed from the command
  // line).
  void showFailure(const sch::app::errordlg::Message &message);

  // Save Diagnostic Report... in a failure's message: The report, its
  // save dialog in the folder of `failedPath` (the file that failed) or,
  // if none, reportFolder().  `documentOff`: This window's document is
  // not what failed (an open that failed), so it starts unchecked.
  std::function<void()> reportAction(const QString &failedPath,
                                     bool           documentOff);

  // An open that failed: Logged, a copy kept, and the message -- in this
  // window, which is left as it was (Robert, 2026-12-18).
  void reportOpenFailure(const QString &path, const QString &error, int line);

  // Answers other instances' "is this file open here?" -- see
  // AppInstances -- and takes the simulator's and QPOST's messages --
  // see sch::link::ipcmsg and simMessage(). Later, the viewer's too.
  bool nativeEvent(const QByteArray &eventType, void *message,
                   qintptr *result) override;

  bool eventFilter(QObject *watched, QEvent *event) override;

  // Whether `keyEvent`, arriving at `watched`, is a SELECTION command's
  // shortcut (Cut, Copy, Paste, Rotate, Mirror) pressed somewhere in this
  // window other than the schematic -- see eventFilter().
  bool selKeyOutsideView(const QObject   *watched,
                         const QKeyEvent *keyEvent) const;

  // The schematic's LIVE MODE -- a tool, floating content, pin, port or
  // attribute placing, a text edit -- ended before anything but its own
  // input (SchViewInteract::endLiveMode(); Robert, 2026-11-19):
  //
  //   endLiveForPress()     a mouse press at `watched`, anywhere in this
  //                         window outside the schematic: a pane, the
  //                         menu bar, the toolbar, a splitter, a dock's
  //                         title. A text edit is committed.
  //   endLiveForShortcut()  `act`'s shortcut, unless keepsLiveMode(). A
  //                         text edit stays open: its keys are its own.
  //   endLiveForMenu()      a top-level menu opening, by mouse or by
  //                         keyboard. A text edit is committed.
  //   keepsLiveMode()       the view's own commands: zoom, the grid and
  //                         display toggles, the panes; Ctrl+R/M when
  //                         they turn what is live
  void endLiveForPress(const QObject *watched);
  void endLiveForShortcut(const QAction *act);
  void endLiveForMenu(const QObject *watched);
  bool keepsLiveMode(const QAction *act) const;
  void closeEvent(QCloseEvent *event) override;

  // A palette change -- light to dark or back -- redraws the painted
  // toolbar icons.
  void changeEvent(QEvent *event) override;

  // Files dropped from Explorer, opened as File > Open would -- see
  // openFiles(). Drops are accepted on the canvas ONLY, which decides
  // what may be dropped -- see SchView::FileDrop.
  void openDroppedFiles(const QStringList &paths);

  // Window geometry, splitter positions and panel visibility, kept in
  // the [Windows] section of the settings file so the layout survives
  // between runs.
  void saveLayout() const;
  void restoreLayout();

  // Just the View-menu panel flags -- not Output, which is never
  // restored -- written shortly after one is toggled, so a session that
  // never reaches closeEvent() still keeps them. Not while restoring
  // (the values just read) or closing.
  //
  // Writes panelFlags, NOT the actions' current state: Qt itself hides
  // the docks at times -- closing the window, applying a restored state
  // at the first show -- and that must not be recorded as the user's
  // choice.
  void savePanelFlags() const;

  // A View-menu or panel Hide change made BY THE USER (`triggered`):
  // panelFlags taken from the actions, and saved.
  void onUserPanelChange(QAction *act);

  // panelFlags <- the View actions, and the reverse (the latter for a
  // close that was canceled after Qt had already hidden the docks).
  void capturePanelFlags();
  void applyPanelFlags();

  // The Output panel's height, alone -- see onSplitterMoved().
  void saveOutputHeight() const;

  // One log line with the flags as SAVED (panelFlags), tagged with the
  // process id -- a WATCH item: panels have been seen missing after a
  // restart.
  void logPanelFlags(const char *when) const;

protected slots:
  // The toolbar's New: asks which kind (NewFileDlg), as QSpice does.
  void onNew();
  void onNewSch();
  void onNewSym();
  void onNewAsciiFile();
  void onOpen();
  void onDocChanged();
  void onCursorPosChanged(QPointF scenePos);
  void onTglOutputPnl(bool visible);

  // Gives the Output panel, when shown, its remembered height --
  // within what the window has room for.
  void applyOutputHeight();

  // The user dragged the split: the Output panel's height is kept, and
  // saved at once (one key -- other instances share the file).
  void onSplitterMoved();
  void onTglStatBar(bool visible);
  void onTglTbars(bool visible);
  void onAbout();

  // Help > Save Diagnostic Report... (Robert, 2026-12-17): What this
  // window can put in a report -- see sch::app::report.
  void                          onSaveDiagReport();

  // Preferences > Preferences... (step 2a; Robert, 2026-12-21): The
  // dialog, then the settings it saved used here and in the other
  // windows -- see applyPrefsChanged().
  void                          onPreferences();
  QList<sch::app::report::Item> diagReportItems(bool documentOff = false) const;
  void saveDiagReport(const QString &folder, bool documentOff);

  // Where the report's save dialog starts (Robert, 2026-12-18): The
  // document's folder; if it has none, that of the last file that failed
  // to open here; if neither, the working folder (Robert, 2026-12-21).
  QString reportFolder() const;

  // Help > QSchEdit Help, and F1 anywhere (SchApp's F1Filter, which also
  // takes it inside dialogs): the help page for `helpId` -- the context's
  // (contextId()) -- in the web browser. Pages by help ID: helpPage().
  void           onHelp();
  void           showHelp(const QString &helpId);
  static QString helpPage(const QString &helpId);
  void onZoomToFit();
  void onZoomIn();
  void onZoomOut();
  void onUndo();
  void onRedo();
  void onRevert();
  void onSave();
  void onSaveAs();
  void onTglShowGrid(bool visible);
  void onTglRawText(bool on);
  void onCut();
  void onCopy();
  void onPaste();
  void onAddWire();
  void onAnnotTool();

  // Associated Pin, from a symbol graphic's menu: SymPinAssocDlg, then
  // one undo step. `record` is `graphic`'s node.
  void onAssocPin(SchView *view, QGraphicsItem *graphic, const NodePtr &record);

  // One slot for every menu entry that has no implementation yet. It
  // reads the action's own text, so adding a stub is a single connect
  // and there is no per-action handler to find and delete later.
  void onNotImplemented();

  // Symbol > Copy Symbol to Clipboard: the whole symbol, as QSpice's
  // command of the same name copies it (SchClpbrd::copySymbolToClpbrd()).
  void onSymCopyToClipboard();

  // Add Hierarchical Entry (Ctrl+H): the kind chosen (HierEntryDlg), then
  // the new block floats under the pointer and drops with a click.
  void onAddHierEntry();

  // View > Netlist, via QUX.exe in the background.
  void onViewNetlist();

  // Draw Graphical Annotation > Image (also on the canvas menu): a
  // picture file, placed as an image rect that follows the cursor.
  void onInsertImage();

  // File > Print: the Print dialog (with its live preview), the ONLY way to
  // print -- see SchPrint.
  void onPrint();

  // File > Export as SVG -- see SchPrint::exportSvg().
  void onExportSvg();

  // Edit > Copy Bitmap to Clipboard: what the view shows, as it would
  // print -- see SchViewBase::visibleImage().
  void onCopyBitmap();

  // Edit > Align and Distribute (Arrange.h): The selected
  // components in the active view, as one undo step.
  void onArrange(arrange::Op op);

  // The Arrange actions with their ops, for wiring, icons and enabling.
  QList<QPair<QAction *, arrange::Op>> arrangeActs() const;

  // View > Hide Reference Designators, applied to the document shown --
  // when toggled, and when a document is put in the window. Not saved.
  void applyRefDesHidden();
  void applyTextAnchorsMarked();

  // File > Open in Explorer: the document's folder, with the file
  // selected. Enabled only for a document that has a file -- see
  // updtPathActs().
  void onOpenInExplorer();
  void updtPathActs();

  // What QUX is to netlist: empty when the document is saved and
  // unchanged (QUX reads the file), otherwise exactly what Save would
  // write. False, after telling the user why under `caption`, when there
  // is nothing to netlist.
  bool contentForQux(SchView *view, const QString &caption,
                     QByteArray &content);

  // Before a netlist: the hierarchical child sheets open in OTHER
  // windows with unsaved changes (NetlistDeps). With none, returns true
  // and changes nothing. Otherwise asks: save them first, netlist from
  // temporary copies of them -- `content` then becomes the top sheet's
  // copy and `deps` the copies below it -- or cancel. False when the
  // netlist should not go ahead.
  bool prepareDependents(SchView *view, const QString &caption,
                         QByteArray                   &content,
                         sch::link::NetlistDependents &deps);

  // Another instance's request (AppInstances::parseRequest()): the answer
  // its SendMessage returns.
  qintptr answerInstanceRequest(const AppInstances::Request &request);

  // Run Simulation, F5 -- or, while one is running, Abort. See IpcSimRun.
  void onRunSim();

  // The Run action as "ready" (green) or "click to abort" (red).
  void showRunState(bool running);

  // Edit > Add Ground shows G.qsch's hotkey as its key, which inserts
  // the same ground. A LABEL only: The key is the hotkey's command.
  // Shown only while G.qsch has a key, and only while the command has
  // no shortcut of its own, which the menu then shows instead. Called
  // wherever shortcuts change.
  void updtGroundLabel();

  // Paints the two Run icons -- QSpice's green power button, and the
  // same in red for Abort.
  void createRunIcons();

  // Paints the icons with no standard equivalent: Add Wire (the wire
  // cursor's picture), Ground, Net Name, Text and Bus Tap (after
  // QSpice's), and Show Grid.
  void createToolIcons();

  // The drawing tools' icons -- each shape in the graphics annotation
  // color, Comment's "a" in the comment color, Image -- from the color
  // preferences (Robert, 2026-11-20). Made with the tool icons, and again
  // whenever those colors change. See ToolIcons.
  void updtDrawIcons();

  // The panel toggles' icons -- Symbol & IP Browser, Symbol Properties,
  // Output -- each showing the side its panel is docked on. Again
  // whenever a panel is docked somewhere else.
  void updtPanelIcons();

  // One window message from the simulator, QPOST or the viewer. True if
  // it was one of theirs, with `result` set.
  bool simMessage(unsigned msg, quint64 wParam, qint64 lParam, qintptr *result);
  bool viewerMessage(unsigned msg, quint64 wParam, qint64 lParam,
                     qintptr *result);

  // Posts to the simulator's window -- the viewer's pause, resume and
  // clear, relayed.
  void postToSim(unsigned msg, quint64 wParam) const;

  // The waveform viewer for `qraw`: the open one told to reopen, or a
  // new one launched.
  void showViewer(const QString &qraw, qint64 simPid);

  // Tells the viewer to stop marching (0x8414): at the start of a rerun,
  // and when a run is aborted or fails -- never when one completes (see
  // onRunSim()). A viewer launched moments ago has not checked in yet and
  // cannot be told: it is then told when it does (viewerOwesSimDone).
  void tellViewerSimDone();

  // Where a new viewer opens: where the last one was, if that is still
  // on a screen; otherwise over this window.
  sch::link::ipcmsg::Rect viewerLaunchRect() const;

  // The viewer moved or closed: its rectangle kept and saved.
  void storeViewerRect(const sch::link::ipcmsg::Rect &rect);
  void saveViewerRect() const;

  // View > Reopen Waveform Viewer: the open one to the front, or the
  // last .qraw in a new one.
  void onReopenViewer();

  // A run's `qraw` and the .qopraw beside it, recorded in runFiles if
  // they exist and were written since the run started.
  void recordRunFiles(const QString &qraw);

  // Deletes the runFiles that still exist; one that cannot be deleted
  // (still open somewhere) is logged and left.
  void deleteRunFiles();

  // The .qraw a reopened viewer shows: this window's last run's, or the
  // one beside the saved schematic. Empty when there is neither.
  QString viewerQrawPath() const;

  // `qraw` exists and holds at least one data point -- not just its
  // header (see IpcSimRun::qrawDataOffset()).
  static bool qrawHasData(const QString &qraw);

  // Reopen Waveform Viewer enabled only when it can do something: a
  // viewer is open (to the front), or there is no run in progress and
  // viewerQrawPath() has data. Rechecked when the document's file
  // changes, a run starts or ends, the viewer opens, checks in or
  // closes, the View menu opens and the program becomes active.
  void updtReopenViewerAct();

  // The viewer's own File menu, carried out here (Appendix I,
  // 0x8407-0x840D).
  void onViewerFileCmd(unsigned msg, quint64 wParam);
  void onOpenDemo();

  // --- Interactive BOM (BomWin) ---
  //
  // Tools > Interactive BOM and its toolbar button: opens this window's
  // BOM, or brings it forward. Its shortcut works in the BOM too, where it
  // brings this window forward -- so one key switches between the two.
  void onInteractiveBom();

  // The toolbar shows the command as text, "BOM" (its icon text): it has
  // no icon.
  void showBomButtonText();

  // Whether the document holds a component -- what Interactive BOM and
  // Renumber References need.
  bool hasComponents() const;

  // The canvas context menu, assembled from the same QActions the menu
  // bar uses so shortcuts and enabled state stay in one place.
  void onSchContextMenu(const QPoint &globalPos);

  // Context menu for whatever element was right-clicked. Built from the
  // same actions as the Edit menu, so it carries their shortcuts and
  // enabled state.
  void onElementContextMenu(const QPoint &globalPos);

  void onDelete();

  // Debug builds only: the top-level Debug menu -- Dump Connectivity (see
  // SchConnDump) and Re-Anchor Nets (temporary).
  void addDebugMenu();

  void onDumpConnectivity();
  void           onReAnchorNets();
  void onRotateCcw();
  void onRotateCw();
  void onMirrorX();

  // Do Not Stuff (Disable Block, for a block) and Stuff with Jumper, on
  // the component's right-click menu and by their keys (Robert,
  // 2026-12-25).  Each toggles, as one undo step, the ONE selected
  // component's stuffing -- only when the right-click menu would offer
  // it, so the key and the menu agree; otherwise a status-bar note says
  // what to select.
  void onDoNotStuff();
  void onStuffWithJumper();
  void pollCapsLockState();

protected:
  void applyFallbackIcons();
  void applyShortcutOverrides();
  void createCentralWidgets();
  void createStatBar();
  void connectSignals();

  // The window's one document, or null.
  SchView *activeView() const { return docView; }
  // The symbol browser's preview when the mouse is over it, else null --
  // the zoom commands act on it then.
  SymPreview *hoveredSymPreview() const;

  // Puts a new SchView of the given type into this window, REPLACING the
  // current one (callers check canReuseWindow() first). Returns it.
  SchView *installDocView(SchView::DocType docType, const QString &label);

  // A new, untitled document of the given type, in this window.
  void newDoc(SchView::DocType docType);

  // File > New: here if canReuseWindow(), otherwise in a new instance.
  void newDocOrSpawn(SchView::DocType docType);

  // A whole symbol on the clipboard (Copy Symbol to Clipboard, QSpice's or
  // QSchEdit's), for a symbol window that is not new and untouched: Asks,
  // then opens it as a new symbol (openAsNewSymbol()).
  void offerAsNewSymbol(const NodePtr &symbol);

  // `symbol` as a new, untitled symbol: In this window if it can be
  // reused, else a new one (-new sym -from <temp file>).
  void openAsNewSymbol(const NodePtr &symbol);

  // A whole symbol pasted into a symbol window that is new and untouched,
  // or an autogenerated one filling or replacing a symbol: The document
  // becomes that symbol, as one undo step (`undoText`, by default "Paste
  // Symbol").  The document keeps its file path.
  void pasteSymbolInto(SchView *view, const NodePtr &symbol,
                       const QString &undoText = QString());

  // Paste's picture:  An SVG, a picture's own file bytes, or a bitmap --
  // in that order (SchClpbrd::ClipContent).  Files copied in File
  // Explorer go to dropContent().
  void pasteImage(SchView *view, const SchClpbrd::ClipContent &content);

  // SPICE model text pasted, or one file of it dropped
  // (ModelText::isModelText()): The Autogenerate Symbol dialog asks.
  // `fileName` is empty for the clipboard, whose whole text is embedded
  // in a block as QSpice embeds it.
  //   Schematic  Yes places the symbol's component and No the text as a
  //              comment, following the pointer.
  //   Symbol     Yes fills or replaces the symbol (autoSymbolInto()).
  //              No abandons it (Robert, 2026-12-13).
  void autogenerateSymbol(SchView *view, const QString &text,
                          const QString &fileName);

  // A component or comment from autogenerateSymbol(), following the
  // pointer as Paste places.
  void placeAutoElement(SchView *view, const NodePtr &element,
                        const QString &undoText);

  // An autogenerated symbol in a symbol window: Filled in where it is
  // if nothing is drawn, keeping a name the document already has; else
  // asks whether to open it as a new symbol or replace this one.
  void autoSymbolInto(SchView *view, const NodePtr &symbol);

  // Several files of model text dropped or pasted: Each in a read-only
  // text window to copy from, as QSpice shows them.
  void openModelTextWindows(const QStringList &paths);

  // Files dropped that are not schematics or symbols
  // (SchView::contentDropped()), or copied in File Explorer and pasted:
  // As SchClpbrd::filesUse() finds them, by their contents.  One picture
  // is placed; one file of model text goes to autogenerateSymbol(); and
  // several of model text open in text windows.  `title`: For the
  // messages, "Drop" or "Paste".
  void dropContent(SchView *view, const QStringList &paths,
                   const QString &title);

  // Pictures about to be placed: BMP and TIFF converted to PNG if [Files]
  // ConvertToPng says so, and clear areas blended with the canvas color
  // if BlendWithCanvas does; the status bar says how many converted.
  void convertNewPictures(QList<QPair<QByteArray, QSize>> &pictures);
  void notePictureFixes(const sch::render::SchItemRect::PictureFixes &fixes);

  // Tools > Compress Images: Enabled when the document has any picture
  // (pictureCount()).  Lists every one -- its size now and after -- with
  // Compress and Remove SVG boxes, and on Compress changes the checked
  // ones in one undo step; then says what it did (Robert, 2026-12-15).
  QAction *actCompressImages = nullptr;
  int      pictureCount() const;
  void     onCompressImages();

  // Makes the new symbol document the one in `tempPath`, a file written
  // by openAsNewSymbol(), and deletes the file.  Unsaved, untitled.
  void newSymFrom(const QString &tempPath);

  // Whether a new or opened document may take this window's place
  // rather than getting a new window: only while the window is untouched
  // SINCE STARTUP -- started plainly (no file, no -new), its untitled
  // document never edited, and not yet reused. The first New or Open
  // that reuses it marks it used (windowUsed), so everything after gets
  // a window of its own.
  bool canReuseWindow() const;

  // The extension a document of this kind saves as -- ".qsch", ".qsym",
  // ".txt" -- shown in an untitled document's title, "Untitled (.qsch)".
  static QString docExtension(SchView::DocType docType);

  // Starts another instance with these arguments, offset from this
  // window.
  bool spawnInstance(QStringList args) const;

  // If another instance has path open, asks whether to bring that window
  // to the front (the default), open another copy, or cancel. Returns
  // true when there is nothing more to do here: brought forward, or
  // canceled (also Escape and the title bar's X).
  bool checkOpenElsewhere(const QString &path, QWidget *dlgParent);

  // The same question, for one of several files being opened: with
  // `offerAll`, an "Apply to all" check, whose answer comes back in
  // `toAll`.
  enum class OpenElsewhere { BringToFront, OpenCopy, Cancel };
  OpenElsewhere askOpenElsewhere(const QString &path, QWidget *dlgParent,
                                 bool offerAll, bool &toAll);

  // Several files at once -- File > Open's selection, or a drop: past
  // [Files] DropConfirmCount, asked first. Each file open elsewhere asks
  // the question above ("Apply to all" when more than one is); the first
  // of the rest loads here if this window is free, the others each get a
  // window of their own.
  void openFiles(const QStringList &paths);
  // File > Open and Open Recent: the "already open elsewhere?" check,
  // then this window if it is free, otherwise a new instance.
  //
  // `demo`: a QSpice demo, from File > Open Demo -- see onOpenDemo().
  //
  // `asked`: the check has been made, and answered "open another copy".
  void openFile(const QString &path, bool demo = false, bool asked = false);

  // Parses path into THIS window, replacing its document. Records the
  // path in the recent list on success; reports and returns false on a
  // parse failure.
  //
  // `demo`: a QSpice demo. It is marked as one (its first Save is a Save
  // As), and it is NOT recorded in the recent list -- it joins the list
  // once saved somewhere of the user's own.
  bool loadFile(const QString &path, bool demo = false);

  // File > Open by the file's extension (Robert, 2026-12-05): a .qsch or
  // .qsym is left to openFile() -- false; a text file (textSuffixes())
  // opens in the editor for text files; anything else is refused with a
  // message. True when handled here.
  bool openByExtension(const QString &path);

  // Opens the text file `path` in the editor for text files (Preferences
  // > Compilers and Editors), saying so if it cannot.
  void openInTextEditor(const QString &path);

  // The Startup folder -- see Prefs::startupFolder().  Created if it is
  // missing (Robert, 2026-12-21); if it can't be, the stock
  // Documents\QSchEdit\Projects, and failing that Documents.
  QString startupFolder() const;

  // This window's working folder (Robert, 2026-12-21): Where dialogs
  // offering a place for a NEW file start -- Save As for an untitled
  // document, File > Open, exports of an untitled schematic, and the
  // diagnostic report's last resort.  Not kept between sessions.
  //   - At start: The Startup folder; the starting window's (-folder)
  //     for a window started from another; then a file it starts with.
  //   - Set by opening or saving a schematic or symbol here.  Not by a
  //     demo, an export, or a text file sent to the editor.
  // Files that belong to a saved schematic (PDF, SVG, BOM, C++ template)
  // still go beside it.
  QString workingFolder;

  // workingFolder, or the Startup folder if it has gone since.
  QString dialogFolder() const;

  // After a schematic or symbol at `path` is opened or saved here.
  void setWorkingFolderFrom(const QString &path);

  // Clears and repopulates menuOpenRecent from prefs.recentFiles() --
  // called once at startup (after prefs.load()) and again after every
  // successful openFile(), since the list changes each time.
  void rebuildRecentFilesMenu();

  // Opens a recent-list entry, offering to forget it when the file is
  // no longer there.
  void openRecentFile(const QString &path);

  // Enables/disables actions that only apply to schematic documents,
  // based on the currently active tab's document type. Symbol-specific
  // action gating is TBD until symbol-mode menu behavior is specified.
  void updtActsForCurrTab();

  // STUB: real Save goes here once QParser2-backed file I/O exists —
  // write view's content and call its undoStack()->setClean() on
  // success, returning true. For now this persists nothing and always
  // returns false, so File > Save and the unsaved-changes prompt below
  // both correctly keep treating the document as unsaved.
  bool saveDoc(SchView *view);

  // The write behind Save, with no dialog: serializes the document to
  // its file, adds it to the recent list and marks it clean. False, with
  // the reason in `error`, if it could not be written. The view must
  // have a file path.
  bool writeDoc(SchView *view, QString &error);

  // Prompts for a path, then writes. Also the fallback when Save is
  // asked to write a document that has never had a file.
  bool saveDocAs(SchView *view);

  // Returns true if it's fine to proceed with closing/destroying view
  // (it wasn't dirty, the user chose to discard changes, or the user
  // chose Save and it actually succeeded). Returns false if the caller
  // should abort the close (user chose Cancel, or chose Save but
  // saveDoc() didn't actually save anything).
  bool confirmCloseTab(SchView *view);

  // Syncs Undo/Redo/Revert enabled state and Undo/Redo labels to the
  // active tab's QUndoStack. Called whenever the active tab changes and
  // whenever that tab's undo stack itself changes.
  void updtUndoRedoActs();

  // The commands that make no sense with nothing to act on: Save when
  // the document is unchanged (Save As stays); Print, Export SVG, Copy
  // Bitmap and Find when the schematic has no elements. Run with
  // updtUndoRedoActs() -- every change to the document, and a new active tab.
  void updtContentActs();

  // Grid settings (Prefs) are shared across all tabs, so toggling Show
  // Grid repaints every open tab, not just the active one.
  void refreshAllTabGrids();

  // Syncs Cut/Copy (selection-dependent) and Paste (clipboard-content-
  // dependent) enabled state to the active tab. Called on tab change,
  // whenever the active tab's scene selection changes, and whenever the
  // system clipboard's content changes.
  void updtEditActs();

  // Appends/removes the dirty-state marker (" *") on view's tab label
  // as its document's clean/dirty state changes, using the tab's
  // original label (stashed as a dynamic property when the tab is
  // created) so the base text is always reconstructed exactly.
  // "<document>[*] - <program>", with the modified marker.
  void updtWindowTitle();

  Ui::MainWin *ui = nullptr;

  Prefs prefs;

  // -- Central widgets / layout -----------------------------------------
  QSplitter   *innerVertSplitter = nullptr;
  QDockWidget *symIpDock         = nullptr;
  QDockWidget *symPropsDock      = nullptr;

  // Shows the selected component in the Symbol Properties pane -- or
  // clears it when the selection is anything else.
  void updtSymProps();

  // Lights up the pin or attribute whose row is selected in the
  // properties pane. A part already SELECTED shows its selection box, not
  // the mark -- but its box flashes (SelFlashTarget) for kPartMarkMs when
  // its row is clicked or reached with the arrow keys, to draw the eye;
  // the flash ends early if the pointer leaves the pane (Robert,
  // 2026-12-03).
  void onHighlightPart(const NodePtr &partNode);
  void highlightPart(const NodePtr &partNode, bool markSelected);
  void endPartMark();

  // A pin's or attribute's name double-clicked in the properties pane:
  // selected in the schematic -- see SchViewInteract::choosePart().
  void onPartChosen(const NodePtr &partNode, Qt::KeyboardModifiers mods);

  // A Symbol Properties edit, turned into an undo step.
  void onSymFieldEdited(const NodePtr &node, int field, const QString &oldValue,
                        const QString &newValue);

  // LOOKUP rebuild results (SchLookup.h) into the Messages console --
  // shown, with the first line in the status bar, when anything could not
  // be resolved or a pin count changed.
  void reportLookup(const QStringList &problems,
                    const QStringList &changed = QStringList(),
                    const QStringList &notes   = QStringList());

  // Hands keyboard focus back to the current schematic.
  void focusCurrView();

  // The context menu for a SYMBOL -- attributes, orientation, stuffing
  // -- which is not the generic element menu.
  // Opens a hierarchical block's schematic in another instance -- or
  // brings forward the one already showing it -- after a message if the
  // schematic cannot be found. From the symbol menu and a double-click.
  void openHierSchematic(sch::render::SchItemBase *comp, SchView *view);

  // Open Parent Schematic (canvas menu): back to the schematic this one
  // was entered from, if it is still open; otherwise the schematics
  // found to hold a block for this one (sch::core::hier::findParents()),
  // to open one of or to create a new parent -- see ParentSchDlg.
  void onOpenParent();

  // A new parent schematic: one block for this one, laid out by
  // sch::core::hier::parentSchematicText(), saved where the user chooses
  // (with a warning outside the folders searched for parents), then
  // opened in a new window.
  void createParentSch();

  // The selected component when the selection is that one component --
  // what the right-click menu is shown for -- or null.
  sch::render::SchItemComp *singleSelectedComponent() const;

  // A hierarchical or DLL block, which is disabled rather than not
  // stuffed and is never stuffed with a jumper.
  static bool isPortBlock(const sch::render::SchItemBase *comp);

  // Whether `comp`'s menu offers Stuff with Jumper: Two pins, not a
  // block, as QSpice offers it.
  static bool canStuffWithJumper(const sch::render::SchItemComp *comp);

  void showSymbolMenu(const QPoint &globalPos, sch::render::SchItemBase *comp,
                      SchView *view);

  // --- C++ DLL blocks (DllBlock, DllTools) ---

  // A DLL block's submenus on its symbol menu: C++ Interface, and the
  // Verilog and Berkeley Socket ones, which are not implemented.
  void addDllMenus(QMenu &menu, sch::render::SchItemBase *comp, SchView *view);

  // Compiles the block's .cpp, its messages in the Output pane's
  // Compile console -- cleared first if `clearFirst`. False unless the
  // .dll was built; the user has been told why.
  bool compileDll(const DllBlock::Info &info, bool clearFirst);

  // Before Run Simulation: the DLL blocks, through the hierarchy, whose
  // .dll is older than their .cpp. With none, or the check turned off,
  // true. Otherwise asks: compile them first, run anyway, or cancel.
  // False when the run should not go ahead.
  bool checkDllsBeforeRun(SchView *view);

  // DLL ports that are not complete (SchItemPin::portProblem()), checked
  // before a block's port definitions, template, or compile, and before
  // a run (Robert, 2026-12-11).  `comps` are components; any not a DLL
  // block are passed over.  The lines name the block, the pin, and what
  // is wrong.  True to go on: None were found, or the user chose to.
  QStringList incompletePorts(const QList<QGraphicsItem *> &comps,
                              const QString                &docPath) const;
  bool        confirmPorts(const QString &caption, const QStringList &lines,
                           const QString &goLabel);

  // Create C++ Template: the block's port declarations from QUX, a
  // template and its options chosen (CodeGenDlg, from the templates in
  // the CodeGen folders -- SchCodeGen), <name>.cpp written -- an existing
  // one only when the user agrees, kept as .bak -- and opened in the
  // chosen editor.
  void createCppTemplate(sch::render::SchItemBase *comp, SchView *view);

  // Opens the block's .cpp, written for `compiler` (its mark --
  // DllTools::markedCompiler() -- empty for none), in the editor set for
  // that code: DllTools::editorFor(). When that editor is not found,
  // chooseEditor() asks. A failure is reported in a box headed `caption`.
  void openDllSource(const DllBlock::Info &info, const QString &compiler,
                     const QString &caption);

  // The editor to use when `missing`, the one set for `compiler`'s code,
  // was not found: one the user picks from those found and allowed for
  // that code. Empty: do not open.
  QString chooseEditor(const DllTools::Settings &settings,
                       const DllBlock::Info &info, const QString &compiler,
                       const QString &missing, const QString &caption);

  // Rotate and Mirror (on the schematic's right-click menu only), and the
  // symbol canvas menu's own commands: added to the window, so their
  // shortcuts work with no menu entry on the menu bar.
  void             addOffMenuActs();
  QList<QAction *> orientActs() const;

  // Preferences > Keyboard Shortcuts' rows for commands on the canvas
  // right-click menus: The orientation commands above and the symbol
  // canvas menu's own.  Their keys are left for fillShortcutKeys().
  QList<ShortcutsDlg::Command> contextMenuCommands() const;

  // Each command's keys in both sets: Its override, else its default.
  // Also whether each kind of document has it (schOnlyActs, symOnlyActs).
  void fillShortcutKeys(QList<ShortcutsDlg::Command> &commands) const;

  // Preferences > Compilers and Editors: the editors and compiler
  // (DllToolsDlg), saved to the [Use] lines of the DLL tools' settings file.
  void onDllTools();

  // Preferences > Keyboard Shortcuts (ShortcutsDlg): every menu command's
  // shortcuts in schematics and in symbols, changeable; each Apply put
  // into effect, stored as overrides of the defaults ([SchematicShortcuts]
  // and [SymbolShortcuts] in the Input file -- Prefs), and announced to
  // the other instances, which re-read them.  One dialog at a time
  // across the instances: If another has it open, that window is
  // brought forward instead.
  void onKeyboardShortcuts();

  // Keyboard Shortcuts, from the menu (`over` null: modeless) or from
  // the Preferences dialog's Mouse and Keyboard page (`over`: That
  // dialog, which is modal, so Keyboard Shortcuts is shown modal over it).
  void openShortcutsDlg(QWidget *over);

  // Every command with its keys in both sets, as Keyboard Shortcuts and
  // the cheatsheet list them: The menus' commands, the right-click menus'
  // own, then the component hotkeys, the view's own keys, and the text
  // editor's.
  QList<ShortcutsDlg::Command> shortcutCommands() const;

  // Help > Keyboard Cheatsheet (Robert, 2026-12-23): The shortcuts in
  // effect, as a page (ShortcutsDlg::cheatsheetHtml()) written to
  // %TEMP%\QSchEdit_Keyboard_Cheatsheet.html and opened in the browser.
  void onKeyboardCheatsheet();

  // The .options `options` sets more than once with different values
  // (SpiceDirectives::conflicts()): Each listed on the Messages tab, and
  // the one summary line returned for the Simulation tab or the netlist
  // window.  Empty if there are none.
  QString
  reportOptionConflicts(const QList<sch::link::directives::Option> &options);

  // Preferences > Open Preferences Folder: The folder the settings files
  // are kept in (SchApp's settings::folder()), in Explorer.
  void onOpenPrefsFolder();
  // `allReset`: Reset All was used, so the component hotkeys kept for
  // files not loaded now go too.
  void applyShortcutChanges(const QList<ShortcutsDlg::Command> &commands,
                            bool                                allReset);

  // Every command's shortcuts again: its override, else its default --
  // after Prefs re-read them.
  void reapplyShortcuts();

  // --- The component hotkeys (Robert, 2026-12-25) ---
  //
  // Each built-in file is a command of the window's, schematics only:
  // Its key starts placing the file's first component, and again the
  // next.  A one-letter file name gives the default key, unless a
  // command has that letter by default (T.qsch and W.qsch: Add Text and
  // Add Wire).  The user's keys are [ComponentHotkeys] (Prefs).

  // Reads the built-ins folder (SchBuiltIns::load()), logging its
  // warnings, and makes the commands with their keys.
  void loadBuiltIns();

  // loadBuiltIns() again, with the browser and the Components toolbar
  // remade -- Reload Built-ins, or a new built-ins folder.  `announce`:
  // Tell the other instances to do the same.
  void reloadBuiltIns(bool announce);

  // One command per group, in builtInActs: Without an objectName, so the
  // menus' shortcut handling leaves them alone.
  void makeBuiltInActs();

  // The keys each group's command has: The user's, else its default.
  // A default key another command or the user's own hotkey has by now
  // is dropped, recorded as "none", and said in Messages -- once,
  // because of the record.
  void applyBuiltInKeys();

  // `group`'s default: Its letter, unless a command has it by default.
  QList<QKeySequence> builtInDefault(const SchBuiltIns::Group &group) const;

  // The schematic commands' keys, each with its command: As set now, or
  // `defaultsOnly`.
  QHash<QKeySequence, QAction *> schematicCommandKeys(bool defaultsOnly) const;

  // The group commands as Keyboard Shortcuts lists them, under
  // Component Hotkeys.  Id: kBuiltInIdPrefix and the file name.
  QList<ShortcutsDlg::Command> builtInCommands() const;

  // A group's command: Placing from the group, or the next of it.
  void onBuiltInHotkey(const QString &groupName);

  QList<QAction *> builtInActs;

  // The shortcut set this window's document uses: a symbol's, or a
  // schematic's (also with no document).
  Prefs::ShortcutSet shortcutSet() const;

  // Each command's built-in shortcuts in `set`.
  const QHash<QString, QList<QKeySequence>> &
  defaultShortcutsOf(Prefs::ShortcutSet set) const;

  // The symbol set's defaults: the schematic's, with QSpice's symbol
  // editor keys -- Arc Ctrl+A, Box Ctrl+B, Ellipse E, Line Ctrl+L, Pin
  // P, Text T, Triangle Ctrl+3, Zigzag Z, Undo Ctrl+Z, Redo Ctrl+Y --
  // given to those commands and taken from any other.
  void buildSymDefaultShortcuts();

  // Every command's shortcuts from shortcutSet(): its override, else its
  // default. Whenever the document changes kind.
  void applyShortcutSet();

  QPointer<ShortcutsDlg> shortcutsDlg; // while open

  // View > Netlist's window, while open: one per QSchEdit window.  View >
  // Netlist and its Refresh button make the netlist again into it, and a
  // simulation puts the netlist it ran into it (onRunSim()).
  QPointer<TextViewWin> netlistWin;

  // Every text window this window opened (netlist, symbol text,
  // connectivity), so they close with it.  Windows of their own, NOT
  // children: an owned window stays above its owner on Windows, which got
  // in the way of a netlist kept open beside the schematic (Robert,
  // 2026-12-10).  The BOM is made the same way.
  QList<QPointer<TextViewWin>> textWins;

  // A new text window, unowned, remembered in textWins.
  TextViewWin *newTextWin();

  // Preferences > Colors (ColorPrefsDlg). One at a time across
  // the instances: if another has it open, that one is brought forward.
  // While it is open this window is held: menus, toolbars (but for zoom,
  // and Abort during a run), panels and every shortcut but zoom and Abort
  // are off, and a click on the schematic picks the color to edit. OK
  // tells the other windows to reload; QSpice changes noticed meanwhile
  // are dealt with once it closes.
  void onColorPrefs();
  void enterColorPrefsMode();
  void leaveColorPrefsMode(int result);

  // Disabled while Color Preferences is open, and remembered so that
  // leaving puts it back as it was.
  void holdForColorPrefs(QWidget *widget);

  // Whether `act` still works while Color Preferences is open.
  bool allowedDuringColorPrefs(const QAction *act) const;

  // Whether `act` may run now: not while Color Preferences is open (zoom
  // and Abort aside), nor when the schematic refuses it
  // (SchView::allows()). The one place MainWin's event filter asks.
  bool commandAllowedNow(const QAction *act) const;

  // What `act` is, for the schematic's command policy.
  InteractController::Command commandOf(const QAction *act) const;

  QPointer<ColorPrefsDlg>               colorPrefsDlg;  // while open
  QList<QPair<QPointer<QWidget>, bool>> colorPrefsHeld; // to re-enable
  bool prefsReloadDeferred = false; // another window's Preferences, while
                                    // Themes was open

  // A theme's `values` applied to what is shown (Robert, 2026-12-24):
  // The style everything draws with and QSchEdit's own colors, the
  // schematic and the browser's preview remeasured and repainted, and the
  // toolbar's shape icons redrawn.  Themes' live preview calls it with
  // the values being edited.
  void applyTheme(const sch::app::themes::Values &values);

  // The user symbol folders, when Prefs has them different from those in
  // use: Loaded, and the browser rebuilt.
  void applyUserSymbolDirs();

  // The brief flash of a selected part's box -- see onHighlightPart().
  static constexpr int kPartMarkMs   = 600;
  QTimer              *partMarkTimer = nullptr;
  NodePtr              markedPart;

  // The status-bar message shown for the LOOKUP warning under the pointer
  // (SchView::hoverWarningChanged).
  QString lookupHoverMsg;

  // The Debug menu (Debug builds only), hidden for a symbol.
  QAction              *debugMenuAct      = nullptr;

  // Each menu command's built-in shortcuts, by objectName: as MainWin.ui
  // and the code that adds commands set them, before any override.
  QHash<QString, QList<QKeySequence>> defaultShortcuts;
  QHash<QString, QList<QKeySequence>> symDefaultShortcuts; // see above

  // Shortcuts set in code rather than MainWin.ui.
  void setDefaultShortcuts();

  // Copy the Port Definitions to the Clipboard: QUX's declarations for
  // the block, copied, then shown as QSpice shows them.
  void copyDllPortDefs(sch::render::SchItemBase *comp, SchView *view);

  // --- Cross-probing (SchProbe, OpPoint) ---

  // The operating point the last run left: <schematic>.qopraw, beside
  // the last .qraw -- or beside the schematic, from an earlier session.
  // Empty when there is neither.
  QString opRawPath() const;

  // The hover tooltip for `candidates`: the first the .qopraw has, as
  // "V(n01)=454.545mV". Empty if it has none of them.
  QString probeTooltip(const QStringList &candidates);

  // A click: the first of `candidates` the open waveform viewer can
  // plot, plotted -- see IpcViewer::canPlot(). Nothing without a viewer;
  // a status-bar note when it has none of them.
  void probePlot(const QStringList &candidates);

  // A DLL feature not implemented yet, and how to get its files from
  // QSpice meanwhile: `menuName` is QSpice's submenu holding it.
  void showDllUnimplemented(const QString &feature, const QString &menuName);

  SymIpPnl       *symIpPnl    = nullptr;
  SymPropsPnl    *symPropsPnl = nullptr;

  // This window's BOM, made the first time it is asked for and kept --
  // hidden when closed -- so its size, sort and settings last as long as
  // the window. A top-level window of its own, NOT owned by this one:
  // an owned window always stays in front of its owner, and switching
  // to the schematic must be able to put it behind. Closed and deleted
  // with this window.
  BomWin         *bomWin      = nullptr;
  QStackedWidget *docHost     = nullptr;
  SchView        *docView     = nullptr; // the one document

  // Set once this window has been reused by File > New or Open, or when it
  // was started for a document (a file, or -new): from then on it is not
  // "untouched since startup" -- see canReuseWindow().
  bool windowUsed = false;

  // The last file that failed to open in this window, for reportFolder().
  QString lastFailedPath;

  // Panel flags are saved on toggle only between the end of
  // restoreLayout() and the start of closeEvent().
  bool panelSaveLive = false;

  // Which panels the window shows, as last chosen -- see panelFlags.
  struct PanelFlags {
    bool symBrowser = true;
    bool symProps   = true;
    bool statBar    = true;
    bool toolbars   = true;
  };

  // The preferences read again and used: Colors and sizes the drawing
  // takes from Prefs, the recent list's length, and a redraw.  This
  // window's grid stays as View > Show Grid has it.  `announce`: Tell
  // the other windows too (false when one of them told this one).
  void applyPrefsChanged(bool announce);

  // What the drawing can't read from Prefs itself, from `prefs` as it is
  // now, and a redraw: After a reload, and for the Colors dialog's live
  // preview of QSchEdit's own colors.
  void applyPrefsToDrawing();

  // Prefs::dragThreshold() into QApplication::startDragDistance(), which
  // every press-or-drag decision reads -- or Windows' own distance back
  // when it is 0.
  void applyDragThreshold();

  // The panels new windows start with, as saved in QSchEdit_State.ini,
  // and saving them -- for the Preferences dialog's Startup page.
  PanelFlags savedPanelFlags() const;
  void       savePanelFlags(const PanelFlags &flags);

  // The panel flags as the USER last set them -- read at restore, taken
  // from the View actions only on a user change (onUserPanelChange). A
  // dock Qt hides on its own is shown again while these say so.
  PanelFlags panelFlags;
  OutputPnl *outputPnl = nullptr;

  // Help > Save Diagnostic Report... -- made in code, after the .ui's Help
  // entries.
  QAction *actDiagReport = nullptr;

  // The Output panel's height when shown: the user's last, saved.
  int outputHeight = 250;

  // The symbol whose attribute label was last reported selected -- only
  // to tell when that changes. Never dereferenced.
  const QGraphicsItem *lastAttrSymbol = nullptr;
  const void          *lastPartNode   = nullptr; // ...and the selected part's

  // -- Simulation -----------------------------------------------------------
  sch::link::IpcSimRun *simRun = nullptr; // the run in progress, or null

  QIcon runIcon;
  QIcon abortIcon;

  // The block and component menus' Add Port and Add Attribute --
  // made with the tool icons, see createToolIcons().
  QIcon addPortIcon;
  QIcon addAttrIcon;

  // Text arrives eight bytes per message, one buffer per message number.
  sch::link::ipcmsg::TextBuf simStatusBuf;
  sch::link::ipcmsg::TextBuf simConsoleBuf;
  sch::link::ipcmsg::TextBuf postConsoleBuf;

  // The simulator's window, from its check-in; 0 until then.
  quintptr simHwnd = 0;

  // The simulator said it will launch the waveform viewer itself.
  bool simLaunchesViewer = false;

  // The viewer missed "stop marching": its run was aborted or failed
  // before the viewer launched for it had checked in. Sent at its
  // check-in.
  bool viewerOwesSimDone = false;

  // A viewer was launched and has not checked in yet: it is given the
  // simulator's window when it does -- see the check-in in viewerMessage().
  bool viewerNeedsSimHwnd = false;

  // Printer and page settings, kept for the session.
  std::unique_ptr<sch::output::SchPrint> schPrint;

  // The waveform viewer, kept across runs.
  sch::link::IpcViewer    viewer;
  sch::link::ipcmsg::Rect viewerRect; // last seen, in screen pixels
  QString                 lastQraw;

  // The schematic this one was entered from (-parent), if it was; empty
  // otherwise. See onOpenParent().
  QString                 parentSchPath;
  qint64                  lastSimPid = 0;

  // The .qraw and .qopraw files this window's runs wrote, deleted when
  // it closes if Prefs::autoDeleteRawFiles() -- see recordRunFiles().
  // runStartedAt: when the latest run started (a second early, for
  // file-time granularity).
  QStringList runFiles;
  QDateTime   runStartedAt;

  // How long a closing window waits for the viewer's process to exit
  // before deleting the files it may have had open.
  static constexpr int kViewerExitWaitMs = 2000;

  // The .qopraw, as last read -- see opRawPath().
  OpPointCache opCache;

  // -- Status bar ---------------------------------------------------------
  QLabel *cursorPosLbl      = nullptr;
  QLabel *hoverInfoLbl      = nullptr; // what is under the pointer
  QLabel *capsLockLbl       = nullptr;
  QLabel *insertModeLbl     = nullptr;
  QTimer *capsLockPollTimer = nullptr;
  bool    insertMode        = true;

  // Commands only one kind of document has: hidden while the other is
  // in this window (updtActsForCurrTab()).
  QList<QAction *> schOnlyActs;
  QList<QAction *> symOnlyActs;

  // --- Symbol documents ---
  //
  // Pin (Edit menu); and the canvas menu's Allow Overlapping Pins -- off
  // to start, for this window -- and Copy Symbol to Clipboard (not
  // implemented). In the .ui; connected here.
  void connectSymbolActs();

  // A symbol has no Symbol & IP Browser (Robert, 2026-11-16): its dock is
  // kept out of sight while one is in this window, without touching the
  // View menu's setting or the saved layout, and comes back with a
  // schematic.
  void applySymBrowserBar();
  bool symBrowserBarred = false;

  // The Components toolbar (ComponentBar) likewise: hidden while a symbol
  // is in this window, and back as it was with a schematic. compBarShown
  // is whether it is to be shown then.
  void          applyCompBar();
  ComponentBar *compTbar     = nullptr;
  bool          compBarred   = false;
  bool          compBarShown = true;
  bool          arrangeBarShown = true; // likewise, the Arrange toolbar

  // The symbol canvas's right-click menu: QSpice's symbol editor's.
  void onSymContextMenu(const QPoint &globalPos);

  // The symbol browser's "Open Copy & Edit" (`asText` false) -- the
  // component's symbol as an untitled-like document, saved where the
  // user says -- and "Open Copy as Text": its file text in a
  // read-only text window.
  // `fileName`: what to call the copy, without extension; empty, the
  // symbol's own name.
  void openSymbolCopy(const NodePtr &component, const QString &fileName,
                      bool asText);

  // A symbol saved for the first time takes its file's name, as QSpice
  // names it: «symbol <name>», set only while it has none.
  void nameSymbolOnFirstSave(SchView *view);
};
