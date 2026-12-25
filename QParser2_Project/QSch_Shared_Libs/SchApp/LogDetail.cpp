#include "LogDetail.h"

#include <QBuffer>
#include <QClipboard>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QLocale>
#include <QMimeData>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

#include "AppLog.h"

namespace sch::app::logdetail {
namespace {

QString bytesText(qint64 bytes) {
  return QObject::tr("%1 bytes").arg(QLocale().toString(bytes));
}

QString native(const QString &path) { return QDir::toNativeSeparators(path); }

} // namespace

QString clipboard() {
  const QClipboard *board = QGuiApplication::clipboard();
  const QMimeData  *mime  = (board != nullptr) ? board->mimeData() : nullptr;
  if (mime == nullptr || mime->formats().isEmpty())
    return QStringLiteral("Clipboard: empty");

  QStringList parts;
  for (const QString &format : mime->formats())
    parts.append(QStringLiteral("%1 %2").arg(
        format, bytesText(mime->data(format).size())));

  QString text =
      QStringLiteral("Clipboard: ") + parts.join(QStringLiteral("; "));
  if (mime->hasImage()) {
    const QImage image = qvariant_cast<QImage>(mime->imageData());
    text += image.isNull() ? QStringLiteral("; Qt image: none")
                           : QStringLiteral("; Qt image: %1 x %2, depth %3")
                                 .arg(image.width())
                                 .arg(image.height())
                                 .arg(image.depth());
  }
  return text;
}

QString file(const QString &path, int headBytes) {
  if (path.isEmpty()) return QStringLiteral("File: (no path)");

  const QFileInfo info(path);
  if (!info.exists())
    return QStringLiteral("File %1: does not exist (folder %2)")
        .arg(native(path), info.absoluteDir().exists()
                               ? QStringLiteral("exists")
                               : QStringLiteral("does not exist"));
  if (info.isDir())
    return QStringLiteral("File %1: is a folder").arg(native(path));

  QString text = QStringLiteral("File %1: %2, changed %3")
                     .arg(native(path), bytesText(info.size()),
                          info.lastModified().toString(Qt::ISODate));
  if (!info.isWritable()) text += QStringLiteral(", read-only");

  if (headBytes > 0) {
    QFile in(path);
    if (in.open(QIODevice::ReadOnly))
      text += QStringLiteral(", starts ") +
              bytesHead(in.read(headBytes), headBytes);
    else text += QStringLiteral(", cannot be read: ") + in.errorString();
  }
  return text;
}

QString image(const QByteArray &bytes) {
  QBuffer buffer;
  buffer.setData(bytes);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer);

  QString text = QStringLiteral("Picture: %1").arg(bytesText(bytes.size()));
  const QByteArray format = reader.format();
  text +=
      format.isEmpty()
          ? QStringLiteral(", format not recognized")
          : QStringLiteral(", %1").arg(QString::fromLatin1(format).toUpper());
  const QSize size = reader.size();
  if (size.isValid())
    text += QStringLiteral(", %1 x %2").arg(size.width()).arg(size.height());

  if (reader.read().isNull())
    text += QStringLiteral(", not readable: ") + reader.errorString();
  text += QStringLiteral(", starts ") + bytesHead(bytes, 8);
  return text;
}

QString bytesHead(const QByteArray &bytes, int count) {
  const QByteArray head = bytes.left(count);
  QString          hex;
  QString          printable;
  for (const char ch : head) {
    const unsigned char byte = static_cast<unsigned char>(ch);
    hex += QStringLiteral("%1 ").arg(byte, 2, 16, QLatin1Char('0')).toUpper();
    printable += (byte >= 0x20 && byte < 0x7F) ? QChar(byte) : QLatin1Char('.');
  }
  if (head.isEmpty()) return QStringLiteral("(no bytes)");
  return hex + QStringLiteral("|") + printable + QStringLiteral("|");
}

QString process(const QProcess &proc) {
  QString text = QStringLiteral("Program %1 %2, in %3")
                     .arg(native(proc.program()),
                          quoted(proc.arguments().join(QLatin1Char(' '))),
                          native(proc.workingDirectory()));

  if (proc.error() != QProcess::UnknownError)
    text += QStringLiteral(", error: ") + proc.errorString();
  if (proc.state() == QProcess::NotRunning &&
      proc.error() != QProcess::FailedToStart)
    text += (proc.exitStatus() == QProcess::CrashExit)
                ? QStringLiteral(", crashed")
                : QStringLiteral(", exit code %1").arg(proc.exitCode());
  return text;
}

QString tail(const QString &text, int maxLines) {
  QStringList lines = text.split(QLatin1Char('\n'));
  while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
    lines.removeLast();
  if (lines.size() > maxLines) lines = lines.mid(lines.size() - maxLines);
  for (QString &line : lines) line = line.trimmed();
  return lines.join(QStringLiteral(" | "));
}

QList<QPair<QString, QByteArray>> clipboardFiles() {
  QList<QPair<QString, QByteArray>> files;
  const QClipboard                 *board = QGuiApplication::clipboard();
  const QMimeData *mime = (board != nullptr) ? board->mimeData() : nullptr;
  if (mime == nullptr) return files;

  // The extension a format's bytes are best opened with.
  const QList<QPair<QString, QString>> kExtensions = {
      {QStringLiteral("text/plain"), QStringLiteral("txt")},
      {QStringLiteral("text/html"), QStringLiteral("html")},
      {QStringLiteral("image/png"), QStringLiteral("png")},
      {QStringLiteral("image/svg+xml"), QStringLiteral("svg")},
      {QStringLiteral("image/jpeg"), QStringLiteral("jpg")},
      {QStringLiteral("image/bmp"), QStringLiteral("bmp")},
      {QStringLiteral("image/gif"), QStringLiteral("gif")},
      {QStringLiteral("image/tiff"), QStringLiteral("tif")},
  };

  for (const QString &format : mime->formats()) {
    const QByteArray bytes = mime->data(format);
    if (bytes.isEmpty()) continue;
    QString ext = QStringLiteral("bin");
    for (const QPair<QString, QString> &known : kExtensions)
      if (format.startsWith(known.first, Qt::CaseInsensitive))
        ext = known.second;
    files.append({safeFileName(format) + QLatin1Char('.') + ext, bytes});
  }

  if (mime->hasImage()) {
    const QImage image = qvariant_cast<QImage>(mime->imageData());
    QByteArray   png;
    QBuffer      buffer(&png);
    if (!image.isNull() && buffer.open(QIODevice::WriteOnly) &&
        image.save(&buffer, "PNG"))
      files.append({QStringLiteral("image_as_PNG.png"), png});
  }
  return files;
}

void keepFileCopy(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return;
  sch::app::log::keepCopy(QStringLiteral("Problem_Files/") +
                              QFileInfo(path).fileName(),
                          file.readAll());
  qInfo().noquote() << "Kept a copy of" << QDir::toNativeSeparators(path)
                    << "for a diagnostic report";
}

void keepClipboardCopy(const QList<QPair<QString, QByteArray>> &tried) {
  QList<QPair<QString, QByteArray>> files = clipboardFiles();
  files.append(tried);

  const QStringList used   = sch::app::log::copyNames();
  QString           folder = QStringLiteral("Problem_Files/Clipboard/");
  for (int n = 2; !used.filter(folder, Qt::CaseInsensitive).isEmpty(); ++n)
    folder = QStringLiteral("Problem_Files/Clipboard_%1/").arg(n);

  int kept = 0;
  for (const QPair<QString, QByteArray> &file : files) {
    if (file.second.isEmpty()) continue;
    sch::app::log::keepCopy(folder + file.first, file.second);
    ++kept;
  }
  qInfo().noquote() << "Kept" << kept
                    << "clipboard file(s) for a diagnostic report";
}

QString safeFileName(const QString &name) {
  static const QRegularExpression kUnsafe(QStringLiteral("[^A-Za-z0-9._-]+"));
  QString                         safe = name;
  safe.replace(kUnsafe, QStringLiteral("_"));
  return safe.left(80);
}

QString quoted(const QString &text, int maxChars) {
  QString one = text;
  one.replace(QStringLiteral("\r\n"), QStringLiteral(" | "));
  one.replace(QLatin1Char('\n'), QStringLiteral(" | "));
  if (one.size() > maxChars) one = one.left(maxChars) + QStringLiteral("...");
  return QLatin1Char('"') + one + QLatin1Char('"');
}

} // namespace sch::app::logdetail
