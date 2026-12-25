#include "MainWin.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>

#include <string>

// Inside the block too: it brings in Qt headers of its own.
#include "DllTools.h"

#include <AboutBox.h>
#include <AppLog.h>
#include <AppStyle.h>
#include <IpcViewer.h>
#include <QSpiceInstall.h>
#include <QSpicePrefs.h>
#include <QSpiceStyle.h>
#include <RenderStyle.h>
#include <SchItemRect.h>
#include <SettingsFiles.h>

#include "AppInstances.h"
#include "InputPrefs.h"
#include "Version.h"

// Before windows.h, always: It defines min and max as macros otherwise.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <shobjidl.h> // SetCurrentProcessExplicitAppUserModelID

#pragma comment(lib, "shell32.lib")

// SchRender names used in this file.
using sch::render::RenderStyle;

// SchApp names used in this file.
using sch::app::qspiceRenderStyle;

namespace {

// Checks the QSpice installation before any window exists, so a failure
// is reported cleanly instead of surfacing later as wrong colors or an
// empty symbol browser.
//
// Returns true to carry on. A Release build stops on any problem; a
// DEBUG build offers to continue anyway, because developing and testing
// on a machine without QSpice installed is a legitimate thing to do.
bool checkInstallation() {
  // Our own ini, read just for the one setting needed here. The window
  // reads it again for everything else.
  Prefs prefs;
  prefs.load();

  // Missing defaults written, so each appears in the ini the first time,
  // where it can be found and edited -- an unwritten default is a
  // setting nobody knows exists. ONLY missing ones: other instances may
  // be running, and nothing already in the file is overwritten.
  prefs.writeMissingDefaults();

  // And the C++ DLL tools' own file, for the same reason -- see DllTools.
  DllTools::writeIfMissing();

  const QString vendorKey = prefs.qInstallDirKey();
  QStringList   problems  = sch::link::install::verify(vendorKey);

  // QSpice's own settings. Loaded regardless of the checks above: The
  // user symbol folders are first taken from here, and the canvas color
  // pictures are blended with.
  sch::link::prefs::load(vendorKey);

  // Settings whose first value is QSpice's, now that it has been read --
  // see Prefs::importQSpiceDefaults().  The user symbol folders are one:
  // QSchEdit's own from then on, given to sch::link::prefs so everything
  // that reads them there gets QSchEdit's (Robert, 2026-12-24).
  prefs.importQSpiceDefaults();
  sch::link::prefs::useValue(QStringLiteral("UserSymbolDirectories"),
                             prefs.userSymbolDirectoriesText());

  // The screen is drawn with QSchEdit's theme, not QSpice's colors
  // (Robert, 2026-12-24): The shipped values, with the user's from
  // QSchEdit_Themes.ini over them.  Prefs::load() took QSchEdit's own
  // colors from it already.
  // QSchEdit's whole look set to match first, so Follow Windows reads it.
  sch::app::themes::applyAppScheme(prefs.screenThemeChoice());
  const sch::app::themes::Values theme = Prefs::readTheme(prefs.screenTheme());
  RenderStyle                    style;
  sch::app::themes::applyTo(theme, style);
  style.defaultTextSize = prefs.newTextSize();
  prefs.applyOwnColors(style);
  RenderStyle::setCurrent(style);

  // Pictures' clear areas are blended with QSpice's canvas color, which
  // QSpice shows there -- it ignores transparency (SchItemRect).  QSpice's
  // own color, not the theme's: The blend is written into the file.
  sch::render::SchItemRect::setMatteColor(qspiceRenderStyle().background);

  if (!sch::link::prefs::loaded())
    problems.append(
        QObject::tr("QSpice's preferences were not found in the registry "
                    "under:\n  %1")
            .arg(sch::link::prefs::keyPath()));

  if (problems.isEmpty()) return true;

  const QString title = QObject::tr("%1 %2")
                            .arg(QString::fromLatin1(Version::kProgramName))
                            .arg(QString::fromStdString(Version::versionStr()));

  QString text = QObject::tr("QSpice does not appear to be installed "
                             "correctly.\n\n");
  text += problems.join(QStringLiteral("\n\n"));
  text += QObject::tr("\n\nThe registry location can be changed with "
                      "QInstallDirKey in the [QSpice] section of %1 in the "
                      "Preferences folder:\n  %2")
              .arg(Prefs::fileName(Prefs::SettingsFile::Preferences),
                   QDir::toNativeSeparators(sch::app::settings::folder()));

  QMessageBox box(QMessageBox::Critical, title, text);

  if (!Version::kIsDebugBuild) {
    box.setStandardButtons(QMessageBox::Close);
    box.exec();
    return false;
  }

  // DEBUG only: the choice to carry on.
  QPushButton *continueBtn =
      box.addButton(QObject::tr("Continue Anyway"), QMessageBox::AcceptRole);
  QPushButton *exitBtn =
      box.addButton(QObject::tr("Exit"), QMessageBox::RejectRole);
  box.setDefaultButton(exitBtn);

  box.exec();
  return box.clickedButton() == continueBtn;
}

// Writes `text` for -version, -help, or a command-line error where the
// person who typed the command can see it:
//   - Redirected to a file or a pipe ("QSchEdit -version > v.txt"):
//     Written there.
//   - Typed at a command prompt: Written to that console.  QSchEdit is
//     a Windows program so the prompt has come back already and the
//     text appears after it.
// False when there is neither (a shortcut, Run, Explorer): The caller
// shows it in a window instead.
bool writeToConsole(const QString &text, bool isError) {
  const HANDLE handle =
      GetStdHandle(isError ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
  if (handle != nullptr && handle != INVALID_HANDLE_VALUE) {
    const DWORD type = GetFileType(handle);
    if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE) {
      QString crlf = text;
      crlf.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
      const QByteArray bytes   = crlf.toUtf8();
      DWORD            written = 0;
      return WriteFile(handle, bytes.constData(),
                       static_cast<DWORD>(bytes.size()), &written,
                       nullptr) != 0;
    }
  }

  if (!AttachConsole(ATTACH_PARENT_PROCESS)) return false;

  const HANDLE console =
      CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                  nullptr, OPEN_EXISTING, 0, nullptr);
  if (console == INVALID_HANDLE_VALUE) {
    FreeConsole();
    return false;
  }

  // A blank line first to start clear of the prompt already shown.
  const std::wstring wide    = (QStringLiteral("\n") + text).toStdWString();
  DWORD              written = 0;
  const BOOL         ok =
      WriteConsoleW(console, wide.c_str(), static_cast<DWORD>(wide.size()),
                    &written, nullptr);
  CloseHandle(console);
  FreeConsole();
  return ok != 0;
}

// -version: What About > Copy gives -- the program, its libraries, what
// it was built with, the system, and where QUX.exe is.  The first line
// alone is the version.  No main window is opened (Robert, 2026-12-10).
int showVersion() {
  // QUX.exe's path comes from the QSpice installation.  Found here only
  // for the text: Any problem is the window's to report, not -version's.
  Prefs prefs;
  prefs.load();
  sch::link::install::verify(prefs.qInstallDirKey());

  const QString name    = QString::fromLatin1(Version::kProgramName);
  const QString version = QString::fromStdString(Version::aboutVersionStr());
  if (!writeToConsole(sch::app::aboutText(name, version), false))
    sch::app::showAbout(nullptr, name, version);
  return 0;
}

// -help, and any error in the arguments: The arguments a user can give.
// Errors return 2 for a batch file to test.
int showUsage(const QStringList &errors) {
  const QString title = QString::fromLatin1(Version::kProgramName);
  QString       text;
  if (!errors.isEmpty())
    text = errors.join(QStringLiteral("\n")) + QStringLiteral("\n\n");
  text += AppInstances::usageText();

  const bool isError = !errors.isEmpty();
  if (!writeToConsole(text, isError)) {
    // Fixed-width so the columns line up.
    QMessageBox box(isError ? QMessageBox::Critical : QMessageBox::Information,
                    title,
                    QStringLiteral("<pre>%1</pre>").arg(text.toHtmlEscaped()));
    box.setTextFormat(Qt::RichText);
    box.exec();
  }
  return isError ? 2 : 0;
}

// Whether QSchEdit gives itself a taskbar app ID (AppUserModelID) and
// gives it to the waveform viewers it launches, so they share its taskbar
// button instead of QSpice's (Robert, 2026-12-23).  False rolls it back:
// The taskbar groups by program file again.
constexpr bool kOwnTaskbarGroup = true;

// Before any window is shown.  "QParser2.QSchEdit", ".Debug" for a Debug
// build, then a short code from the program's folder, so separate copies
// keep separate buttons as they would by program file.
void setTaskbarGroup() {
  if (!kOwnTaskbarGroup) return;

  const QByteArray folder =
      QDir::toNativeSeparators(QCoreApplication::applicationDirPath())
          .toLower()
          .toUtf8();
  const QString code = QString::fromLatin1(
      QCryptographicHash::hash(folder, QCryptographicHash::Sha1)
          .toHex()
          .left(8)
          .toUpper());

  QString appId = QStringLiteral("QParser2.QSchEdit");
#ifdef _DEBUG
  appId += QStringLiteral(".Debug");
#endif
  appId += QStringLiteral(".F") + code;

#ifdef Q_OS_WIN
  const HRESULT result = SetCurrentProcessExplicitAppUserModelID(
      reinterpret_cast<PCWSTR>(appId.utf16()));
  if (FAILED(result)) return; // the viewers are left alone too
#endif
  sch::link::IpcViewer::setTaskbarAppId(appId);
}

} // namespace

int main(int argc, char *argv[]) {
  QApplication application(argc, argv);

  // QSchEdit's own taskbar group, with the waveform viewers it launches
  // in it -- see setTaskbarGroup().
  setTaskbarGroup();

  // Checked toolbar toggles drawn pressed in rather than highlighted --
  // before any window, so every one is drawn that way.
  sch::app::AppStyle::install();

  sch::app::log::install(QString::fromLatin1(Version::kProgramName));

  // Messages from here on are held until the diagnostic log starts,
  // after the installation check -- see below.

  // The command line, minus the program name: A file to open, or what
  // another instance asked for -- see AppInstances.  -version, -help, and
  // any error stop here, before the installation check and without a
  // main window.
  const AppInstances::StartArgs args =
      AppInstances::parseStartArgs(application.arguments().mid(1));
  if (!args.errors.isEmpty()) {
    qWarning().noquote() << "Command line:"
                         << args.errors.join(QStringLiteral("; "));
    return showUsage(args.errors);
  }
  if (args.version) return showVersion();
  if (args.help) return showUsage(QStringList());

  // The Preferences folder in Documents, before anything reads a setting
  // (Robert, 2026-12-21): Created, checked, and each file's [File]
  // section -- see SchApp's SettingsFiles.h.  If it can't be written,
  // settings are used but not saved, and the window says so.
  const QString settingsProblem = Prefs::setUpFiles();

  if (!checkInstallation()) return 1;

  // The diagnostic log (Robert, 2026-12-17): Always on, a temporary file
  // Windows deletes however the program ends -- see AppLog.  Its header
  // is what Help > About shows, QSpice's folder and programs included,
  // which is why it starts after the check above.
  sch::app::log::start(
      sch::app::aboutText(QString::fromLatin1(Version::kProgramName),
                          QString::fromStdString(Version::aboutVersionStr())));
  sch::app::log::watchMessageBoxes();

  MainWin mainWin;

  // False means the file was already open elsewhere and that window was
  // brought forward instead, so this one never appears.
  if (!mainWin.startWith(args)) return 0;

  mainWin.show();
  mainWin.reportSettingsProblem(settingsProblem);

  return application.exec();
}
