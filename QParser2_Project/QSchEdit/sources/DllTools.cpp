#include "DllTools.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QTimer>

// Inside the block too: they bring in Qt headers of their own.
#include <QSpiceInstall.h>
#include <SchStringDecode.h>

#include "InputPrefs.h"
#include "Version.h"

#include <algorithm>

#ifdef Q_OS_WIN
// Before windows.h, always: it defines min and max as macros otherwise.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace DllTools {

namespace {

constexpr const char *kUseSection       = "use";
constexpr const char *kCompilersSection = "compilers";
constexpr const char *kEditorsSection   = "editors";
constexpr const char *kTextEditorsSection = "texteditors";
constexpr const char *kFileSection        = "file"; // SettingsFiles.h's
constexpr const char *kNewSuffix          = ".New"; // "Name.New = ..."

constexpr const char *kDefaultCompiler = kDmcCompiler;

// The [Use] keys.
constexpr const char *kCompilerKey       = "Compiler";
constexpr const char *kDmcEditorKey      = "DmcEditor";
constexpr const char *kOtherEditorKey    = "OtherEditor";
constexpr const char *kTextEditorKey     = "TextEditor";
constexpr const char *kCheckBeforeRunKey = "CheckBeforeRun";
constexpr const char *kTimeoutSecsKey    = "TimeoutSecs";
constexpr const char *kUseClangFormatKey = "UseClangFormat";
constexpr const char *kClangFormatKey    = "ClangFormat";
constexpr const char *kOldEditorKey =
    "Editor"; // before DmcEditor and OtherEditor

} // namespace

QString vscodePath() {
  static QString path;
  static bool    tried = false;
  if (tried) return path;
  tried = true;

  const QString onPath = QStandardPaths::findExecutable(QStringLiteral("code"));
  if (!onPath.isEmpty()) {
    path = QDir::toNativeSeparators(onPath);
    return path;
  }

  const QStringList installs = {
      qEnvironmentVariable("LOCALAPPDATA") +
          QStringLiteral("/Programs/Microsoft VS Code"),
      qEnvironmentVariable("ProgramFiles") +
          QStringLiteral("/Microsoft VS Code"),
      qEnvironmentVariable("ProgramFiles(x86)") +
          QStringLiteral("/Microsoft VS Code"),
  };

  for (const QString &install : installs) {
    if (install.startsWith(QLatin1Char('/')))
      continue; // the variable was not set

    const QDir    dir(install);
    const QString launcher = dir.filePath(QStringLiteral("bin/code.cmd"));
    if (QFileInfo::exists(launcher)) {
      path = QDir::toNativeSeparators(launcher);
      return path;
    }

    const QString exe = dir.filePath(QStringLiteral("Code.exe"));
    if (QFileInfo::exists(exe)) {
      path = QDir::toNativeSeparators(exe);
      return path;
    }
  }

  return path;
}

namespace {

// For non-Digital Mars code: VS Code when it is installed, else Visual
// Studio.
QString defaultOtherEditor() {
  if (!vscodePath().isEmpty()) return QString::fromLatin1(kVsCodeEditor);
  return QString::fromLatin1(kVisualStudioEditor);
}

bool isQSpiceEditor(const QString &name) {
  return name.trimmed().compare(QString::fromLatin1(kQSpiceEditor),
                                Qt::CaseInsensitive) == 0;
}

// "Key = value"; "Key =" for an empty value.
QString keyLine(const char *key, const QString &value) {
  if (value.isEmpty()) return QString::fromLatin1(key) + QStringLiteral(" =");
  return QString::fromLatin1(key) + QStringLiteral(" = ") + value;
}

bool isKey(const QString &key, const char *name) {
  return key.compare(QLatin1String(name), Qt::CaseInsensitive) == 0;
}

// The [File] section -- see SchApp's SettingsFiles.h.  Written here
// rather than by QSettings, which would drop the file's comments.
QStringList fileSectionLines() {
  const sch::app::settings::FileSpec spec =
      Prefs::fileSpec(Prefs::SettingsFile::DllTools);
  return {QStringLiteral("[File]"),
          QStringLiteral("; What this file is, for later versions of %1.")
              .arg(QLatin1String(Version::kProgramName)),
          keyLine("Kind", spec.kind),
          keyLine("Version", QString::number(spec.version)),
          keyLine("WrittenBy", Prefs::writtenBy())};
}

// Keeps the [File] section's WrittenBy current, and adds the section to
// a file from before versions -- before its first section, after the
// comments at the top.
void updateFileSection(QStringList &lines) {
  int  firstSection = -1;
  bool inFile       = false;
  bool found        = false;
  for (int i = 0; i < lines.size(); ++i) {
    const QString line = lines.at(i).trimmed();
    if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
      if (firstSection < 0) firstSection = i;
      inFile = line.mid(1, line.size() - 2)
                   .trimmed()
                   .compare(QLatin1String("File"), Qt::CaseInsensitive) == 0;
      if (inFile) found = true;
      continue;
    }
    if (!inFile) continue;

    const qsizetype eq = line.indexOf(QLatin1Char('='));
    if (eq > 0 && isKey(line.left(eq).trimmed(), "WrittenBy"))
      lines[i] = keyLine("WrittenBy", Prefs::writtenBy());
  }
  if (found) return;

  QStringList section = fileSectionLines();
  section.append(QString());
  const int at =
      firstSection < 0 ? static_cast<int>(lines.size()) : firstSection;
  for (int i = 0; i < section.size(); ++i) lines.insert(at + i, section.at(i));
}

constexpr int kMinTimeoutSecs = 5;

// The built-in setups, in the order the file lists them.
//
// DMC: Digital Mars, which QSpice installs in its "dm" folder -- the
// command QSpice's own C++ template gives in its header: -mn 32-bit flat
// model, -WD a DLL, -o optimize (with a space after it; "-o<file>" would
// name the output). PROVISIONAL
// until the command line QSpice's editor actually runs has been
// captured.
//
// MSVC: 32-bit (x86) tools, set up by vcvars32.bat; the runtime linked
// statically (/MT) so the DLL needs no Visual C++ runtime installed.
//
// MinGW: a 32-bit (i686) g++ on PATH.
const QList<Setup> &builtInCompilers() {
  static const QList<Setup> setups = {
      {QStringLiteral("DMC"),
       QStringLiteral(
           R"("{qspice}\dm\bin\dmc.exe" -mn -WD -o "{base}.cpp" kernel32.lib)")},
      {QStringLiteral("MSVC"),
       QStringLiteral(
           R"(call "{vcvars32}" >nul && cl /nologo /LD /MT /O2 /EHsc "{base}.cpp" /Fe"{base}.dll" /link kernel32.lib)")},
      {QStringLiteral("MinGW"),
       QStringLiteral(
           R"(g++ -shared -static -O2 -o "{base}.dll" "{base}.cpp")")},
  };
  return setups;
}

const QList<Setup> &builtInEditors() {
  static const QList<Setup> setups = {
      {QString::fromLatin1(kQSpiceEditor),
       QStringLiteral(R"("{qux}" "{src}")")},
      {QString::fromLatin1(kVsCodeEditor),
       QStringLiteral(R"("{vscode}" "{dir}" -g "{src}")")},
      {QString::fromLatin1(kVisualStudioEditor),
       QStringLiteral(R"("{devenv}" /Edit "{src}")")},
      {QStringLiteral("NotepadPP"),
       QStringLiteral(R"("%ProgramFiles%\Notepad++\notepad++.exe" "{src}")")},
      {QStringLiteral("System"), QStringLiteral(R"(start "" "{src}")")},
  };
  return setups;
}

// The built-in text editors. Notepad++ starts empty only with
// -nosession -multiInst: without them it restores its last session.
// Windows 11 Notepad restores its last session unless its own "When
// Notepad starts" setting says otherwise; no switch overrides that.
// Notepad is always there; QSpice's editor
// cannot be started with an empty document from a command line, so it
// is not one (Robert, 2026-12-05). "System" opens a file only.
const QList<TextSetup> &builtInTextEditors() {
  static const QList<TextSetup> setups = {
      {QString::fromLatin1(kNotepadEditor),
       QStringLiteral(R"(notepad.exe "{src}")"), QStringLiteral("notepad.exe")},
      {QStringLiteral("NotepadPP"),
       QStringLiteral(R"("%ProgramFiles%\Notepad++\notepad++.exe" "{src}")"),
       QStringLiteral(
           R"("%ProgramFiles%\Notepad++\notepad++.exe" -nosession -multiInst)")},
      {QString::fromLatin1(kVsCodeEditor),
       QStringLiteral(R"("{vscode}" "{src}")"),
       QStringLiteral(R"("{vscode}" --new-window)")},
      {QStringLiteral("System"), QStringLiteral(R"(start "" "{src}")"),
       QString()},
  };
  return setups;
}

// Takes a [TextEditors] line, "Name = open" or "Name.New = new", into
// `list`: the setup of that name (any case), added if there is none.
void addTextLine(QList<TextSetup> &list, const QString &key,
                 const QString &value) {
  const bool isNew =
      key.endsWith(QLatin1String(kNewSuffix), Qt::CaseInsensitive);
  const QString name =
      isNew ? key.left(key.size() - static_cast<qsizetype>(qstrlen(kNewSuffix)))
                  .trimmed()
            : key;

  for (TextSetup &existing : list) {
    if (existing.name.compare(name, Qt::CaseInsensitive) != 0) continue;
    if (isNew) existing.blank = value;
    else existing.open = value;
    return;
  }
  list.append(isNew ? TextSetup{name, QString(), value}
                    : TextSetup{name, value, QString()});
}

// The file written when there is none: every built-in setup, and how
// to change them.
QString defaultFileText() {
  QString text = QStringLiteral(
      "; %1_DllTools.ini -- the compilers and editors: for C++ DLL blocks,\n"
      "; and the editor for text files (netlists, libraries)\n"
      ";\n"
      "; Read as written: quotes and backslashes mean what they say here,\n"
      "; unlike in %1.ini. Edits take effect at once; delete the file to\n"
      "; get the defaults back. Preferences > Compilers and Editors\n"
      "; rewrites the [Use] lines it sets, and nothing else: comments and\n"
      "; setups stay as written.\n"
      ";\n"
      "; [Use] picks setups from [Compilers], [Editors] and [TextEditors]\n"
      "; by name. Add setups of your own under any new name.\n"
      ";\n"
      "; A generated .cpp names the compiler its code is written for in its\n"
      "; header -- \"// QSchEdit-Compiler: MSVC\". It is compiled with that\n"
      "; setup, and opened with OtherEditor unless the mark says DMC. A\n"
      "; file with no mark -- QSpice's own, or one written by hand -- is\n"
      "; taken to be for Digital Mars.\n"
      ";\n"
      "; A command line runs in the .cpp's folder, as\n"
      ";\n"
      ";     cmd.exe /d /s /c \"<command line>\"\n"
      ";\n"
      "; so \"&&\", \"start\", \"call\" and %VARIABLES% all work. Tokens:\n"
      ";\n"
      ";     {qspice}    QSpice's installation folder\n"
      ";     {qux}       QUX.exe\n"
      ";     {dir}       the .cpp's folder\n"
      ";     {base}      the DLL's name, without extension\n"
      ";     {src}       the .cpp, full path (for a text editor, the\n"
      ";                 text file)\n"
      ";     {dll}       the .dll, full path\n"
      ";     {vcvars32}  Visual Studio's vcvars32.bat (found with vswhere)\n"
      ";     {devenv}    Visual Studio's devenv.exe (found with vswhere)\n"
      ";     {vscode}    Visual Studio Code: \"code\" on PATH, else its\n"
      ";                 installation folder\n"
      ";\n"
      "; A token's value is inserted unquoted: quote it where a path may\n"
      "; hold spaces.\n"
      ";\n"
      "; QSpice loads 32-bit (x86) DLLs, so every compiler setup must build\n"
      "; one.\n"
      "\n"
      "[Use]\n"
      "; The editor for Digital Mars code: files marked DMC, and files with\n"
      "; no mark.\n"
      "DmcEditor = %3\n"
      "\n"
      "; The editor for code written for any other compiler. Never QSpice:\n"
      "; its Compile always runs Digital Mars, which cannot build that code.\n"
      "OtherEditor = %4\n"
      "\n"
      "; The editor for text files -- File > Open of a .cir, .lib, .txt\n"
      "; and the like -- and for New ASCII File, which starts it with an\n"
      "; empty document.\n"
      "TextEditor = Notepad\n"
      "\n"
      "; The compiler for files with no mark.\n"
      "Compiler = %2\n"
      "\n"
      "; Before Run Simulation: offer to compile DLLs older than their\n"
      "; .cpp (true or false).\n"
      "CheckBeforeRun = true\n"
      "\n"
      "; A compile still running after this many seconds is stopped.\n"
      "TimeoutSecs = 120\n"
      "\n"
      "; Format code made by Create C++ Template with clang-format, in the\n"
      "; style of the nearest .clang-format at or above its folder (none:\n"
      "; left as it is), and have VS Code format on save (true or false).\n"
      "UseClangFormat = false\n"
      "\n"
      "; The clang-format to use. Empty: found -- VS Code's C/C++ "
      "extension's,\n"
      "; else one on PATH, else Visual Studio's, else LLVM's.\n"
      "ClangFormat =\n"
      "\n"
      "[Compilers]\n"
      "; DMC   -- Digital Mars, installed with QSpice\n"
      "; MSVC  -- Visual Studio's C++ tools, 32-bit, static runtime\n"
      "; MinGW -- a 32-bit (i686) MinGW g++ on PATH\n");

  text = text.arg(QLatin1String(Version::kProgramName),
                  QString::fromLatin1(kDefaultCompiler),
                  QString::fromLatin1(kQSpiceEditor), defaultOtherEditor());

  // The [File] section first of the sections.
  text.replace(QStringLiteral("\n[Use]\n"),
               QStringLiteral("\n") +
                   fileSectionLines().join(QLatin1Char('\n')) +
                   QStringLiteral("\n\n[Use]\n"));

  for (const Setup &setup : builtInCompilers())
    text +=
        setup.name + QStringLiteral(" = ") + setup.command + QLatin1Char('\n');

  text += QStringLiteral(
      "\n"
      "[Editors]\n"
      "; QSpice       -- QSpice's own editor, with its Compile button\n"
      "; VSCode       -- Visual Studio Code (found by itself), the folder\n"
      ";                 opened with the file\n"
      "; VisualStudio -- Visual Studio, in its running instance if any\n"
      "; NotepadPP    -- Notepad++\n"
      "; System       -- whatever Windows opens .cpp files with\n");

  for (const Setup &setup : builtInEditors())
    text +=
        setup.name + QStringLiteral(" = ") + setup.command + QLatin1Char('\n');

  text += QStringLiteral(
      "\n"
      "[TextEditors]\n"
      "; For text files. Each has two lines: \"Name = \" opens a file\n"
      "; ({src}); \"Name.New = \" starts it with a new, empty document (none:\n"
      "; it cannot, so New ASCII File cannot use it).\n"
      "; Notepad   -- Windows' Notepad\n"
      "; NotepadPP -- Notepad++\n"
      "; VSCode    -- Visual Studio Code, a new window for New\n"
      "; System    -- whatever Windows opens the file with (open only)\n");

  for (const TextSetup &setup : builtInTextEditors()) {
    text += setup.name + QStringLiteral(" = ") + setup.open + QLatin1Char('\n');
    if (!setup.blank.isEmpty())
      text += setup.name + QString::fromLatin1(kNewSuffix) +
              QStringLiteral(" = ") + setup.blank + QLatin1Char('\n');
  }

  return text;
}

// Adds `setup` to `list`, replacing one of the same name (any case).
void addOrReplace(QList<Setup> &list, const Setup &setup) {
  for (Setup &existing : list) {
    if (existing.name.compare(setup.name, Qt::CaseInsensitive) != 0) continue;
    existing.command = setup.command;
    return;
  }
  list.append(setup);
}

const Setup *findIn(const QList<Setup> &list, const QString &name) {
  for (const Setup &setup : list)
    if (setup.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
      return &setup;
  return nullptr;
}

// The file's text: UTF-8 if it is valid UTF-8, else Windows-1252.
QString decodeFile(const QByteArray &bytes) {
  QStringDecoder utf8(QStringDecoder::Utf8);
  QString        text = utf8(bytes);
  if (utf8.hasError()) text = sch::core::decodeCp1252(bytes);
  text.remove(QChar(0xFEFF));
  return text;
}

// A console program's output: UTF-8 if it is valid UTF-8, else the
// system's code page.
QString decodeConsole(const QByteArray &bytes) {
  QStringDecoder utf8(QStringDecoder::Utf8);
  const QString  text = utf8(bytes);
  if (!utf8.hasError()) return text;
  return QString::fromLocal8Bit(bytes);
}

// --- Visual Studio, found with vswhere ---

// vswhere's answer to `args`, first line; empty if it is not installed
// or found nothing.
QString vswhere(const QStringList &args) {
  const QString programFiles = qEnvironmentVariable("ProgramFiles(x86)");
  if (programFiles.isEmpty()) return QString();

  const QString exe = QDir(programFiles)
                          .filePath(QStringLiteral(
                              "Microsoft Visual Studio/Installer/vswhere.exe"));
  if (!QFileInfo::exists(exe)) return QString();

  QProcess process;
  process.start(exe, args);
  if (!process.waitForFinished(15000)) {
    process.kill();
    process.waitForFinished(2000);
    return QString();
  }

  const QString out = decodeConsole(process.readAllStandardOutput());
  return out.section(QLatin1Char('\n'), 0, 0).trimmed();
}

} // namespace

// Remembered for the session: vswhere takes a moment.
QString vcvars32Path() {
  static QString path;
  static bool    tried = false;
  if (tried) return path;
  tried = true;

  const QString install = vswhere(
      {QStringLiteral("-latest"), QStringLiteral("-products"),
       QStringLiteral("*"), QStringLiteral("-requires"),
       QStringLiteral("Microsoft.VisualStudio.Component.VC.Tools.x86.x64"),
       QStringLiteral("-property"), QStringLiteral("installationPath")});
  if (install.isEmpty()) return path;

  const QString bat =
      QDir(install).filePath(QStringLiteral("VC/Auxiliary/Build/vcvars32.bat"));
  if (QFileInfo::exists(bat)) path = QDir::toNativeSeparators(bat);
  return path;
}

QString devenvPath() {
  static QString path;
  static bool    tried = false;
  if (tried) return path;
  tried = true;

  const QString exe =
      vswhere({QStringLiteral("-latest"), QStringLiteral("-property"),
               QStringLiteral("productPath")});
  if (!exe.isEmpty() && QFileInfo::exists(exe))
    path = QDir::toNativeSeparators(exe);
  return path;
}

QString dmcPath() {
  const QString install = sch::link::install::installPath();
  if (install.isEmpty()) return QString();

  const QString exe = QDir(install).filePath(QStringLiteral("dm/bin/dmc.exe"));
  return QFileInfo::exists(exe) ? QDir::toNativeSeparators(exe) : QString();
}

// --- clang-format ---

QString clangFormatPath(const Settings &settings) {
  if (!settings.clangFormat.isEmpty())
    return QFileInfo::exists(settings.clangFormat)
               ? QDir::toNativeSeparators(settings.clangFormat)
               : QString();

  static QString path;
  static bool    tried = false;
  if (tried) return path;
  tried = true;

  QStringList candidates;

  // VS Code's C/C++ extension's: what VS Code formats with. The newest
  // version folder last, in name order.
  const QDir extensions(
      QDir(qEnvironmentVariable("USERPROFILE")).filePath(".vscode/extensions"));
  QStringList cpptools =
      extensions.entryList({QStringLiteral("ms-vscode.cpptools-*")},
                           QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
  std::reverse(cpptools.begin(), cpptools.end());
  for (const QString &dir : cpptools)
    candidates << extensions.filePath(
        dir + QStringLiteral("/LLVM/bin/clang-format.exe"));

  candidates << QStandardPaths::findExecutable(QStringLiteral("clang-format"));

  const QString devenv = devenvPath();
  if (!devenv.isEmpty())
    candidates << QFileInfo(devenv).dir().filePath(
        QStringLiteral("VC/vcpackages/clang-format.exe"));

  for (const char *root : {"ProgramFiles", "ProgramFiles(x86)"}) {
    const QString dir = qEnvironmentVariable(root);
    if (!dir.isEmpty())
      candidates << QDir(dir).filePath(
          QStringLiteral("LLVM/bin/clang-format.exe"));
  }

  for (const QString &candidate : candidates) {
    if (candidate.isEmpty() || !QFileInfo::exists(candidate)) continue;
    path = QDir::toNativeSeparators(candidate);
    break;
  }
  return path;
}

QString styleFileFor(const QString &dir) {
  if (dir.isEmpty()) return QString();

  QDir at(dir);
  for (;;) {
    for (const char *name : {".clang-format", "_clang-format"}) {
      const QString file = at.filePath(QString::fromLatin1(name));
      if (QFileInfo(file).isFile()) return QDir::toNativeSeparators(file);
    }
    if (!at.cdUp()) return QString();
  }
}

bool formatSource(const Settings &settings, const QString &cppPath,
                  QString &message) {
  const QString exe = clangFormatPath(settings);
  if (exe.isEmpty()) {
    message =
        QObject::tr("clang-format was not found, so %1 was not formatted.")
            .arg(QFileInfo(cppPath).fileName());
    return false;
  }

  if (styleFileFor(QFileInfo(cppPath).absolutePath()).isEmpty()) {
    message =
        QObject::tr("No .clang-format at or above %1, so it was left as it is.")
            .arg(QDir::toNativeSeparators(QFileInfo(cppPath).absolutePath()));
    return true;
  }

  QProcess process;
  process.setWorkingDirectory(QFileInfo(cppPath).absolutePath());
  process.setProcessChannelMode(QProcess::MergedChannels);
  process.start(exe, {QStringLiteral("-i"), QStringLiteral("--style=file"),
                      QStringLiteral("--fallback-style=none"),
                      QFileInfo(cppPath).fileName()});

  if (!process.waitForStarted(5000)) {
    message = QObject::tr("clang-format could not be started:\n\n%1").arg(exe);
    return false;
  }
  if (!process.waitForFinished(30000)) {
    process.kill();
    process.waitForFinished(2000);
    message = QObject::tr(
                  "clang-format did not finish in time; %1 may be unformatted.")
                  .arg(QFileInfo(cppPath).fileName());
    return false;
  }

  const QString said = decodeConsole(process.readAll()).trimmed();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    message = QObject::tr("clang-format could not format %1:\n\n%2")
                  .arg(QFileInfo(cppPath).fileName(), said);
    return false;
  }

  message = QObject::tr("%1 formatted with %2.")
                .arg(QFileInfo(cppPath).fileName(), exe);
  return true;
}

namespace {

// `text` as a JSON string, quotes included.
QString jsonString(const QString &text) {
  QString result = QStringLiteral("\"");
  for (const QChar c : text) {
    if (c == QLatin1Char('"') || c == QLatin1Char('\\'))
      result += QLatin1Char('\\');
    result += c;
  }
  return result + QLatin1Char('"');
}

// Sets `key` to `value` (JSON, as it is to be written) in the text of a
// settings.json, which may hold comments: the value replaced where the
// key is, else a line added after the opening brace. Everything else
// stays as written.
void setJsonKey(QString &text, const QString &key, const QString &value,
                const QString &eol) {
  const QRegularExpression keyRe(
      QStringLiteral(
          R"("%1"\s*:\s*("(?:[^"\\]|\\.)*"|true|false|null|-?[0-9.eE+-]+))")
          .arg(QRegularExpression::escape(key)));

  QRegularExpressionMatchIterator it = keyRe.globalMatch(text);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();

    // Not in a // comment on the same line.
    const qsizetype lineStart =
        text.lastIndexOf(QLatin1Char('\n'), m.capturedStart(0)) + 1;
    if (text.mid(lineStart, m.capturedStart(0) - lineStart)
            .contains(QStringLiteral("//")))
      continue;

    text.replace(m.capturedStart(1), m.capturedLength(1), value);
    return;
  }

  const qsizetype brace = text.indexOf(QLatin1Char('{'));
  if (brace < 0) {
    text = QStringLiteral("{") + eol + QStringLiteral("    ") +
           jsonString(key) + QStringLiteral(": ") + value + eol +
           QStringLiteral("}") + eol;
    return;
  }

  // A comma only when something follows in the object.
  qsizetype next = brace + 1;
  while (next < text.size() && text.at(next).isSpace()) ++next;
  const bool empty = next < text.size() && text.at(next) == QLatin1Char('}');

  text.insert(brace + 1, eol + QStringLiteral("    ") + jsonString(key) +
                             QStringLiteral(": ") + value +
                             (empty ? QString() : QStringLiteral(",")));
}

} // namespace

QString vsCodeSettingsPath(const QString &dir) {
  return QDir(dir).filePath(QStringLiteral(".vscode/settings.json"));
}

bool setFormatOnSave(const Settings &settings, const QString &dir, bool on,
                     QString &error) {
  const QString path = vsCodeSettingsPath(dir);

  QString text;
  QFile   in(path);
  if (in.exists()) {
    if (!in.open(QIODevice::ReadOnly)) {
      error = QObject::tr("%1 could not be read: %2")
                  .arg(QDir::toNativeSeparators(path), in.errorString());
      return false;
    }
    text = QString::fromUtf8(in.readAll());
    in.close();
  }

  const QString eol = text.contains(QStringLiteral("\r\n"))
                          ? QStringLiteral("\r\n")
                          : QStringLiteral("\n");
  if (text.trimmed().isEmpty())
    text = QStringLiteral("{") + eol + QStringLiteral("}") + eol;

  // Added after the brace, each before the last: so listed in reverse.
  const QString exe = clangFormatPath(settings);
  if (!exe.isEmpty())
    setJsonKey(text, QStringLiteral("C_Cpp.clang_format_path"), jsonString(exe),
               eol);
  setJsonKey(text, QStringLiteral("C_Cpp.clang_format_fallbackStyle"),
             jsonString(QStringLiteral("none")), eol);
  setJsonKey(text, QStringLiteral("editor.formatOnSave"),
             on ? QStringLiteral("true") : QStringLiteral("false"), eol);

  if (!QDir(dir).mkpath(QStringLiteral(".vscode"))) {
    error = QObject::tr("%1 could not be made.")
                .arg(QDir::toNativeSeparators(
                    QDir(dir).filePath(QStringLiteral(".vscode"))));
    return false;
  }

  QSaveFile        out(path);
  const QByteArray bytes = text.toUtf8();
  if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() ||
      !out.commit()) {
    error = QObject::tr("%1 could not be written: %2")
                .arg(QDir::toNativeSeparators(path), out.errorString());
    return false;
  }
  return true;
}

namespace {

// --- Running a command line ---

// `process` set to run `command` through cmd.exe in `dir`, with no
// window.
void prepare(QProcess &process, const QString &command, const QString &dir) {
  process.setWorkingDirectory(dir);

#ifdef Q_OS_WIN
  QString shell = qEnvironmentVariable("ComSpec");
  if (shell.isEmpty()) shell = QStringLiteral("cmd.exe");
  process.setProgram(shell);

  // Verbatim: QProcess's own quoting of an argument list would put
  // backslashes before the command line's quotes, which cmd does not
  // understand. With /s, cmd removes just the outer pair.
  process.setNativeArguments(QStringLiteral("/d /s /c \"%1\"").arg(command));

  process.setCreateProcessArgumentsModifier(
      [](QProcess::CreateProcessArguments *args) {
        args->flags |= CREATE_NO_WINDOW;
      });
#else
  process.setProgram(QStringLiteral("/bin/sh"));
  process.setArguments({QStringLiteral("-c"), command});
#endif
}

QString native(const QString &path) { return QDir::toNativeSeparators(path); }

} // namespace

const Setup *Settings::findCompiler(const QString &name) const {
  return findIn(compilers, name);
}

const Setup *Settings::findEditor(const QString &name) const {
  return findIn(editors, name);
}

const TextSetup *Settings::findTextEditor(const QString &name) const {
  for (const TextSetup &setup : textEditors)
    if (setup.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
      return &setup;
  return nullptr;
}

QString settingsPath() {
  return Prefs::filePath(Prefs::SettingsFile::DllTools);
}

namespace {

// The file as messages name it: In the Preferences folder, even while a
// session copy is used.
QString shownPath() {
  return native(Prefs::folderFilePath(Prefs::SettingsFile::DllTools));
}

} // namespace

void writeIfMissing() {
  const QString path = settingsPath();
  if (QFileInfo::exists(path)) return;

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    qWarning().noquote() << "DLL tools: could not write" << native(path) << "--"
                         << file.errorString();
    return;
  }

  file.write(defaultFileText().toUtf8());
  file.close();

  qInfo().noquote() << "DLL tools: wrote the defaults to" << native(path);
}

Settings load() {
  writeIfMissing();

  Settings settings;
  settings.compiler    = QString::fromLatin1(kDefaultCompiler);
  settings.dmcEditor   = QString::fromLatin1(kQSpiceEditor);
  settings.otherEditor = defaultOtherEditor();
  settings.textEditor  = QString::fromLatin1(kNotepadEditor);
  settings.compilers   = builtInCompilers();
  settings.editors     = builtInEditors();
  settings.textEditors = builtInTextEditors();

  const QString path = settingsPath();
  QFile         file(path);
  if (!file.open(QIODevice::ReadOnly)) return settings;

  const QString text = decodeFile(file.readAll());
  file.close();

  // For the move from one Editor to DmcEditor and OtherEditor.
  QString oldEditor;
  bool    sawDmcEditor   = false;
  bool    sawOtherEditor = false;

  QString           section;
  const QStringList lines =
      text.split(QRegularExpression(QStringLiteral("\r\n|\r|\n")));

  for (int i = 0; i < lines.size(); ++i) {
    const QString line = lines.at(i).trimmed();
    if (line.isEmpty()) continue;
    if (line.startsWith(QLatin1Char(';')) || line.startsWith(QLatin1Char('#')))
      continue;

    if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
      section = line.mid(1, line.size() - 2).trimmed().toLower();
      continue;
    }

    const qsizetype eq = line.indexOf(QLatin1Char('='));
    if (eq <= 0) {
      settings.problems.append(
          QStringLiteral("line %1: not \"name = value\": %2")
              .arg(i + 1)
              .arg(line));
      continue;
    }

    const QString key   = line.left(eq).trimmed();
    const QString value = line.mid(eq + 1).trimmed();

    // What the file is -- read by SchApp's SettingsFiles, not here.
    if (section == QLatin1String(kFileSection)) continue;

    if (section == QLatin1String(kCompilersSection)) {
      if (!value.isEmpty()) addOrReplace(settings.compilers, {key, value});
      continue;
    }

    if (section == QLatin1String(kEditorsSection)) {
      if (!value.isEmpty()) addOrReplace(settings.editors, {key, value});
      continue;
    }

    if (section == QLatin1String(kTextEditorsSection)) {
      if (!value.isEmpty()) addTextLine(settings.textEditors, key, value);
      continue;
    }

    if (section != QLatin1String(kUseSection)) {
      settings.problems.append(
          QStringLiteral("line %1: outside [File], [Use], [Compilers], "
                         "[Editors] or [TextEditors]: %2")
              .arg(i + 1)
              .arg(line));
      continue;
    }

    if (isKey(key, kCompilerKey)) {
      if (!value.isEmpty()) settings.compiler = value;
      continue;
    }

    if (isKey(key, kDmcEditorKey)) {
      sawDmcEditor = true;
      if (!value.isEmpty()) settings.dmcEditor = value;
      continue;
    }

    if (isKey(key, kOtherEditorKey)) {
      sawOtherEditor = true;
      if (!value.isEmpty()) settings.otherEditor = value;
      continue;
    }

    if (isKey(key, kTextEditorKey)) {
      if (!value.isEmpty()) settings.textEditor = value;
      continue;
    }

    if (isKey(key, kOldEditorKey)) {
      oldEditor = value;
      continue;
    }

    if (isKey(key, kCheckBeforeRunKey)) {
      settings.checkBeforeRun =
          value.compare(QStringLiteral("false"), Qt::CaseInsensitive) != 0;
      continue;
    }

    if (isKey(key, kUseClangFormatKey)) {
      settings.useClangFormat =
          value.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0;
      continue;
    }

    if (isKey(key, kClangFormatKey)) {
      settings.clangFormat = value;
      continue;
    }

    if (isKey(key, kTimeoutSecsKey)) {
      bool      ok   = false;
      const int secs = value.toInt(&ok);
      if (ok && secs >= kMinTimeoutSecs) {
        settings.timeoutSecs = secs;
        continue;
      }
      settings.problems.append(
          QStringLiteral("line %1: TimeoutSecs must be a number of "
                         "seconds, at least %2")
              .arg(i + 1)
              .arg(kMinTimeoutSecs));
      continue;
    }

    settings.problems.append(
        QStringLiteral("line %1: unknown setting \"%2\"").arg(i + 1).arg(key));
  }

  // From one Editor -- and the editor remembered by the question this
  // replaces, Prefs::nonDmcEditor() -- to DmcEditor and OtherEditor,
  // written back once.
  const QString remembered = Prefs::nonDmcEditor();
  const bool    move       = !oldEditor.isEmpty() || !remembered.isEmpty() ||
                    !sawDmcEditor || !sawOtherEditor;

  if (!sawDmcEditor && !oldEditor.isEmpty()) settings.dmcEditor = oldEditor;

  if (!sawOtherEditor) {
    if (!remembered.isEmpty() && !isQSpiceEditor(remembered))
      settings.otherEditor = remembered;
    else if (!oldEditor.isEmpty() && !isQSpiceEditor(oldEditor))
      settings.otherEditor = oldEditor;
  }

  if (isQSpiceEditor(settings.otherEditor)) {
    settings.problems.append(
        QStringLiteral("OtherEditor cannot be QSpice: its Compile always "
                       "runs Digital Mars. Using %1.")
            .arg(defaultOtherEditor()));
    settings.otherEditor = defaultOtherEditor();
  }

  for (const QString &problem : settings.problems)
    qWarning().noquote() << "DLL tools:" << native(path) << problem;

  if (move) {
    QString error;
    if (saveUse(settings, error)) {
      qInfo().noquote() << "DLL tools: [Use] now sets DmcEditor ="
                        << settings.dmcEditor
                        << "and OtherEditor =" << settings.otherEditor;
      if (!remembered.isEmpty()) Prefs::setNonDmcEditor(QString());
    } else {
      qWarning().noquote() << "DLL tools:" << error;
    }
  }

  return settings;
}

bool saveUse(const Settings &settings, QString &error) {
  writeIfMissing();

  const QString path = settingsPath();
  QFile         in(path);
  if (!in.open(QIODevice::ReadOnly)) {
    error = QObject::tr("%1 could not be read: %2")
                .arg(native(path), in.errorString());
    return false;
  }
  const QByteArray bytes = in.readAll();
  in.close();

  // Written back as it was read: the same encoding and line ends.
  QStringDecoder utf8(QStringDecoder::Utf8);
  QString        text    = utf8(bytes);
  const bool     wasUtf8 = !utf8.hasError();
  if (!wasUtf8) text = sch::core::decodeCp1252(bytes);

  const bool bom = text.startsWith(QChar(0xFEFF));
  text.remove(QChar(0xFEFF));

  const QString eol = text.contains(QStringLiteral("\r\n"))
                          ? QStringLiteral("\r\n")
                          : QStringLiteral("\n");

  QStringList lines =
      text.split(QRegularExpression(QStringLiteral("\r\n|\r|\n")));
  if (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();

  struct Value {
    const char *key;
    QString     value;
    bool        written = false;
  };
  QList<Value> values = {
      {kDmcEditorKey, settings.dmcEditor},
      {kOtherEditorKey, settings.otherEditor},
      {kTextEditorKey, settings.textEditor},
      {kCompilerKey, settings.compiler},
      {kCheckBeforeRunKey, settings.checkBeforeRun ? QStringLiteral("true")
                                                   : QStringLiteral("false")},
      {kTimeoutSecsKey, QString::number(settings.timeoutSecs)},
      {kUseClangFormatKey, settings.useClangFormat ? QStringLiteral("true")
                                                   : QStringLiteral("false")},
      {kClangFormatKey, settings.clangFormat},
  };

  // [Use]: the lines after its header, up to the next section.
  int useStart = -1;
  int useEnd   = static_cast<int>(lines.size());
  for (int i = 0; i < lines.size(); ++i) {
    const QString line = lines.at(i).trimmed();
    if (!line.startsWith(QLatin1Char('[')) || !line.endsWith(QLatin1Char(']')))
      continue;

    const bool isUse = line.mid(1, line.size() - 2).trimmed().toLower() ==
                       QLatin1String(kUseSection);
    if (useStart >= 0) {
      useEnd = i;
      break;
    }
    if (isUse) useStart = i;
  }

  if (useStart < 0) {
    if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
      lines.append(QString());
    lines.append(QStringLiteral("[Use]"));
    useStart = static_cast<int>(lines.size()) - 1;
    useEnd   = static_cast<int>(lines.size());
  }

  // Last to first: the last of a key's lines is the one load() used;
  // any earlier ones, and the old Editor, go.
  for (int i = useEnd - 1; i > useStart; --i) {
    const QString line = lines.at(i).trimmed();
    if (line.isEmpty() || line.startsWith(QLatin1Char(';')) ||
        line.startsWith(QLatin1Char('#')))
      continue;

    const qsizetype eq = line.indexOf(QLatin1Char('='));
    if (eq <= 0) continue;
    const QString key = line.left(eq).trimmed();

    if (isKey(key, kOldEditorKey)) {
      lines.removeAt(i);
      --useEnd;
      continue;
    }

    for (Value &value : values) {
      if (!isKey(key, value.key)) continue;

      if (value.written) {
        lines.removeAt(i);
        --useEnd;
        break;
      }

      lines[i]      = keyLine(value.key, value.value);
      value.written = true;
      break;
    }
  }

  // Keys the section lacks: after its last line that is not blank.
  int at = useEnd;
  while (at - 1 > useStart && lines.at(at - 1).trimmed().isEmpty()) --at;
  for (const Value &value : values) {
    if (value.written) continue;
    lines.insert(at++, keyLine(value.key, value.value));
  }

  updateFileSection(lines);

  const QString out = lines.join(eol) + eol;

  QByteArray outBytes;
  if (wasUtf8) {
    if (bom) outBytes = QByteArrayLiteral("\xEF\xBB\xBF");
    outBytes += out.toUtf8();
  } else {
    bool fits = false;
    outBytes  = sch::core::encodeCp1252(out, &fits);
    if (!fits) outBytes = out.toUtf8();
  }

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(outBytes) != outBytes.size() || !file.commit()) {
    error = QObject::tr("%1 could not be written: %2")
                .arg(native(path), file.errorString());
    return false;
  }
  return true;
}

bool expand(const QString &command, const Files &files, QString &expanded,
            QString &error) {
  static const QRegularExpression tokenRe(QStringLiteral(R"(\{(\w+)\})"));

  expanded.clear();
  qsizetype from = 0;

  QRegularExpressionMatchIterator it = tokenRe.globalMatch(command);
  while (it.hasNext()) {
    const QRegularExpressionMatch m     = it.next();
    const QString                 token = m.captured(1).toLower();

    QString value;
    if (token == QLatin1String("qspice")) {
      value = native(sch::link::install::installPath());
      if (value.isEmpty()) {
        error = QObject::tr(
            "QSpice's installation folder is not known, so {qspice} "
            "cannot be filled in.");
        return false;
      }
    } else if (token == QLatin1String("qux")) {
      value = native(sch::link::install::quxExePath());
      if (value.isEmpty()) {
        error =
            QObject::tr("QUX.exe was not found, so {qux} cannot be filled in.");
        return false;
      }
    } else if (token == QLatin1String("dir")) {
      value = native(files.dir);
    } else if (token == QLatin1String("base")) {
      value = files.base;
    } else if (token == QLatin1String("src")) {
      value = native(files.cppPath);
    } else if (token == QLatin1String("dll")) {
      value = native(files.dllPath);
    } else if (token == QLatin1String("vcvars32")) {
      value = vcvars32Path();
      if (value.isEmpty()) {
        error = QObject::tr(
            "Visual Studio's 32-bit C++ tools (vcvars32.bat) were not "
            "found, so {vcvars32} cannot be filled in. Is Visual Studio "
            "installed with \"Desktop development with C++\"?");
        return false;
      }
    } else if (token == QLatin1String("vscode")) {
      value = vscodePath();
      if (value.isEmpty()) {
        error = QObject::tr(
            "Visual Studio Code was not found, so {vscode} cannot be "
            "filled in.");
        return false;
      }
    } else if (token == QLatin1String("devenv")) {
      value = devenvPath();
      if (value.isEmpty()) {
        error =
            QObject::tr("Visual Studio (devenv.exe) was not found, so {devenv} "
                        "cannot be filled in.");
        return false;
      }
    } else {
      error =
          QObject::tr("Unknown token %1 in:\n\n%2").arg(m.captured(0), command);
      return false;
    }

    expanded += command.mid(from, m.capturedStart(0) - from) + value;
    from = m.capturedEnd(0);
  }

  expanded += command.mid(from);
  return true;
}

bool available(const Settings &settings, const QString &editor,
               const Files &files) {
  const Setup *setup = settings.findEditor(editor);
  if (setup == nullptr) return false;

  QString command;
  QString error;
  return expand(setup->command, files, command, error);
}

QString markedCompiler(const QString &cppPath) {
  static const QRegularExpression markRe(
      QStringLiteral(R"(^\s*//\s*%1\s*(\S+))")
          .arg(QRegularExpression::escape(QString::fromLatin1(kCompilerTag))),
      QRegularExpression::CaseInsensitiveOption);

  QFile file(cppPath);
  if (!file.open(QIODevice::ReadOnly)) return QString();

  // The header: the mark is never further down.
  for (int i = 0; i < kCompilerTagLines && !file.atEnd(); ++i) {
    const QString                 line = QString::fromLatin1(file.readLine());
    const QRegularExpressionMatch m    = markRe.match(line);
    if (m.hasMatch()) return m.captured(1);
  }
  return QString();
}

bool isDmc(const QString &compiler) {
  return compiler.isEmpty() ||
         compiler.compare(QString::fromLatin1(kDmcCompiler),
                          Qt::CaseInsensitive) == 0;
}

QString editorFor(const Settings &settings, const QString &compiler) {
  return isDmc(compiler) ? settings.dmcEditor : settings.otherEditor;
}

bool compilerFor(const Settings &settings, const Files &files,
                 QString &compiler, QString &error) {
  const QString mark = markedCompiler(files.cppPath);
  compiler           = mark.isEmpty() ? settings.compiler : mark;
  if (settings.findCompiler(compiler) != nullptr) return true;

  if (mark.isEmpty())
    error =
        QObject::tr(
            "The compiler \"%1\" chosen for files with no compiler mark has no "
            "setup under [Compilers] in\n\n%2")
            .arg(compiler, shownPath());
  else
    error = QObject::tr(
                "%1 is marked as written for the compiler \"%2\" (its \"%3\" "
                "line), which has no setup under [Compilers] in\n\n%4")
                .arg(QFileInfo(files.cppPath).fileName(), compiler,
                     QString::fromLatin1(kCompilerTag), shownPath());
  return false;
}

QString editorLabel(const QString &editor) {
  static const QList<QPair<QString, QString>> labels = {
      {QString::fromLatin1(kQSpiceEditor), QObject::tr("QSpice's Editor")},
      {QString::fromLatin1(kVsCodeEditor), QObject::tr("VS Code")},
      {QString::fromLatin1(kVisualStudioEditor), QObject::tr("Visual Studio")},
      {QStringLiteral("NotepadPP"), QObject::tr("Notepad++")},
      {QString::fromLatin1(kNotepadEditor), QObject::tr("Notepad")},
      {QStringLiteral("System"), QObject::tr("Windows' Default Program")},
  };
  for (const QPair<QString, QString> &label : labels)
    if (label.first.compare(editor, Qt::CaseInsensitive) == 0)
      return label.second;
  return editor;
}

bool canOpen(const QString &editor, const QString &compiler) {
  return isDmc(compiler) || !isQSpiceEditor(editor);
}

bool openSource(const Settings &settings, const Files &files,
                const QString &editor, QString &error) {
  const Setup *setup = settings.findEditor(editor);
  if (setup == nullptr) {
    error =
        QObject::tr("The editor \"%1\" has no setup under [Editors] in\n\n%2")
            .arg(editor, shownPath());
    return false;
  }

  QString command;
  if (!expand(setup->command, files, command, error)) return false;

  QProcess process;
  prepare(process, command, files.dir);

  qInfo().noquote() << "DLL tools: opening" << native(files.cppPath) << "with"
                    << setup->name << "--" << command;

  if (process.startDetached()) return true;

  error = QObject::tr("Could not start the editor \"%1\":\n\n%2\n\n%3")
              .arg(setup->name, command, process.errorString());
  return false;
}

namespace {

// Runs `command` -- a text editor setup's, tokens replaced -- detached in
// `dir`. False, with the reason in `error`.
bool startEditor(const QString &name, const QString &command,
                 const QString &dir, QString &error) {
  QProcess process;
  prepare(process, command, dir);
  if (process.startDetached()) return true;

  error = QObject::tr("Could not start the editor \"%1\":\n\n%2\n\n%3")
              .arg(name, command, process.errorString());
  return false;
}

// The text editor setup `editor`; null, with the reason in `error`.
const TextSetup *textSetup(const Settings &settings, const QString &editor,
                           QString &error) {
  const TextSetup *setup = settings.findTextEditor(editor);
  if (setup != nullptr) return setup;

  error = QObject::tr("The text editor \"%1\" has no setup under "
                      "[TextEditors] in\n\n%2")
              .arg(editor, shownPath());
  return nullptr;
}

} // namespace

bool openTextFile(const Settings &settings, const QString &path,
                  const QString &editor, QString &error) {
  const TextSetup *setup = textSetup(settings, editor, error);
  if (setup == nullptr) return false;
  if (setup->open.isEmpty()) {
    error = QObject::tr("%1 has no command line that opens a file under "
                        "[TextEditors] in\n\n%2")
                .arg(editorLabel(setup->name), shownPath());
    return false;
  }

  const QFileInfo info(path);
  Files           files;
  files.dir     = info.absolutePath();
  files.base    = info.completeBaseName();
  files.cppPath = info.absoluteFilePath();

  QString command;
  if (!expand(setup->open, files, command, error)) return false;

  qInfo().noquote() << "Text editor: opening" << native(files.cppPath) << "with"
                    << setup->name << "--" << command;
  return startEditor(editorLabel(setup->name), command, files.dir, error);
}

bool newTextDocument(const Settings &settings, const QString &dir,
                     const QString &editor, QString &error) {
  const TextSetup *setup = textSetup(settings, editor, error);
  if (setup == nullptr) return false;
  if (setup->blank.isEmpty()) {
    error = QObject::tr("%1 cannot be started with a new, empty document. "
                        "Choose another editor for text files in "
                        "Preferences > Compilers and Editors.")
                .arg(editorLabel(setup->name));
    return false;
  }

  Files files;
  files.dir = dir;

  QString command;
  if (!expand(setup->blank, files, command, error)) return false;

  qInfo().noquote() << "Text editor: new document with" << setup->name << "--"
                    << command;
  return startEditor(editorLabel(setup->name), command, dir, error);
}

Result compile(QWidget *parent, const Settings &settings, const Files &files,
               const QString &compiler, const Output &output,
               QString &message) {
  const QString srcName = QFileInfo(files.cppPath).fileName();
  const QString dllName = QFileInfo(files.dllPath).fileName();

  const Setup *setup = settings.findCompiler(compiler);
  if (setup == nullptr) {
    message = QObject::tr(
                  "The compiler \"%1\" has no setup under [Compilers] in\n\n%2")
                  .arg(compiler, shownPath());
    return Result::Failed;
  }

  QString command;
  if (!expand(setup->command, files, command, message)) return Result::Failed;

  output(QObject::tr("Compiling %1 with %2, in %3:")
             .arg(srcName, setup->name, native(files.dir)),
         true);
  output(command, true);
  output(QString(), true);

  // The .dll must be newer than this when the compiler is done -- the
  // file system's times are coarse, so a little slack.
  const QDateTime started = QDateTime::currentDateTime().addSecs(-2);

  QProcess process;
  prepare(process, command, files.dir);
  process.setProcessChannelMode(QProcess::MergedChannels);

  QProgressDialog progress(QObject::tr("Compiling %1...").arg(srcName),
                           QObject::tr("Cancel"), 0, 0, parent);
  progress.setWindowTitle(QObject::tr("Compile"));
  progress.setWindowModality(Qt::WindowModal);
  progress.setMinimumDuration(500);
  progress.setAutoClose(false);
  progress.setAutoReset(false);

  QEventLoop loop;
  QTimer     watchdog;
  watchdog.setSingleShot(true);

  bool canceled      = false;
  bool timedOut      = false;
  bool failedToStart = false;

  QObject::connect(&process, &QProcess::readyReadStandardOutput, &loop,
                   [&process, &output]() {
                     output(decodeConsole(process.readAllStandardOutput()),
                            false);
                   });
  QObject::connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
  QObject::connect(&process, &QProcess::errorOccurred, &loop,
                   [&loop, &failedToStart](QProcess::ProcessError error) {
                     if (error != QProcess::FailedToStart) return;
                     failedToStart = true;
                     loop.quit();
                   });
  QObject::connect(&progress, &QProgressDialog::canceled, &loop,
                   [&process, &canceled]() {
                     canceled = true;
                     process.kill();
                   });
  QObject::connect(&watchdog, &QTimer::timeout, &loop, [&process, &timedOut]() {
    timedOut = true;
    process.kill();
  });

  watchdog.start(settings.timeoutSecs * 1000);
  process.start();

  // A failure to start may already have been reported, with nothing
  // left to wait for.
  if (!failedToStart && process.state() != QProcess::NotRunning) loop.exec();

  watchdog.stop();

  // Closing the box emits canceled() -- which must not count as Cancel.
  QObject::disconnect(&progress, nullptr, &loop, nullptr);
  progress.close();

  output(decodeConsole(process.readAllStandardOutput()), false);

  if (failedToStart) {
    message = QObject::tr("Could not start the compiler \"%1\": %2")
                  .arg(setup->name, process.errorString());
    return Result::Failed;
  }

  if (canceled) {
    message = QObject::tr("The compile of %1 was canceled.").arg(srcName);
    return Result::Canceled;
  }

  if (timedOut) {
    message = QObject::tr(
                  "The compile of %1 did not finish within %2 seconds and was "
                  "stopped (TimeoutSecs in %3).")
                  .arg(srcName)
                  .arg(settings.timeoutSecs)
                  .arg(Prefs::fileName(Prefs::SettingsFile::DllTools));
    return Result::Failed;
  }

  if (process.exitStatus() == QProcess::CrashExit) {
    message = QObject::tr("The compiler \"%1\" crashed.").arg(setup->name);
    return Result::Failed;
  }

  const int       exitCode = process.exitCode();
  const QFileInfo dll(files.dllPath);
  const bool      written = dll.exists() && dll.lastModified() >= started;

  if (exitCode != 0) {
    message =
        QObject::tr(
            "%1 was not built: the compiler reported errors (exit code %2).")
            .arg(dllName)
            .arg(exitCode);

    // The commonest cause that is not in the source.
    if (dll.exists() && !written)
      message +=
          QObject::tr(" If %1 is loaded by a running simulation -- here or in "
                      "QSpice -- it cannot be replaced until that ends.")
              .arg(dllName);
    return Result::Failed;
  }

  if (!written) {
    message =
        QObject::tr("The compiler finished without errors, but did not write "
                    "%1.")
            .arg(native(files.dllPath));
    return Result::Failed;
  }

  message = QObject::tr("%1 built.").arg(dllName);
  return Result::Built;
}

} // namespace DllTools
