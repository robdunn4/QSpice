#include "AppLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QMessageBox>
#include <QMutex>
#include <QMutexLocker>
#include <QPointer>
#include <QStringList>
#include <QSysInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <functional>

namespace sch::app::log {
namespace {

// Set once, by install().
QString programName = QStringLiteral("program");

// Until start(): Messages held here.
enum class State { Holding, Writing, Failed };
State       state = State::Holding;
QStringList held;

// The header's size in bytes: Kept when the oldest lines are dropped.
qint64 headerBytes = 0;

// Messages can come from any thread.
QMutex &logMutex() {
  static QMutex mutex;
  return mutex;
}

// The temporary files' names: "<program>_diag_<pid>.log" for the log and
// "<program>_diag_<pid>_<n>.tmp" for kept copies, in the temp folder.  The
// pid keeps instances apart; the sweep in start() matches the pattern.
QString filePattern() { return programName + QStringLiteral("_diag_*"); }

QString filePath() {
  return QDir(QDir::tempPath())
      .filePath(QStringLiteral("%1_diag_%2.log")
                    .arg(programName)
                    .arg(QCoreApplication::applicationPid()));
}

// ---------------------------------------------------------------------
// A temporary file that cannot outlive the process: Opened
// delete-on-close on Windows; elsewhere opened and then unlinked at once,
// which has the same effect.  All access is through its one handle,
// under logMutex().  The log is one; each kept copy (keepCopy()) another.
class TempFile {
public:
  TempFile()                            = default;
  TempFile(const TempFile &)            = delete;
  TempFile &operator=(const TempFile &) = delete;

#ifdef Q_OS_WIN
  ~TempFile() {
    if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
  }

  bool open(const QString &path) {
    // No FILE_SHARE_DELETE: Another instance's sweep cannot delete a
    // file that is in use.
    handle = CreateFileW(
        reinterpret_cast<const wchar_t *>(
            QDir::toNativeSeparators(path).utf16()),
        GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    return handle != INVALID_HANDLE_VALUE;
  }

  qint64 size() const {
    LARGE_INTEGER size;
    if (!GetFileSizeEx(handle, &size)) return 0;
    return static_cast<qint64>(size.QuadPart);
  }

  void append(const QByteArray &bytes) {
    seekTo(size());
    DWORD written = 0;
    WriteFile(handle, bytes.constData(), static_cast<DWORD>(bytes.size()),
              &written, nullptr);
  }

  QByteArray readAll() {
    const qint64 total = size();
    QByteArray   bytes(static_cast<qsizetype>(total), '\0');
    seekTo(0);
    DWORD read = 0;
    if (!ReadFile(handle, bytes.data(), static_cast<DWORD>(total), &read,
                  nullptr))
      read = 0;
    bytes.resize(static_cast<qsizetype>(read));
    return bytes;
  }

  void replaceAll(const QByteArray &bytes) {
    seekTo(0);
    DWORD written = 0;
    WriteFile(handle, bytes.constData(), static_cast<DWORD>(bytes.size()),
              &written, nullptr);
    SetEndOfFile(handle);
  }

protected:
  void seekTo(qint64 pos) {
    LARGE_INTEGER to;
    to.QuadPart = pos;
    SetFilePointerEx(handle, to, nullptr, FILE_BEGIN);
  }

  HANDLE handle = INVALID_HANDLE_VALUE;
#else
  bool open(const QString &path) {
    file.setFileName(path);
    if (!file.open(QIODevice::ReadWrite | QIODevice::Truncate)) return false;
    QFile::remove(path); // unlinked: gone when the process ends
    return true;
  }

  qint64 size() const { return file.size(); }

  void append(const QByteArray &bytes) {
    file.seek(file.size());
    file.write(bytes);
    file.flush();
  }

  QByteArray readAll() {
    file.seek(0);
    return file.readAll();
  }

  void replaceAll(const QByteArray &bytes) {
    file.resize(0);
    file.seek(0);
    file.write(bytes);
    file.flush();
  }

protected:
  QFile file;
#endif
};

TempFile logFile;

// Copies kept by keepCopy(): The file, and its name for a report.
struct KeptCopy {
  QString   name;
  TempFile *file = nullptr;
};
QList<KeptCopy> keptCopies; // under logMutex()

// Past kMaxBytes: The header, a note, and the newest half, from a line
// start.
void dropOldest() {
  const QByteArray all  = logFile.readAll();
  qint64           from = all.size() - kMaxBytes / 2;
  if (from <= headerBytes) return;
  const qsizetype lineStart = all.indexOf('\n', static_cast<qsizetype>(from));
  if (lineStart < 0) return;

  const QByteArray note =
      QStringLiteral("... %1 bytes of older lines dropped ...\n")
          .arg(static_cast<qint64>(lineStart + 1) - headerBytes)
          .toUtf8();
  logFile.replaceAll(all.left(static_cast<qsizetype>(headerBytes)) + note +
                     all.mid(lineStart + 1));
}

void writeLine(const QString &line) {
  logFile.append((line + QLatin1Char('\n')).toUtf8());
  if (logFile.size() > kMaxBytes) dropOldest();
}

// ---------------------------------------------------------------------

QString timestamp() {
  return QDateTime::currentDateTime().toString(
      QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
}

const char *severityLbl(QtMsgType type) {
  switch (type) {
  case QtDebugMsg:
    return "DEBUG";
  case QtInfoMsg:
    return "INFO";
  case QtWarningMsg:
    return "WARNING";
  case QtCriticalMsg:
    return "CRITICAL";
  case QtFatalMsg:
    return "FATAL";
  default:
    return "UNKNOWN";
  }
}

QString formatLogLine(QtMsgType type, const QMessageLogContext &context,
                      const QString &message) {
  QString location = QStringLiteral("unknown");
  if (context.file != nullptr) {
    location = QStringLiteral("%1:%2")
                   .arg(QString::fromUtf8(context.file))
                   .arg(context.line);
    if (context.function != nullptr)
      location +=
          QStringLiteral(" (%1)").arg(QString::fromUtf8(context.function));
  }

  return QStringLiteral("%1 <%2> [%3] %4 - %5")
      .arg(timestamp(), QString::number(QCoreApplication::applicationPid()),
           QString::fromLatin1(severityLbl(type)), location, message);
}

void forwardToDebugOutput(const QString &line) {
  // Messages are visible in the debugger's Output window (or on stderr)
  // whether or not the file is open.
#ifdef Q_OS_WIN
  OutputDebugStringW(
      reinterpret_cast<const wchar_t *>((line + QStringLiteral("\n")).utf16()));
#else
  fprintf(stderr, "%s\n", qPrintable(line));
#endif
}

// Writes `line`, or holds it until start().  Under the lock.
void record(const QString &line) {
  if (state == State::Holding) held.append(line);
  else if (state == State::Writing) writeLine(line);
}

// ---------------------------------------------------------------------
// Critical messages: Repeats of the same one counted.

QHash<QString, int> criticalCounts; // under logMutex()

void qtMessageHandler(QtMsgType type, const QMessageLogContext &context,
                      const QString &message) {
  QString line = formatLogLine(type, context, message);

  {
    const QMutexLocker lock(&logMutex());

    if (type == QtCriticalMsg) {
      const QString key   = (context.file != nullptr)
                                ? QStringLiteral("%1:%2")
                                    .arg(QString::fromUtf8(context.file))
                                    .arg(context.line)
                                : message;
      const int     count = ++criticalCounts[key];
      if (count > 1) line += QStringLiteral(" (repeat %1)").arg(count);
    }
    record(line);
  }
  forwardToDebugOutput(line);

  if (type == QtFatalMsg) {
    // A custom message handler replaces Qt's own, including the abort()
    // after a fatal message.  Q_ASSERT failures arrive here, so this is
    // what still stops the program (and breaks into a debugger).
    abort();
  }
}

// ---------------------------------------------------------------------
// Message boxes: Their text, as each is shown.

class BoxWatcher : public QObject {
public:
  using QObject::QObject;

protected:
  bool eventFilter(QObject *watched, QEvent *event) override {
    if (event->type() != QEvent::Show) return false;
    const QMessageBox *box = qobject_cast<const QMessageBox *>(watched);
    if (box == nullptr) return false;

    // Warnings and errors only: Information and questions are not
    // problems.
    const char *level = nullptr;
    if (box->icon() == QMessageBox::Critical) level = "Error";
    else if (box->icon() == QMessageBox::Warning) level = "Warning";
    if (level == nullptr) return false;

    QString text = box->text();
    if (!box->informativeText().isEmpty())
      text += QStringLiteral(" | ") + box->informativeText();
    boxShown(QString::fromLatin1(level), box->windowTitle(), text);
    return false;
  }
};

} // namespace

void boxShown(const QString &level, const QString &title, const QString &text) {
  // One line: Its lines joined, blank ones dropped.
  const QString shown = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)
                            .join(QStringLiteral(" | "));
  const QString line =
      QStringLiteral("%1 <%2> [WARNING] %3 box shown: \"%4\" %5")
          .arg(timestamp(), QString::number(QCoreApplication::applicationPid()),
               level, title, shown);
  {
    const QMutexLocker lock(&logMutex());
    record(line);
  }
  forwardToDebugOutput(line);
}

void install(const QString &name) {
  if (!name.isEmpty()) programName = name;
  qInstallMessageHandler(qtMessageHandler);
}

void start(const QString &header) {
  // Leftovers first: Logs of this program no running instance holds
  // open.  A live one cannot be deleted (see TempFile::open()).
  const QDir        temp(QDir::tempPath());
  const QStringList stale = temp.entryList({filePattern()}, QDir::Files);
  int               swept = 0;
  for (const QString &name : stale)
    if (QFile::remove(temp.filePath(name))) ++swept;

  QStringList pending;
  {
    const QMutexLocker lock(&logMutex());
    if (state != State::Holding) return;

    if (!logFile.open(filePath())) {
      // Nowhere to write: Messages still reach the debugger output.
      state = State::Failed;
      held.clear();
      return;
    }

    QString text = header;
    if (!text.endsWith(QLatin1Char('\n'))) text += QLatin1Char('\n');
    text += QStringLiteral("Log started %1, process %2\n%3\n")
                .arg(timestamp())
                .arg(QCoreApplication::applicationPid())
                .arg(QString(72, QLatin1Char('-')));
    const QByteArray bytes = text.toUtf8();
    logFile.append(bytes);
    headerBytes = bytes.size();

    state = State::Writing;
    pending.swap(held);
    for (const QString &line : pending) writeLine(line);
  }

  if (swept > 0) qInfo("Log: %d leftover log file(s) deleted", swept);
}

void configure(const QString &, int) {
  start(QStringLiteral("%1\n%2\n")
            .arg(programName, QSysInfo::prettyProductName()));
}

QByteArray contents() {
  const QMutexLocker lock(&logMutex());
  if (state != State::Writing) return QByteArray();
  return logFile.readAll();
}

QString reportFileName() { return programName + QStringLiteral(".log"); }

void keepCopy(const QString &name, const QByteArray &bytes) {
  const QMutexLocker lock(&logMutex());

  TempFile     *file = new TempFile;
  const QString path =
      QDir(QDir::tempPath())
          .filePath(QStringLiteral("%1_diag_%2_%3.tmp")
                        .arg(programName)
                        .arg(QCoreApplication::applicationPid())
                        .arg(keptCopies.size() + 1));
  if (!file->open(path)) {
    delete file;
    return;
  }
  file->append(bytes);

  // A name used already -- the same file failing twice -- gets "_2",
  // "_3", ... before its extension ("Problem_Files/Amp_2.qsch").
  const std::function<bool(const QString &)> used =
      [](const QString &candidate) {
        for (const KeptCopy &copy : keptCopies)
          if (copy.name.compare(candidate, Qt::CaseInsensitive) == 0)
            return true;
        return false;
      };
  QString unique = name;
  for (int n = 2; used(unique); ++n) {
    const int slash = static_cast<int>(name.lastIndexOf(QLatin1Char('/')));
    const int dot   = static_cast<int>(name.lastIndexOf(QLatin1Char('.')));
    const int at    = (dot > slash) ? dot : static_cast<int>(name.size());
    unique = name.left(at) + QStringLiteral("_%1").arg(n) + name.mid(at);
  }
  keptCopies.append({unique, file});
}

QList<QPair<QString, QByteArray>> copies() {
  const QMutexLocker                lock(&logMutex());
  QList<QPair<QString, QByteArray>> out;
  for (const KeptCopy &copy : keptCopies)
    out.append({copy.name, copy.file->readAll()});
  return out;
}

QStringList copyNames() {
  const QMutexLocker lock(&logMutex());
  QStringList        names;
  for (const KeptCopy &copy : keptCopies) names.append(copy.name);
  return names;
}

void watchMessageBoxes() {
  QCoreApplication *app = QCoreApplication::instance();
  if (app == nullptr) return;
  static QPointer<BoxWatcher> watcher;
  if (watcher != nullptr) return;
  watcher = new BoxWatcher(app);
  app->installEventFilter(watcher);
}

} // namespace sch::app::log
