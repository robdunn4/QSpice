#pragma once

#include <QString>
#include <QStringList>

class QWidget;

// One document per process, as QSpice runs one QUX.exe per schematic.
// This is how the instances find and talk to each other -- Win32 only,
// no Qt networking.
//
// Every QSchEdit main window marks itself with a window PROPERTY
// (markWindow()), so the others can find it with EnumWindows whatever
// build or folder it was started from. To ask "is this file open?" an
// instance sends each marked window a WM_COPYDATA carrying the path;
// the window answers from MainWin::nativeEvent() via isQuery()/
// queryPath(). Asked at the moment of opening, so a file renamed by
// Save As is found under its new name.
namespace AppInstances {

// The command line.  For users:
//   <path>          open this schematic (.qsch) or symbol (.qsym)
//   -new sch|sym    start with a new, untitled document
//   -version        show the version information and stop
//   -help           show the arguments and stop
// Between instances (Help > Command Line lists these as internal):
//   -pos x,y        put the window here (frame top-left, screen pixels)
//   -copy           open the file even if another instance has it
//   -demo           the file is a QSpice demo (File > Open Demo): its
//                   first Save is a Save As, and it is not a recent file
//                   until saved
//   -parent <path>  the file is a block's schematic, entered from the
//                   schematic at <path>: Open Parent Schematic goes
//                   straight back to it while it is open
//   -from <path>    with -new sym: the new, untitled symbol is the one in
//                   <path>, a temporary file, which is then deleted.  A
//                   whole symbol pasted from QSpice (Copy Symbol to
//                   Clipboard) opens this way.
//   -folder <path>  the working folder of the window that started this
//                   one: This window's, until it opens or saves a file
//                   (MainWin::workingFolder).
inline constexpr const char *kNewSwitch  = "-new";
inline constexpr const char *kPosSwitch  = "-pos";
inline constexpr const char *kCopySwitch = "-copy";
inline constexpr const char *kDemoSwitch = "-demo";
inline constexpr const char *kParentSwitch = "-parent";
inline constexpr const char *kFromSwitch   = "-from";
inline constexpr const char *kFolderSwitch  = "-folder";
inline constexpr const char *kVersionSwitch = "-version";
inline constexpr const char *kHelpSwitch    = "-help";

// The command line, read.  `errors` holds one line for each problem:
//   - An unknown argument.
//   - A switch without its value.
//   - A second file.
//   - A file that does not exist or is not a schematic or a symbol.
// The program reports them and stops without opening a window.
struct StartArgs {
  QString     path;
  QString     newKind; // "sch", "sym", or empty
  QString     fromPath;
  QString     parentPath;
  QString     folder; // -folder: the starting window's working folder
  QString     pos;
  bool        copy    = false;
  bool        demo    = false;
  bool        version = false;
  bool        help    = false;
  QStringList errors;
};

StartArgs parseStartArgs(const QStringList &args);

// The user's arguments for -help and after an error.
QString usageText();

// Marks a main window as a QSchEdit instance. Call once its native
// window exists.
void markWindow(QWidget *mainWin);

// The OTHER instance whose window shows `path`, as an opaque native
// handle, or 0. Instances that do not answer within a second are
// skipped, not waited on.
quintptr findWindowWithFile(const QWidget *self, const QString &path);

// Restores (if minimized) and brings another instance's window to the
// front. Allowed because the caller is the foreground process -- the
// user has just acted in it.
void activate(quintptr window);

// Starts a new instance with these arguments.
bool spawn(const QStringList &args);

// What another instance says about a file it may have open.
enum class FileState {
  NotOpen,  // no other instance shows it
  Clean,    // shown, with no unsaved changes
  Modified, // shown, with unsaved changes
};

// The state of `path` in the OTHER instances, and the window showing it
// (0 when NotOpen). Instances that do not answer within a second are
// skipped, as by findWindowWithFile().
FileState fileState(const QWidget *self, const QString &path, quintptr &window);

// Asks `window` -- the instance showing `path` -- to write its document
// as it is NOW, unsaved changes included, to `target`. The document is
// not saved and stays modified. True once the file is written.
bool requestExport(const QWidget *self, quintptr window, const QString &path,
                   const QString &target);

// Asks `window` -- the instance showing `path` -- to save its document
// to `path`, as File > Save would, without any dialog. True once saved.
bool requestSave(const QWidget *self, quintptr window, const QString &path);

// Tells every other instance that the keyboard shortcuts in the .ini
// have changed, so each applies them. Instances that do not answer
// within a second are skipped.
void broadcastShortcutsChanged(const QWidget *self);

// The OTHER instance whose Color Preferences dialog is open, as an opaque
// native handle, or 0 -- so only one is open at a time. Same limit.
quintptr findColorPrefsDlgOwner(const QWidget *self);

// Tells every other instance that QSchEdit's copies of the QSpice settings
// in the .ini have changed (QSpiceShadow), so each applies them and
// redraws. Same one-second limit.
void broadcastQSpiceSettingsChanged(const QWidget *self);

// Tells every other instance that the built-ins folder was read again
// (Reload Built-ins), so each reads it again too.  Same one-second
// limit.
void broadcastBuiltInsChanged(const QWidget *self);

// Tells every other instance that the Preferences dialog saved settings
// (PrefsDlg), so each reads them again and uses them.  Same one-second
// limit.
void broadcastPrefsChanged(const QWidget *self);

// Tells every other instance that the color dialog's Recent colors in the
// .ini have changed, so any color dialog open there shows them at once
// (SchColorDlg::reloadRecent()). Same one-second limit.
void broadcastRecentColorsChanged(const QWidget *self);

// Tells every other instance the library editor's last Link kind
// (SchLibFileDlg::LinkKind), so its Link button repeats the same one --
// shared while they run, never saved. Same one-second limit.
void broadcastLibLinkKind(const QWidget *self, int kind);

// The OTHER instance whose Keyboard Shortcuts dialog is open, as an
// opaque native handle, or 0 -- so only one is open at a time. Asked
// with the same one-second limit.
quintptr findShortcutsDlgOwner(const QWidget *self);

// A request from another instance, as MainWin::nativeEvent() receives it.
enum class RequestKind {
  None,
  IsOpen,           // answer 1 if `path` is this window's file, else 0
  State,            // answer 0 if not this window's file, 1 clean, 2 modified
  Export,           // write the document to `target`; answer 1 if written
  Save,             // save the document; answer 1 if saved
  ShortcutsChanged, // re-read the keyboard shortcuts from the .ini; answer 1
  ShortcutsDlgOpen, // answer 1 if this window has Keyboard Shortcuts open
  QSpiceSettingsChanged, // re-read the QSpice settings copies; answer 1
  ColorPrefsDlgOpen,     // answer 1 if this window has Color Preferences open
  RecentColorsChanged,   // re-read the color dialog's Recent; answer 1
  LibLinkKindChanged,    // `path` holds the Link kind, a number; answer 1
  PrefsChanged,          // re-read the preferences; answer 1
  BuiltInsChanged,       // read the built-ins folder again; answer 1
};

struct Request {
  RequestKind kind = RequestKind::None;
  QString     path;   // the file asked about
  QString     target; // Export only: where to write
};

// For MainWin::nativeEvent(): whether a native message is a request from
// another instance, and which.
bool parseRequest(void *message, Request &request);

// The IsOpen request alone: whether a native message is an "is this
// file open?" query, and the path it asks about.
bool isQuery(void *message, QString &path);

// The answers to a State request.
inline constexpr int kStateNotMine  = 0;
inline constexpr int kStateClean    = 1;
inline constexpr int kStateModified = 2;

// Whether two paths name the same file, as far as the text shows:
// absolute, cleaned, case-insensitive.
bool samePath(const QString &a, const QString &b);

} // namespace AppInstances
