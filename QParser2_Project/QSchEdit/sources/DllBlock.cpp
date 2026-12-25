#include "DllBlock.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHash>
#include <QObject>
#include <QPlainTextEdit>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStringDecoder>
#include <QStringList>
#include <QVBoxLayout>

#include <iterator>

// Inside the block too: they bring in Qt headers of their own.
#include <ItemPin.h>
#include <ItemText.h>
#include <ItemType.h>
#include <ItemTypes.h>
#include <SchStringDecode.h>

#include "DlgHelp.h"
#include "NetlistDeps.h"

#ifdef Q_OS_WIN
// Before windows.h, always: it defines min and max as macros otherwise.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace DllBlock {

namespace {

constexpr int kQuxTimeoutMs = 15000;

// The symbol's text record `index` -- 0 the designator, 1 the value --
// decoded; empty if it has none.
QString textRecord(const NodePtr &compNode, int index) {
  if (compNode == nullptr) return QString();

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  int textIndex = 0;
  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;
    if (textIndex++ != index) continue;

    const ItemTextPtr text = std::static_pointer_cast<ItemText>(child->item());
    if (text == nullptr) return QString();
    return sch::core::decodeQSpiceString(text->text.getValue()).trimmed();
  }

  return QString();
}

QString native(const QString &path) { return QDir::toNativeSeparators(path); }

// QUX's output: UTF-8 if it decodes cleanly, else Windows-1252.
QString decodeOutput(const QByteArray &bytes) {
  QStringDecoder utf8(QStringDecoder::Utf8);
  const QString  text = utf8(bytes);
  if (!utf8.hasError()) return text;
  return sch::core::decodeCp1252(bytes);
}

// A display name made safe as part of a file name.
QString fileSafe(const QString &name) {
  QString safe = name;
  safe.replace(QRegularExpression(QStringLiteral(R"([<>:"/\\|?*\x00-\x1F])")),
               QStringLiteral("_"));
  return safe.isEmpty() ? QStringLiteral("Untitled") : safe;
}

// Writes `content` to a fresh hidden copy in `dir`: "<prefix><pid>_v<n>_
// <base>.qsch", so NetlistRun's sweep of "<prefix>*.qsch" collects one a
// crash leaves behind. Empty on failure, with the reason in `error`.
QString writeTempCopy(const QString &dir, const QString &prefix,
                      const QString &base, const QByteArray &content,
                      QString &error) {
  static int counter = 0;
  ++counter;

  const QString name = QStringLiteral("%1%2_v%3_%4.qsch")
                           .arg(prefix)
                           .arg(QCoreApplication::applicationPid())
                           .arg(counter)
                           .arg(base);
  const QString path = QDir(dir).filePath(name);

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly)) {
    error = QObject::tr("Could not write the temporary copy for QUX:\n%1\n\n%2")
                .arg(native(path), file.errorString());
    return QString();
  }

  const qint64 written = file.write(content);
  file.close();

  if (written != content.size()) {
    error = QObject::tr("Could not write the temporary copy for QUX:\n%1")
                .arg(native(path));
    QFile::remove(path);
    return QString();
  }

#ifdef Q_OS_WIN
  // Hidden from the user's folder view; a failure here does not matter.
  const QString nativePath = native(path);
  SetFileAttributesW(reinterpret_cast<LPCWSTR>(nativePath.utf16()),
                     FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_TEMPORARY);
#endif

  return path;
}

// The lines for `designator` in QUX's -DLLvariables output: those after
// its "// Instance:" line, up to the next one, without the "// Module"
// line or blank lines at either end. Empty if it is not there.
QString sectionFor(const QString &output, const QString &designator) {
  static const QRegularExpression instanceRe(
      QStringLiteral(R"(^\s*//\s*Instance\s*:\s*(.*?)\s*$)"),
      QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression moduleRe(
      QStringLiteral(R"(^\s*//\s*Module\s*:)"),
      QRegularExpression::CaseInsensitiveOption);

  const QStringList lines =
      output.split(QRegularExpression(QStringLiteral("\r\n|\r|\n")));

  QStringList found;
  bool        inside = false;

  for (const QString &line : lines) {
    const QRegularExpressionMatch instance = instanceRe.match(line);
    if (instance.hasMatch()) {
      if (inside) break;
      inside =
          instance.captured(1).compare(designator, Qt::CaseInsensitive) == 0;
      continue;
    }

    if (!inside) continue;
    if (found.isEmpty() && moduleRe.match(line).hasMatch()) continue;

    found.append(line);
  }

  while (!found.isEmpty() && found.first().trimmed().isEmpty())
    found.removeFirst();
  while (!found.isEmpty() && found.last().trimmed().isEmpty())
    found.removeLast();

  return found.join(QLatin1Char('\n'));
}

} // namespace

QString typeName() { return QStringLiteral("Ø(.DLL)"); }

bool isDllBlock(const NodePtr &compNode) {
  if (compNode == nullptr || compNode->getEnumID() != QPI::COMP) return false;
  return isDllSymbol(compNode->findFirstOf(QPI::SYM));
}

bool isDllSymbol(const NodePtr &symNode) {
  if (symNode == nullptr || symNode->getEnumID() != QPI::SYM) return false;

  const NodePtr typeNode = symNode->findFirstOf(QPI::TYPE);
  if (typeNode == nullptr) return false;

  const ItemTypePtr type = std::static_pointer_cast<ItemType>(typeNode->item());
  if (type == nullptr) return false;

  const QString text =
      sch::core::decodeQSpiceString(type->text.getValue()).trimmed();
  return text.compare(typeName(), Qt::CaseInsensitive) == 0;
}

QString portCode(const ItemPin &pin) {
  const int info      = pin.pinInfo.getValue();
  const int direction = info & 0x0F;
  const int dataType  = (info >> 4) & 0x0F;

  if (direction == ArgPinInfo::TYPE_DLLGND) return QStringLiteral("C");

  const QString kMissing = QStringLiteral("???");
  QString       code     = kMissing;
  if (direction == ArgPinInfo::TYPE_INPORT) code = QStringLiteral("I");
  else if (direction == ArgPinInfo::TYPE_OUTPORT) code = QStringLiteral("O");

  // The uData members, in ArgPinInfo's order from DATA_BOOL.
  static const char *const kMembers[] = {"b",  "c", "uc", "s",   "us",  "i",
                                         "ui", "f", "d",  "i64", "ui64"};
  constexpr int            kCount     = static_cast<int>(std::size(kMembers));

  if (dataType == ArgPinInfo::DATA_BITVECTOR) return code;
  if (dataType >= 1 && dataType <= kCount)
    return code + QLatin1Char(':') + QLatin1String(kMembers[dataType - 1]);
  if (code == kMissing) return kMissing;
  return code + QLatin1Char(':') + kMissing;
}

bool Info::hasSource() const {
  return state == State::NotBuilt || state == State::OutOfDate ||
         state == State::UpToDate;
}

bool Info::stale() const {
  return state == State::NotBuilt || state == State::OutOfDate;
}

Info info(const NodePtr &compNode, const QString &sheetPath) {
  Info result;
  result.designator = textRecord(compNode, 0);

  QString name = textRecord(compNode, 1);
  if (name.size() >= 2 && name.startsWith(QLatin1Char('"')) &&
      name.endsWith(QLatin1Char('"')))
    name = name.mid(1, name.size() - 2).trimmed();
  if (name.endsWith(QStringLiteral(".dll"), Qt::CaseInsensitive)) name.chop(4);
  result.dllName = name;

  if (name.isEmpty()) {
    result.state = State::NoName;
    return result;
  }

  if (sheetPath.isEmpty()) {
    result.state = State::NoFolder;
    return result;
  }

  // Relative to the schematic's folder; a full path stays as it is.
  const QString base = QDir::cleanPath(
      QDir(QFileInfo(sheetPath).absolutePath()).absoluteFilePath(name));

  result.files.dir     = QFileInfo(base).absolutePath();
  result.files.base    = QFileInfo(base).fileName();
  result.files.cppPath = base + QStringLiteral(".cpp");
  result.files.dllPath = base + QStringLiteral(".dll");

  const QFileInfo cpp(result.files.cppPath);
  const QFileInfo dll(result.files.dllPath);

  if (!cpp.exists()) {
    result.state = State::NoSource;
    return result;
  }

  if (!dll.exists()) {
    result.state = State::NotBuilt;
    return result;
  }

  result.state = (dll.lastModified() < cpp.lastModified()) ? State::OutOfDate
                                                           : State::UpToDate;
  return result;
}

QString describe(const Info &block) {
  const QString cppName = block.dllName + QStringLiteral(".cpp");
  const QString dllName = block.dllName + QStringLiteral(".dll");

  switch (block.state) {
  case State::NoName:
    return QObject::tr("The block names no DLL");
  case State::NoFolder:
    return QObject::tr("Save the schematic: %1 is found beside it")
        .arg(cppName);
  case State::NoSource:
    return QObject::tr("%1 not found").arg(cppName);
  case State::NotBuilt:
    return QObject::tr("%1 not built yet").arg(dllName);
  case State::OutOfDate:
    return QObject::tr("%1 is older than %2").arg(dllName, cppName);
  case State::UpToDate:
    return QObject::tr("%1 is up to date").arg(dllName);
  }

  return QString();
}

QList<Info> staleIn(const NetlistDeps::Graph &graph) {
  QList<Info>   stale;
  QSet<QString> seen; // .dll paths, lower case

  for (const NetlistDeps::Sheet &sheet : graph.sheets) {
    const NodePtr root = sheet.tree.root();
    if (root == nullptr) continue;

    for (const NodePtr &child : root->children()) {
      if (!isDllBlock(child)) continue;

      const Info block = info(child, sheet.path);
      if (!block.stale()) continue;

      const QString key = QDir::cleanPath(block.files.dllPath).toLower();
      if (seen.contains(key)) continue;

      seen.insert(key);
      stale.append(block);
    }
  }

  return stale;
}

bool portDefinitions(const QString &quxExe, const QString &schPath,
                     const QString &title, const QByteArray &content,
                     const QString &tempPrefix, const QString &designator,
                     QString &text, QString &error) {
  text.clear();

  if (designator.isEmpty()) {
    error =
        QObject::tr("The block has no designator, so QUX's declarations for it "
                    "cannot be told apart.");
    return false;
  }

  // Saved and unchanged: QUX reads the file itself.
  QString path = schPath;
  QString tempPath;

  if (!content.isEmpty()) {
    const QString dir  = schPath.isEmpty() ? QDir::tempPath()
                                           : QFileInfo(schPath).absolutePath();
    const QString base = schPath.isEmpty()
                             ? QFileInfo(title).completeBaseName()
                             : QFileInfo(schPath).completeBaseName();

    tempPath = writeTempCopy(dir, tempPrefix, fileSafe(base), content, error);
    if (tempPath.isEmpty()) return false;

    path = tempPath;
  }

  if (path.isEmpty()) {
    error = QObject::tr("There is no schematic file to give QUX.");
    return false;
  }

  QProcess process;
  process.setProgram(quxExe);
  process.setArguments({QStringLiteral("-DLLvariables"), native(path),
                        QStringLiteral("-stdout")});
  process.setWorkingDirectory(QFileInfo(path).absolutePath());

#ifdef Q_OS_WIN
  // As for a netlist: should QUX ever open a window, it starts hidden.
  process.setCreateProcessArgumentsModifier(
      [](QProcess::CreateProcessArguments *args) {
        args->startupInfo->dwFlags |= STARTF_USESHOWWINDOW;
        args->startupInfo->wShowWindow = SW_HIDE;
      });
#endif

  process.start();

  const bool started  = process.waitForStarted(kQuxTimeoutMs);
  const bool finished = started && process.waitForFinished(kQuxTimeoutMs);

  if (started && !finished) {
    process.kill();
    process.waitForFinished(2000);
  }

  if (!tempPath.isEmpty() && !QFile::remove(tempPath))
    qWarning().noquote() << "DLL variables: could not delete temporary copy"
                         << native(tempPath);

  if (!started) {
    error = QObject::tr("Could not start QUX.exe:\n%1\n\n%2")
                .arg(native(quxExe), process.errorString());
    return false;
  }

  if (!finished) {
    error =
        QObject::tr("QUX.exe did not finish within %1 seconds and was stopped.")
            .arg(kQuxTimeoutMs / 1000);
    return false;
  }

  const QString output = decodeOutput(process.readAllStandardOutput());
  const QString errors = decodeOutput(process.readAllStandardError()).trimmed();

  qInfo().noquote() << "DLL variables: QUX exit code" << process.exitCode()
                    << "for" << native(schPath.isEmpty() ? title : schPath)
                    << "--" << output.size() << "characters";

  text = sectionFor(output, designator);
  if (!text.isEmpty()) return true;

  error = QObject::tr(
              "QUX.exe gave no variable declarations for %1 (exit code %2).")
              .arg(designator)
              .arg(process.exitCode());
  if (!errors.isEmpty()) error += QStringLiteral("\n\n") + errors;
  return false;
}

void showCopied(QWidget *parent, const QString &text) {
  QDialog dlg(parent);
  dlg.setWindowTitle(
      QObject::tr("These variable declarations have been copied to the "
                  "clipboard."));
  dlg.setWindowFlag(Qt::WindowContextHelpButtonHint, false);
  dlg.setSizeGripEnabled(true);

  QPlainTextEdit *edit = new QPlainTextEdit(&dlg);
  edit->setReadOnly(true);
  edit->setLineWrapMode(QPlainTextEdit::NoWrap);
  edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  edit->setPlainText(text);
  edit->selectAll();

  QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dlg);
  dlghelp::addHelp(&dlg, buttons, QStringLiteral("dll.copied"));
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);

  QVBoxLayout *layout = new QVBoxLayout(&dlg);
  layout->addWidget(edit, 1);
  layout->addWidget(buttons);

  // As QSpice's: wide enough for its title.
  dlg.resize(620, 350);
  edit->setFocus();
  dlg.exec();
}

} // namespace DllBlock
