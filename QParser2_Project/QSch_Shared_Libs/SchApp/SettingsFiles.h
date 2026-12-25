#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// Where a program keeps its settings files, and whether each may be
// saved (Robert, 2026-12-20 and 2026-12-21).
//
// Every settings file lives in one folder in the user's Documents:
//   - Release: Documents\<Program>\Preferences.
//   - Debug: Documents\<Program>\Preferences_Debug, so a Debug build
//     never touches a Release build's settings.
// Documents as Windows has it, so a folder moved to OneDrive or a network
// share is followed.  One folder for every version: The [File] section
// below keeps an older build from damaging a newer build's files.
// Nothing goes in %APPDATA% or the registry, and the program's own
// folder need not be writable.
//
// Every file carries a section saying what it is:
//
//     [File]
//     Kind=QSchEdit.Input
//     Version=1
//     WrittenBy=QSchEdit 0.6.15
//
// Version is the layout of that kind of file, not the program's version.
// Each kind has its own number, raised only when an old file would need
// converting -- a key renamed or moved, or a value whose meaning
// changes.  A new key doesn't count: A file without it gets the default.
// (Qt writes sections in alphabetical order, so [File] is found by name
// rather than by being first.)
//
// A file is used where it is but never saved -- it is read through a
// session copy in the temp folder, and changes to it last until the
// program exits -- when:
//   - The Preferences folder can't be written.
//   - The file is read-only.
//   - A newer build wrote it (its Version is higher than this build
//     knows), so an older build run once can't damage it.
// A file that says it is a different Kind is not used at all: The
// program starts from defaults and leaves the file as it is.
//
// Callers need not care which: They open path(name) as always.  Each
// case is logged.
//
// Migration: None yet.  The first layout change adds its steps here,
// with a backup of the old file and a notice in an older build -- see
// the design notes, section 3.
namespace sch::app::settings {

struct FileSpec {
  QString name;        // "QSchEdit_Input.ini"
  QString kind;        // "QSchEdit.Input"
  int     version = 1; // This build's layout of that kind

  // The program writes the file itself, keeping comments QSettings would
  // drop: setUp() checks its Kind and Version but writes nothing, and
  // the program writes the [File] section.
  bool ownFormat = false;
};

// The folder the program's own files are in (Built_Ins, the help): The
// exe's folder in a Release build.  A Debug build uses the Visual Studio
// project folder, two levels above
// <project>\x64\<Configuration>\<program>.exe, so every Debug
// configuration shares one set of files.
QString programFolder();

// Documents\<program>: Where the program keeps what belongs to the
// user -- Preferences, and in QSchEdit, Projects.  <program> is the name
// given to setUp() -- before it, the application's name.
QString documentsFolder();

// <documentsFolder()>\Preferences, or Preferences_Debug in a Debug build.
QString folder();

// Once at startup, before any settings are read.  Creates the folder,
// checks it can be written, and checks each file in `files`.  Logs a
// line for each name in `oldNames` found in programFolder() -- settings
// files from before the Preferences folder, which are not used.
//
// `program` names the folder in Documents.  `writtenBy` is the program
// and its version, for WrittenBy.  Returns an empty string when the
// folder can be written, or else the reason it can't, without a closing
// period.
QString setUp(const QString &program, const QString &writtenBy,
              const QList<FileSpec> &files, const QStringList &oldNames);

// The file to open for `name`: The file in folder(), or its session copy
// when it isn't saved.
QString path(const QString &name);

// The file in folder(), whether or not it is saved -- for messages.
QString folderPath(const QString &name);

// Whether changes to `name` are saved.
bool saves(const QString &name);

// The files from setUp() that exist in folder(), for a diagnostic report.
QStringList existingFiles();

// Whether setUp() has been called: A program not yet using a Preferences
// folder never calls it.
bool isSetUp();

// What setUp() returned: Empty, or why the folder can't be written.
QString folderProblem();

} // namespace sch::app::settings
