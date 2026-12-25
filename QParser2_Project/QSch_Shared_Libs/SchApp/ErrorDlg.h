#pragma once

#include <QString>

#include <functional>

class QWidget;

// A program's message for something that failed (Robert, 2026-12-18):
// Resizable, its text selectable, and Ctrl+C copies all of it, as a
// QMessageBox's does on Windows.  The standard error or warning icon.
//
// A failure whose evidence the program keeps (sch::app::log::keepCopy()) also
// says how to report it, and offers Save Diagnostic Report... beside OK:
// This window's process holds the evidence, so the report has to come from
// this window, before it closes.
//
// Logged as a QMessageBox is (sch::app::log::boxShown()).
//
// No moc.
namespace sch::app::errordlg {

enum class Kind { Error, Warning };

struct Message {
  Kind    kind = Kind::Error;
  QString title; // the window title: "Open", "Paste"
  QString text;  // what failed, and why

  // The file it concerns, if any: On a line of its own under the text,
  // shortened in the middle to fit (PathLabel).  In full in the log and
  // when copied.
  QString path;

  // Shown under the text in a box of their own, in a fixed-width font
  // (clipboard text, records left out).  `detailsIntro`, if any, above.
  QString detailsIntro;
  QString details;

  // For a report: What was kept ("the file", "the clipboard") and what
  // Save Diagnostic Report... does.  No `report`, no button and no
  // paragraph about reporting.
  QString               kept;
  std::function<void()> report;

  // F1 and a Help button (if the program offers help -- see
  // SchHelpRequest.h), if not empty.
  QString helpId;
};

// Modal.  Save Diagnostic Report... closes it, then calls `report`.
void show(QWidget *parent, const Message &message);

// The parser's error for a message: "Line 17: Unknown item type".
QString parseErrorText(const QString &error, int line);

// A message about a file: `what` with the file's name for %1, then the
// reason.  The path itself goes in Message::path.
QString fileMessage(const QString &what, const QString &path,
                    const QString &reason);

} // namespace sch::app::errordlg
