#include "SettingsFiles.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <memory>

namespace sch::app::settings {

namespace {

#ifdef _DEBUG
constexpr const char *kFolderName = "Preferences_Debug";
#else
constexpr const char *kFolderName = "Preferences";
#endif
constexpr const char *kKindKey      = "File/Kind";
constexpr const char *kVersionKey   = "File/Version";
constexpr const char *kWrittenByKey = "File/WrittenBy";

struct State {
  QString                        program; // The folder in Documents
  bool                           setUp = false;
  QString                        problem;     // Why folder() can't be written
  QStringList                    names;       // From setUp(), in order
  QHash<QString, QString>        sessionPath; // Name -> copy, for unsaved files
  std::unique_ptr<QTemporaryDir> sessionDir;
};

State &state() {
  static State instance;
  return instance;
}

QString native(const QString &path) { return QDir::toNativeSeparators(path); }

// The folder for session copies, made on first use and removed with
// everything in it at exit.  A crash leaves it behind; it holds only
// copies of settings files.
QString sessionFolder() {
  State &st = state();
  if (!st.sessionDir) {
    const QString pattern = QDir::tempPath() + QLatin1Char('/') +
                            QCoreApplication::applicationName() +
                            QStringLiteral("_Settings_XXXXXX");
    st.sessionDir = std::make_unique<QTemporaryDir>(pattern);
  }
  return st.sessionDir->isValid() ? st.sessionDir->path() : QString();
}

// Uses `name` through a session copy: A copy of the file when `copy` is
// true and it exists, otherwise an empty file.  Changes go to the copy.
void useSessionCopy(const QString &name, bool copy) {
  const QString dir = sessionFolder();
  if (dir.isEmpty()) {
    qWarning().noquote() << QStringLiteral(
                                "Settings: No temporary folder for %1; changes "
                                "to it may be saved after all.")
                                .arg(name);
    return;
  }

  const QString target = QDir(dir).filePath(name);
  const QString source = folderPath(name);
  QFile::remove(target);
  if (copy && QFileInfo::exists(source)) {
    QFile::copy(source, target);
    // A copy of a read-only file is read-only too.
    QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner);
  }
  state().sessionPath.insert(name, target);
}

// Whether the folder takes a new file: One is written and removed.
QString writeProblem(const QString &dir) {
  if (!QDir().mkpath(dir))
    return QCoreApplication::translate("settings",
                                       "The folder could not be created.");

  QFile probe(QDir(dir).filePath(QCoreApplication::applicationName() +
                                 QStringLiteral("_Write_Test_%1.tmp")
                                     .arg(QCoreApplication::applicationPid())));
  if (!probe.open(QIODevice::WriteOnly)) return probe.errorString();

  const bool written = probe.write("test") == 4;
  probe.close();
  const QString reason = written ? QString() : probe.errorString();
  probe.remove();
  return reason;
}

} // namespace

QString programFolder() {
#ifdef _DEBUG
  return QDir::cleanPath(QCoreApplication::applicationDirPath() +
                         QStringLiteral("/../.."));
#else
  return QCoreApplication::applicationDirPath();
#endif
}

QString documentsFolder() {
  QString documents =
      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  if (documents.isEmpty())
    documents = QDir(QDir::homePath()).filePath(QStringLiteral("Documents"));

  const QString program = state().program.isEmpty()
                              ? QCoreApplication::applicationName()
                              : state().program;
  return QDir::cleanPath(documents + QLatin1Char('/') + program);
}

QString folder() {
  return QDir(documentsFolder()).filePath(QLatin1String(kFolderName));
}

QString setUp(const QString &program, const QString &writtenBy,
              const QList<FileSpec> &files, const QStringList &oldNames) {
  State &st  = state();
  st.program = program;
  st.setUp   = true;
  st.names.clear();
  st.sessionPath.clear();

  const QString dir = folder();
  qInfo().noquote() << QStringLiteral("Settings folder: %1").arg(native(dir));

  for (const QString &old : oldNames) {
    const QString oldPath = QDir(programFolder()).filePath(old);
    if (!QFileInfo::exists(oldPath)) continue;
    qInfo().noquote() << QStringLiteral(
                             "Settings: %1 is from an earlier version and is "
                             "not used. Settings are kept in %2.")
                             .arg(native(oldPath), native(dir));
  }

  // Without a closing period, to sit in parentheses.
  QString problem = writeProblem(dir);
  while (problem.endsWith(QLatin1Char('.'))) problem.chop(1);
  st.problem = problem;
  if (!problem.isEmpty())
    qWarning().noquote() << QStringLiteral(
                                "Settings: %1 cannot be written (%2). Settings "
                                "are used but not saved.")
                                .arg(native(dir), problem);

  for (const FileSpec &spec : files) {
    st.names.append(spec.name);
    const QString real = folderPath(spec.name);

    if (!problem.isEmpty()) {
      useSessionCopy(spec.name, true);
      continue;
    }

    const QFileInfo info(real);
    if (info.exists() && !info.isWritable()) {
      qWarning().noquote() << QStringLiteral(
                                  "Settings: %1 is read-only. Its settings are "
                                  "used but not saved.")
                                  .arg(spec.name);
      useSessionCopy(spec.name, true);
      continue;
    }

    QSettings     settings(real, QSettings::IniFormat);
    const QString kind = settings.value(kKindKey).toString();
    if (!kind.isEmpty() && kind != spec.kind) {
      qWarning().noquote() << QStringLiteral(
                                  "Settings: %1 says it holds %2 settings, not "
                                  "%3. It is not used and is left as it is.")
                                  .arg(spec.name, kind, spec.kind);
      useSessionCopy(spec.name, false);
      continue;
    }

    // No [File] section: From before versions, layout 0.  Keys whose
    // section and name still match are read; nothing is converted.
    const int found = settings.contains(kVersionKey)
                          ? settings.value(kVersionKey).toInt()
                          : 0;
    if (found > spec.version) {
      qWarning().noquote()
          << QStringLiteral("Settings: %1 was saved by a newer version "
                            "(%2, layout %3; this version knows layout %4). "
                            "Its settings are used but not saved.")
                 .arg(spec.name, settings.value(kWrittenByKey).toString())
                 .arg(found)
                 .arg(spec.version);
      useSessionCopy(spec.name, true);
      continue;
    }
    if (info.exists() && found < spec.version)
      qInfo().noquote() << QStringLiteral(
                               "Settings: %1 has layout %2. Nothing is "
                               "converted; it becomes layout %3 when saved.")
                               .arg(spec.name)
                               .arg(found)
                               .arg(spec.version);
    if (spec.ownFormat) continue;

    // Written only when something differs, so a file isn't rewritten at
    // every start.
    if (kind != spec.kind || found != spec.version ||
        settings.value(kWrittenByKey).toString() != writtenBy) {
      settings.setValue(kKindKey, spec.kind);
      settings.setValue(kVersionKey, spec.version);
      settings.setValue(kWrittenByKey, writtenBy);
      settings.sync();
    }
    if (settings.status() != QSettings::NoError) {
      qWarning().noquote() << QStringLiteral(
                                  "Settings: %1 could not be written. Its "
                                  "settings are used but not saved.")
                                  .arg(spec.name);
      useSessionCopy(spec.name, true);
    }
  }

  return problem;
}

QString path(const QString &name) {
  const QString copy = state().sessionPath.value(name);
  return copy.isEmpty() ? folderPath(name) : copy;
}

QString folderPath(const QString &name) {
  return QDir(folder()).filePath(name);
}

bool saves(const QString &name) { return !state().sessionPath.contains(name); }

bool isSetUp() { return state().setUp; }

QString folderProblem() { return state().problem; }

QStringList existingFiles() {
  QStringList found;
  for (const QString &name : state().names) {
    const QString real = folderPath(name);
    if (QFileInfo::exists(real)) found.append(real);
  }
  return found;
}

} // namespace sch::app::settings
