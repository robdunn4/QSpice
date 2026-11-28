#include "MainWin.h"

#include <QApplication>
#include <QMessageBox>
#include <QPushButton>

// Inside the block too: it brings in Qt headers of its own.
#include "DllTools.h"

#include <AppLog.h>
#include <AppStyle.h>
#include <QSpiceInstall.h>
#include <QSpicePrefs.h>
#include <QSpiceStyle.h>
#include <RenderStyle.h>

#include "InputPrefs.h"
#include "QSpiceShadow.h"
#include "Version.h"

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

  // QSpice's own settings. Loaded regardless of the checks above: the
  // colors come from here, and a Debug build that carries on past a
  // missing installation still wants to draw in the right colors if
  // they are available.
  sch::link::prefs::load(vendorKey);

  // Settings whose first value is QSpice's, now that it has been read --
  // see Prefs::importQSpiceDefaults().
  prefs.importQSpiceDefaults();

  // QSchEdit draws with its OWN copies of these, kept in its ini -- see
  // QSpiceShadow. Applied before the first style is made. Anything QSpice
  // changed while QSchEdit was closed is asked about once the window is
  // up (MainWin::checkQSpiceSettings()).
  QSpiceShadow::compare();
  //
  // QSchEdit's own colors go on top of QSpice's (Prefs::applyOwnColors()).
  RenderStyle style = qspiceRenderStyle();
  prefs.applyOwnColors(style);
  RenderStyle::setCurrent(style);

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
                      "QInstallDirKey in the [QSpice] section of the "
                      "settings file.");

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

} // namespace

int main(int argc, char *argv[]) {
  QApplication application(argc, argv);

  // Checked toolbar toggles drawn pressed in rather than highlighted --
  // before any window, so every one is drawn that way.
  sch::app::AppStyle::install();

  sch::app::log::install(QString::fromLatin1(Version::kProgramName));

  // The log file only if the .ini asks for one ([Log] MaxSizeKB): off by
  // default in a release build, 1 MB in a debug build. Messages so far
  // were held, and are written or dropped now.
  constexpr int kDefaultLogKB = Version::kIsDebugBuild ? 1024 : 0;
  sch::app::log::configure(Prefs::iniFilePath(), kDefaultLogKB);

  if (!checkInstallation()) return 1;

  MainWin mainWin;

  // The command line, minus the program name: a file to open, or what
  // another instance asked for -- see AppInstances. False means the
  // file was already open elsewhere and that window was brought forward
  // instead, so this one never appears.
  if (!mainWin.startWith(application.arguments().mid(1))) return 0;

  mainWin.show();

  return application.exec();
}
