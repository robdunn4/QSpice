#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <functional>

class QWidget;

// A diagnostic report (Robert, 2026-12-17): One zip file the user saves
// and sends with a problem report.  Nothing is sent by the program.
//
// The program says what may go in -- the log, its Output consoles, the
// document, the files it uses, its settings -- as Items; the user checks
// which, picks where to save, and is then told how to report the problem.
//
// A program's error messages may offer it as a button (Robert,
// 2026-12-18).  Help > Save Diagnostic Report... is for everything else:
// Something that looks wrong with no error, or a schematic to send.  It
// is saved from the window where the problem happened, before closing it:
// Each window is a process with its own log, deleted when it closes.
//
// No moc.
namespace sch::app::report {

// The help ID of its dialogs' Help button and F1: The help on reporting a
// problem.  Each program maps it to its page (QSchEdit: diagnostics).
inline constexpr const char *kHelpId = "report.problem";

// One file in the zip: `name` is its path inside the zip ("Settings/
// QSchEdit.ini"); the content is `bytes`, or the file at `path` read
// when the zip is written.
struct Entry {
  QString    name;
  QString    path;
  QByteArray bytes;
};

// One checkbox in the dialog.
struct Item {
  QString label;                         // "Files the schematic uses"
  QString note;                          // a line under it, may be empty
  bool    checked     = true;            // to start with
  bool    recommended = false;           // "(Recommended)" after the label
  bool    always      = false;           // checked and cannot be unchecked
  std::function<QList<Entry>()> entries; // called when saving
};

// Help > Save Diagnostic Report...: The dialog, then the zip, then how to
// report.  The save dialog starts in `startFolder` if it is there
// (Robert, 2026-12-18: The schematic's), in Documents otherwise.  The
// zip's path, or empty if cancelled or not written.
QString save(QWidget *parent, const QString &programName,
             const QList<Item> &items, const QString &startFolder = QString());

// A zip of `entries`, deflated, names in UTF-8.  False, with the reason
// in `error`, if a file cannot be read or the zip cannot be written.
bool writeZip(const QString &zipPath, const QList<Entry> &entries,
              QString &error);

} // namespace sch::app::report
