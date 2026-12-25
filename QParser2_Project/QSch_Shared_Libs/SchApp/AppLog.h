#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

// The program's diagnostic log (Robert, 2026-12-17): Always on, one file
// per process in the user's temp folder, never left behind.
//
// The file is opened DELETE-ON-CLOSE: Windows deletes it however the
// process ends -- normal exit, crash, or Task Manager -- so no log is
// ever left on the user's machine.  Its only use is a diagnostic report
// (DiagReport), which reads it through the same open handle.  A run
// that crashes loses its log; that is accepted.
//
// Each start also deletes leftover logs of this program that no running
// instance holds open -- left by a power cut or a Windows crash, when
// the delete-on-close never happened.
//
// Contents:
//   - A HEADER, first: Everything Help > About shows (aboutText()), and
//     whatever else the program passes to start().
//   - Every qInfo/qWarning/qCritical/qFatal message, as before, each with
//     its date, time, process id, severity, and source location.
//   - The text of every warning and error box shown
//     (watchMessageBoxes()).
//
// Beside the log, copies of what could not be read (keepCopy()).
//
// What helps diagnose a problem is the detail where something failed:
// What was attempted, its inputs, and the underlying reason -- see
// LogDetail for the helpers that describe them.  A trail of the user's
// commands and edits was tried and dropped (Robert, 2026-12-17): It
// says what was done but not what went wrong.
//
// Past kMaxBytes the oldest lines are dropped, the header kept.  There is
// no setting: The former [Log] MaxSizeKB is ignored.
//
// Messages always reach the debugger output too (OutputDebugString, or
// stderr off Windows).  Debug and release builds behave the same.
//
// Two steps, early in main(), after constructing QApplication:
//
//   install()  -- At once: Messages from here on are HELD in memory;
//   start()    -- The file is opened, the header and the held messages
//                 written, and later ones follow.
namespace sch::app::log {

// Where the oldest lines start being dropped.
inline constexpr qint64 kMaxBytes = 5 * 1024 * 1024;

void install(const QString &programName);

// Opens the log, writes `header` -- normally aboutText() -- then the
// messages held since install().  Call once.
void start(const QString &header);

// For a program not yet moved to start() (QSchView): Starts the log with
// a short header.  `iniPath` and `defaultMaxKB` are no longer used.
void configure(const QString &iniPath, int defaultMaxKB);

// The whole log so far, header first, as UTF-8 text.
QByteArray contents();

// The log's file name, for a report: "<programName>.log".
QString reportFileName();

// A copy of what failed to be read -- a file that would not parse, the
// clipboard of a paste that failed -- kept for a report as `name`
// ("Problem_Files/Amp.qsch") (Robert, 2026-12-17).  Kept at once, so the
// report has it as it was, in a temporary file handled like the log:
// Deleted however the process ends, swept at the next start otherwise.
void keepCopy(const QString &name, const QByteArray &bytes);

// The copies kept so far, as (name, bytes), oldest first.
QList<QPair<QString, QByteArray>> copies();

// Their names only, for the report dialog.
QStringList copyNames();

// The text of every warning and error box shown, as a WARNING line.
// Call once, after start().
void watchMessageBoxes();

// The line watchMessageBoxes() writes, for a box of the program's own
// that is not a QMessageBox: `level` "Error" or "Warning", the box's
// title, and its text.
void boxShown(const QString &level, const QString &title, const QString &text);

} // namespace sch::app::log
