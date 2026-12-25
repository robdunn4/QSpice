#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

class QWidget;

// The tools for a C++ DLL block: the COMPILER that builds its .cpp into
// its .dll, and the EDITOR (or IDE) that opens the .cpp.
//
// Each is a "setup": a name and a command line. The setups, and which
// of them is used, live in a settings file of their own beside the
// program's .ini -- <Program>_DllTools.ini, written with every built-in
// setup and an explanation the first time it is needed. Not in the .ini
// itself: QSettings reads a value's quotes and backslashes as escapes
// ("C:\Program Files" comes back as "C:rogram Files"), and rewrites the
// whole file whenever any value changes. Command lines are full of
// both, so this file is read as written; only saveUse() writes to it,
// and only its [Use] lines.
//
// It is re-read each time it is used, so an edit takes effect at once.
//
// A command line is run by cmd.exe, in the .cpp's folder, without a
// window:
//
//     cmd.exe /d /s /c "<command line, tokens replaced>"
//
// so "&&", "start", "call" and %VARIABLES% all work. Tokens:
//
//     {qspice}    QSpice's installation folder
//     {qux}       QUX.exe
//     {dir}       the .cpp's folder
//     {base}      the DLL's name, without extension
//     {src}       the .cpp, full path
//     {dll}       the .dll, full path
//     {vcvars32}  Visual Studio's vcvars32.bat     (found with vswhere)
//     {devenv}    Visual Studio's devenv.exe       (found with vswhere)
//     {vscode}    Visual Studio Code: "code" on PATH, else its
//                 installation folder's bin\code.cmd or Code.exe
//
// A token's value is inserted as it is, unquoted: the command line
// quotes it where a path may hold spaces.
//
// No dialogs here except the compile's progress box; no moc.
namespace DllTools {

// Built-in setup names.
inline constexpr const char *kDmcCompiler        = "DMC";
inline constexpr const char *kQSpiceEditor       = "QSpice";
inline constexpr const char *kVsCodeEditor       = "VSCode";
inline constexpr const char *kVisualStudioEditor = "VisualStudio";

// The mark a generated source carries in its header, naming the compiler
// its code is written for -- "// QSchEdit-Compiler: MSVC" -- by a
// [Compilers] name. Code templates write it; markedCompiler() reads it.
// Looked for in the first kCompilerTagLines lines only.
inline constexpr const char *kCompilerTag      = "QSchEdit-Compiler:";
inline constexpr int         kCompilerTagLines = 20;

// One named command line.
struct Setup {
  QString name;
  QString command;
};

// An editor for TEXT files -- netlists, libraries, notes: the command
// line that opens a file ({src}), and the one that starts it with a new,
// empty document (no tokens but {qspice}, {qux} and {vscode}; empty when
// the editor cannot). Under [TextEditors] as "Name = open" and
// "Name.New = new" (Robert, 2026-12-05).
struct TextSetup {
  QString name;
  QString open;
  QString blank;
};
inline constexpr const char *kNotepadEditor = "Notepad";

// The settings file, as read: the built-in setups, overridden or added
// to by the file's own.
//
// A source is written for a compiler: the one its header's mark names
// (kCompilerTag), or -- with no mark -- Digital Mars, QSpice's own. That
// decides both what compiles it and what opens it.
struct Settings {
  QString compiler;    // compiles sources with no mark
  QString dmcEditor;   // opens Digital Mars sources (marked DMC, or unmarked)
  QString otherEditor; // opens all others -- never QSpice's editor
  QString textEditor;  // opens text files, and New ASCII File
  bool    checkBeforeRun = true; // offer to compile stale DLLs before a run
  int     timeoutSecs    = 120; // a compile still running after this is stopped
  bool useClangFormat = false; // format generated code; VS Code formats on save
  QString clangFormat; // the clang-format to use; empty: clangFormatPath()
                       // finds one
  QList<Setup>     compilers;
  QList<Setup>     editors;
  QList<TextSetup> textEditors;
  QStringList  problems; // lines the file could not use, for the log

  // The named setup, matched without regard to case; null if none.
  const Setup *findCompiler(const QString &name) const;
  const Setup     *findEditor(const QString &name) const;
  const TextSetup *findTextEditor(const QString &name) const;
};

// The files a command line is about -- see the tokens above.
struct Files {
  QString dir;     // the folder: where the compiler runs
  QString base;    // the DLL's name, without extension
  QString cppPath; // absolute
  QString dllPath; // absolute
};

// The settings file to open: <Program>_DllTools.ini in the Preferences
// folder, or its session copy when it isn't saved (Prefs::filePath()).
QString settingsPath();

// Writes the settings file, every built-in setup in it, if it does not
// exist -- so it can be found and edited. A failure is only logged.
void writeIfMissing();

// Reads the settings file -- writing it first if it is missing. A file
// from before DmcEditor and OtherEditor (one Editor setting) is brought
// up to date, its [Use] lines rewritten, once.
Settings load();

// Writes `settings`' [Use] values -- DmcEditor, OtherEditor, Compiler,
// CheckBeforeRun, TimeoutSecs -- into the settings file: each key's line
// replaced, or added at the end of [Use]; the old Editor line removed.
// Every other line, comments included, stays as written, in the file's
// own encoding and line ends. False, with the reason in `error`.
bool saveUse(const Settings &settings, QString &error);

// The programs found, for the tokens and for Preferences > Compilers and
// Editors. Each a full path, or empty when not found.
QString vscodePath();   // {vscode}
QString devenvPath();   // {devenv}
QString vcvars32Path(); // {vcvars32}
QString dmcPath();      // <QSpice>\dm\bin\dmc.exe

// --- clang-format ---
//
// clang-format takes its style from the nearest .clang-format (or
// _clang-format) at or above the source's folder; with none, the source
// is left as it is (--fallback-style=none).

// The clang-format to use: Settings::clangFormat if set (empty if that
// file does not exist), else -- found once per session -- VS Code's C/C++
// extension's (what VS Code formats with), else one on PATH, else Visual
// Studio's, else LLVM's. Empty if none.
QString clangFormatPath(const Settings &settings);

// The style file clang-format would use for a source in `dir`; empty if
// none.
QString styleFileFor(const QString &dir);

// Formats the source in place. True when formatted, or when there is no
// style file to format it by (left as it is); `message` says which, or
// why it failed.
bool formatSource(const Settings &settings, const QString &cppPath,
                  QString &message);

// <dir>\.vscode\settings.json.
QString vsCodeSettingsPath(const QString &dir);

// Makes VS Code format on save -- or not -- for sources in `dir`, opened
// as VS Code's folder: in vsCodeSettingsPath(dir), editor.formatOnSave
// set to `on`, C_Cpp.clang_format_fallbackStyle to "none" (no style file:
// leave it), and C_Cpp.clang_format_path to clangFormatPath(), so saving
// formats as generating does. The file is edited as text -- comments and
// other settings stay -- or made. False, with the reason in `error`.
bool setFormatOnSave(const Settings &settings, const QString &dir, bool on,
                     QString &error);

// `command` with its tokens replaced. False, with the reason in `error`,
// for a token that cannot be resolved (Visual Studio not installed, for
// one) or an unknown {token}.
bool expand(const QString &command, const Files &files, QString &expanded,
            QString &error);

// Whether the editor setup `editor` exists and its command line can be
// filled in -- so the program it runs was found, where that is known
// ({vscode}, {devenv}, {qux}).
bool available(const Settings &settings, const QString &editor,
               const Files &files);

// The compiler a source's header names (kCompilerTag), or empty -- a
// file QSpice wrote, or one written by hand.
QString markedCompiler(const QString &cppPath);

// Whether `compiler` -- a mark, or empty for none -- means Digital Mars:
// what QSpice's own editor compiles with.
bool isDmc(const QString &compiler);

// The editor setup for code written for `compiler` (a mark, or empty):
// DmcEditor or OtherEditor.
QString editorFor(const Settings &settings, const QString &compiler);

// Whether `editor` may open code written for `compiler`: anything may
// open Digital Mars code; QSpice's editor nothing else.
bool canOpen(const QString &editor, const QString &compiler);

// The compiler setup for the source: its mark's, or -- with none -- the
// [Use] Compiler. False, with the reason in `error`, when that setup
// does not exist.
bool compilerFor(const Settings &settings, const Files &files,
                 QString &compiler, QString &error);

// A setup's name for people: "VS Code" for VSCode; a setup of the
// user's own, as named.
QString editorLabel(const QString &editor);

// Opens the .cpp with the editor setup `editor`, detached. False, with
// the reason in `error`, if it could not be started.
bool openSource(const Settings &settings, const Files &files,
                const QString &editor, QString &error);

// Opens the text file `path` with the text editor setup `editor`
// (Settings::textEditor), detached, in the file's folder. False, with the
// reason in `error`, if it could not be started.
bool openTextFile(const Settings &settings, const QString &path,
                  const QString &editor, QString &error);

// Starts the text editor setup `editor` with a new, empty document, in
// `dir`. False, with the reason in `error`, if it could not be started or
// cannot start that way.
bool newTextDocument(const Settings &settings, const QString &dir,
                     const QString &editor, QString &error);

enum class Result { Built, Failed, Canceled };

// Where a compile's messages go: `text` as the tool wrote it, or -- with
// `ownLine` -- a line of commentary on a line of its own.
using Output = std::function<void(const QString &text, bool ownLine)>;

// Compiles the .cpp with the compiler setup `compiler` (compilerFor()),
// waiting for it -- with a progress box after half a second, whose
// Cancel stops it -- and passing everything it writes to `output` as it
// arrives. Built only
// when it succeeded AND the .dll was written by it. `message` is the
// outcome in a sentence or two, for the user.
Result compile(QWidget *parent, const Settings &settings, const Files &files,
               const QString &compiler, const Output &output, QString &message);

} // namespace DllTools
