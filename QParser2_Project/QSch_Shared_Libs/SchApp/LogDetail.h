#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

class QProcess;

// Descriptions of the things a failure was working with, for the
// diagnostic log (Robert, 2026-12-17).  Where something fails, the log
// should say what was attempted, its inputs, and the underlying reason;
// these describe the inputs the same way everywhere:
//
//   qWarning().noquote() << "Paste: picture not read." << logdetail::
//       clipboard() << logdetail::image(bytes);
//
// Each returns one line, without a trailing period, safe to put in a
// log line.  None of them changes anything or shows anything.
//
// No moc.
namespace sch::app::logdetail {

// What the clipboard holds: Each format Qt offers with its size, and the
// image Qt makes of it, if any.  "Clipboard: empty" when it holds
// nothing.
QString clipboard();

// A file: Its path, size, and last change; or that it does not exist, is
// a folder, or cannot be read.  `headBytes` > 0 adds its first bytes (see
// bytesHead()), for a file whose header is in question.
QString file(const QString &path, int headBytes = 0);

// A picture's bytes: Their size, the format Qt recognizes, its size in
// pixels, and Qt's reason when it cannot read it.
QString image(const QByteArray &bytes);

// The first `count` bytes, as hexadecimal and as text with anything not
// printable shown as '.': "42 4D 36 ... |BM6...|".
QString bytesHead(const QByteArray &bytes, int count = 16);

// A process that ran or failed to: Its program, arguments, folder, its
// error if it did not start or crashed, and its exit code.
QString process(const QProcess &process);

// The end of a program's output, at most `maxLines` lines, as one line
// with " | " between them -- for a failed run's own explanation.
QString tail(const QString &text, int maxLines = 8);

// Everything the clipboard holds, as files for a report: Each format Qt
// offers, named for it ("text_plain.txt", "image_png.png"), and the
// image Qt makes of it as "image_as_PNG.png".  Empty bytes are left out.
QList<QPair<QString, QByteArray>> clipboardFiles();

// For a diagnostic report: A copy of the file at `path` as it is now, as
// "Problem_Files/<name>" -- see sch::app::log::keepCopy().
void keepFileCopy(const QString &path);

// For a diagnostic report: Everything on the clipboard now, as
// "Problem_Files/Clipboard/<format>", with `tried` -- what the program tried
// to read, as (name, bytes) -- beside it.  A later failed paste's go in
// "Clipboard_2", "Clipboard_3", ...
void keepClipboardCopy(const QList<QPair<QString, QByteArray>> &tried = {});

// `name` safe as a file name: Anything but letters, digits, '.', '_',
// and '-' as '_', at most 80 characters.  ClipInspectDlg's too.
QString safeFileName(const QString &name);

// `text` in quotes, cut short past `maxChars`, line breaks as " | ".
QString quoted(const QString &text, int maxChars = 200);

} // namespace sch::app::logdetail
