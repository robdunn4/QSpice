#include "SchLibFileDlg.h"

#include <QSpiceInstall.h>

#include "AppInstances.h"
#include "DlgHelp.h"
#include "InputPrefs.h"
#include "ModelText.h"

#include <LogDetail.h>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTextCursor>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

QString SchLibFileDlg::lastDir;
int     SchLibFileDlg::linkKind = SchLibFileDlg::LinkName;

namespace {

// The dialog's own size and position, kept beside the main window's in
// the settings file. Geometry is not a preference -- there is no
// sensible default to document -- so it is written raw, like the
// [Windows] blobs it sits with.
constexpr const char *kWindowsGroup = "Windows";
constexpr const char *kGeometryKey  = "LibFileDlgGeometry";

} // namespace

namespace {

constexpr QChar kBar = QLatin1Char('|');

// The file dialogs' filter: the usual library and subcircuit extensions,
// .txt first (QSpice's own catalogs).
QString fileFilter() {
  return QObject::tr(
      "Library files (*.txt *.lib *.sub *.mod *.inc *.cir);;All files (*.*)");
}

// SPICE lines run long and mean something positionally, so they are not
// wrapped -- a wrapped continuation looks like a line of its own.
constexpr int kDefaultWidth  = 720;
constexpr int kDefaultHeight = 480;

} // namespace

QString SchLibFileDlg::decodeLines(const QString &stored) {
  // Every "\n" is a line break, as QSpice reads it.  Nothing else is
  // escaped: A backslash is a backslash (EmbedTests, 2026-12-12).
  QString text = stored;
  text.replace(QStringLiteral("\\n"), QStringLiteral("\n"));
  return text;
}

QString SchLibFileDlg::encodeLines(const QString &text) {
  QString out = text;

  // A CR from a Windows file or a paste is dropped, not encoded: The
  // field's line separator is "\n" alone.
  out.remove(QLatin1Char('\r'));
  out.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
  return out;
}

QString SchLibFileDlg::withoutBlankEnds(const QString &text) {
  QStringList lines = text.split(QLatin1Char('\n'));

  // A CR left by a Windows file or a paste belongs to its line's end.
  for (QString &line : lines)
    if (line.endsWith(QLatin1Char('\r'))) line.chop(1);

  while (!lines.isEmpty() && lines.first().trimmed().isEmpty())
    lines.removeFirst();
  while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
    lines.removeLast();

  return lines.join(QLatin1Char('\n'));
}

bool SchLibFileDlg::looksEmbedded(const QString &text) {
  const QString body = withoutBlankEnds(text);
  if (body.contains(QLatin1Char('\n'))) return true;

  const QString first = body.trimmed();
  return first.startsWith(QLatin1Char('.')) ||
         first.startsWith(QLatin1Char('*'));
}

SchLibFileDlg::SchLibFileDlg(const QString &raw, const QString &schematicDir,
                             QWidget *parent, bool relativeLinks)
    : QDialog(parent), schematicDir(schematicDir),
      relativeOk(relativeLinks && !schematicDir.isEmpty()) {
  setWindowTitle(tr("Library File"));
  setModal(true);

  QVBoxLayout *layout = new QVBoxLayout(this);

  editor = new QPlainTextEdit(this);
  editor->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  editor->setLineWrapMode(QPlainTextEdit::NoWrap);
  editor->setTabChangesFocus(false);

  // EMBEDDED text is decoded for editing and shown without its bar; a
  // file name is shown exactly as stored, backslashes and all.
  editor->setPlainText(isEmbedded(raw) ? decodeLines(raw.mid(1)) : raw);

  layout->addWidget(editor);

  status = new QLabel(this);
  status->setWordWrap(true);
  layout->addWidget(status);

  QHBoxLayout *buttons = new QHBoxLayout();

  QPushButton *loadBtn = new QPushButton(tr("&Load from File..."), this);
  loadBtn->setToolTip(tr("Replace the text with a file's contents"));

  // LINK: the arrow chooses how the path is written; the button repeats
  // the last choice.
  linkBtn = new QToolButton(this);
  linkBtn->setPopupMode(QToolButton::MenuButtonPopup);
  linkBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
  linkBtn->setToolTip(tr("Replace the text with a file's name or path, so the "
                         "file is referenced rather than embedded"));

  QMenu   *linkMenu = new QMenu(linkBtn);
  QAction *nameAct  = linkMenu->addAction(tr("Link &File..."));
  QAction *relAct   = linkMenu->addAction(tr("Link &Relative..."));
  QAction *fullAct  = linkMenu->addAction(tr("Link Full &Path..."));
  nameAct->setToolTip(tr("The file name alone"));
  relAct->setToolTip(tr("The path from the schematic's folder"));
  fullAct->setToolTip(tr("The whole path"));
  linkBtn->setMenu(linkMenu);

  // Relative to nothing: an unsaved schematic has no folder, and a
  // symbol none QSpice would use. Not offered at all for a symbol.
  relAct->setEnabled(relativeOk);
  relAct->setVisible(relativeLinks);

  connect(nameAct, &QAction::triggered, this,
          [this]() { onLinkFile(LinkName); });
  connect(relAct, &QAction::triggered, this,
          [this]() { onLinkFile(LinkRelative); });
  connect(fullAct, &QAction::triggered, this,
          [this]() { onLinkFile(LinkFull); });
  connect(linkBtn, &QToolButton::clicked, this,
          [this]() { onLinkFile(linkKind); });
  updtLinkBtn();

  QPushButton *saveBtn = new QPushButton(tr("&Save As..."), this);

  QPushButton *clearBtn = new QPushButton(tr("C&lear"), this);
  clearBtn->setToolTip(tr("Empty the text (Ctrl+Z brings it back)"));

  removeCommentsBtn = new QPushButton(tr("Remove &Comments"), this);
  removeCommentsBtn->setToolTip(
      tr("Remove comments and blank lines, and join continued lines, as "
         "QSpice embeds a model (Ctrl+Z brings them back)"));

  buttons->addWidget(loadBtn);
  buttons->addWidget(linkBtn);
  buttons->addWidget(saveBtn);
  buttons->addWidget(clearBtn);
  buttons->addWidget(removeCommentsBtn);
  buttons->addStretch(1);

  // OK and Cancel on the same row, at its right end.
  QDialogButtonBox *box = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, box, QStringLiteral("lib.file"));
  buttons->addWidget(box);

  layout->addLayout(buttons);

  connect(loadBtn, &QPushButton::clicked, this, &SchLibFileDlg::onLoadFile);
  connect(saveBtn, &QPushButton::clicked, this, &SchLibFileDlg::onSaveAs);
  connect(clearBtn, &QPushButton::clicked, this, &SchLibFileDlg::onClear);
  connect(removeCommentsBtn, &QPushButton::clicked, this,
          &SchLibFileDlg::onRemoveComments);

  connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);

  connect(editor, &QPlainTextEdit::textChanged, this,
          &SchLibFileDlg::updtStatus);

  resize(kDefaultWidth, kDefaultHeight);

  // RESTORED after the default size, so the default applies only the
  // first time.
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(kWindowsGroup));

  const QByteArray saved = settings.value(kGeometryKey).toByteArray();
  if (!saved.isEmpty()) restoreGeometry(saved);

  settings.endGroup();

  updtStatus();
}

SchLibFileDlg::~SchLibFileDlg() {
  // Saved on the way out whatever the outcome: a size chosen while
  // reading a subcircuit is worth keeping even if the edit was
  // canceled.
  QSettings settings(Prefs::filePath(Prefs::SettingsFile::State),
                     QSettings::IniFormat);

  settings.beginGroup(QString::fromLatin1(kWindowsGroup));
  settings.setValue(kGeometryKey, saveGeometry());
  settings.endGroup();
}

void SchLibFileDlg::updtStatus() {
  const QString text = editor->toPlainText();

  if (removeCommentsBtn != nullptr)
    removeCommentsBtn->setEnabled(looksEmbedded(text) &&
                                  ModelText::hasComments(text));

  if (withoutBlankEnds(text).trimmed().isEmpty()) {
    status->setText(tr("Empty: no library."));
    return;
  }

  if (looksEmbedded(text)) {
    status->setText(tr("Embedded library: stored in the schematic."));
    return;
  }

  // Still the text a link put there: what the link has to say about it.
  if (!linkNote.isEmpty() && text == linkedText) {
    status->setText(tr("File name: QSpice reads this file. %1").arg(linkNote));
    return;
  }

  status->setText(tr("File name: QSpice reads this file."));
}

QString SchLibFileDlg::rawText() const {
  const QString text = withoutBlankEnds(editor->toPlainText());

  // EMBEDDED: the bar added, the lines encoded. A FILE NAME goes back as
  // typed -- a path keeps its backslashes -- less any stray spaces around
  // it, which would stop QSpice finding the file.
  if (looksEmbedded(text)) return kBar + encodeLines(text);
  return text.trimmed();
}

void SchLibFileDlg::onLoadFile() {
  const QString path = QFileDialog::getOpenFileName(
      this, tr("Load Library Text"), lastDir.isEmpty() ? schematicDir : lastDir,
      fileFilter());

  if (path.isEmpty()) return;

  lastDir = QFileInfo(path).absolutePath();

  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    qWarning().noquote() << "Load Library Text:" << file.errorString() << "|"
                         << sch::app::logdetail::file(path);
    QMessageBox::critical(this, tr("Load Library Text"),
                          tr("Could not read:\n\n%1").arg(path));
    return;
  }

  QTextStream   in(&file);
  const QString contents = in.readAll();

  // The file's CONTENTS, to be embedded -- that is what "load" means
  // here, as against "link". A bar the file happens to start with is not
  // part of the library.
  editor->setPlainText(contents.startsWith(kBar) ? contents.mid(1) : contents);
}

void SchLibFileDlg::setLinkKind(int kind) {
  if (kind < LinkName || kind > LinkFull) return;
  linkKind = kind;
}

void SchLibFileDlg::updtLinkBtn() {
  // Relative to nothing becomes the full path -- see onLinkFile().
  const int kind =
      (linkKind == LinkRelative && !relativeOk) ? LinkFull : linkKind;

  if (kind == LinkRelative) linkBtn->setText(tr("Link &Relative..."));
  else if (kind == LinkFull) linkBtn->setText(tr("Link Full &Path..."));
  else linkBtn->setText(tr("Lin&k File..."));
}

void SchLibFileDlg::onLinkFile(int kind) {
  // An unsaved schematic has no folder to be relative to, a symbol none
  // that counts. The full path stands in -- for this link only: the
  // kind remembered is left as it was.
  const bool standIn = (kind == LinkRelative && !relativeOk);
  if (standIn) kind = LinkFull;

  const QString path = QFileDialog::getOpenFileName(
      this, tr("Link to Library File"),
      lastDir.isEmpty() ? schematicDir : lastDir, fileFilter());

  if (path.isEmpty()) return;

  lastDir = QFileInfo(path).absolutePath();

  // Repeated by the next click, here and in every running instance.
  if (kind != linkKind && !standIn) {
    linkKind = kind;
    AppInstances::broadcastLibLinkKind(
        (parentWidget() != nullptr) ? parentWidget()->window() : nullptr, kind);
  }
  updtLinkBtn();

  // A REFERENCE, not the contents: a name or path, which is what one line
  // not starting "." or "*" means.
  linkedText = linkText(path, kind, linkNote);
  editor->setPlainText(linkedText);
}

QString SchLibFileDlg::linkText(const QString &path, int kind,
                                QString &note) const {
  QString linked = path;
  note.clear();

  if (kind == LinkName) {
    linked = QFileInfo(path).fileName();

    // Found only beside the schematic or in QSpice's folder.
    const QString dir = QFileInfo(path).absolutePath();
    const QString qux =
        QFileInfo(sch::link::install::quxExePath()).absolutePath();
    // (A symbol's folder is not the schematic's: never "beside" it.)
    const bool beside =
        relativeOk &&
        QDir(dir) == QDir(QFileInfo(schematicDir).absoluteFilePath());
    const bool inQSpice = !qux.isEmpty() && QDir(dir) == QDir(qux);
    if (!beside && !inQSpice)
      note = tr("It may not be found: it is not beside the schematic or "
                "in QSpice's folder.");
  }

  if (kind == LinkRelative) {
    linked = QDir(schematicDir).relativeFilePath(path);

    // Another drive has no relative path: Qt gives the full one.
    if (QFileInfo(linked).isAbsolute())
      note = tr("It is on another drive, so the full path is stored.");
  }

  return QDir::toNativeSeparators(linked);
}

void SchLibFileDlg::onSaveAs() {
  const QString path = QFileDialog::getSaveFileName(
      this, tr("Save Library Text"), lastDir.isEmpty() ? schematicDir : lastDir,
      fileFilter());

  if (path.isEmpty()) return;

  lastDir = QFileInfo(path).absolutePath();

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text |
                 QIODevice::Truncate)) {
    qWarning().noquote() << "Save Library Text:" << file.errorString() << "|"
                         << sch::app::logdetail::file(path);
    QMessageBox::critical(this, tr("Save Library Text"),
                          tr("Could not write:\n\n%1").arg(path));
    return;
  }

  // The library as it would be embedded: no blank ends. (No bar: the
  // editor never shows it.)
  const QString text = withoutBlankEnds(editor->toPlainText());

  QTextStream out(&file);
  out << text;
}

void SchLibFileDlg::onClear() {
  // As an edit, not setPlainText(): the editor's undo brings it back.
  QTextCursor cursor(editor->document());
  cursor.select(QTextCursor::Document);
  cursor.removeSelectedText();
  editor->setFocus();
}

void SchLibFileDlg::onRemoveComments() {
  const QString text = editor->toPlainText();
  if (!looksEmbedded(text) || !ModelText::hasComments(text)) return;

  // As an edit, not setPlainText(): The editor's undo brings them back.
  QTextCursor cursor(editor->document());
  cursor.select(QTextCursor::Document);
  cursor.insertText(ModelText::logicalLines(text).join(QLatin1Char('\n')));
  editor->setFocus();
}

void SchLibFileDlg::accept() {
  const QString text = editor->toPlainText();
  if (!looksEmbedded(text)) {
    QDialog::accept();
    return;
  }

  QStringList       lines  = text.split(QLatin1Char('\n'));
  const QStringList before = lines;
  if (ModelText::fixLineBreakEscapes(lines) == 0) {
    QDialog::accept();
    return;
  }

  QStringList changed;
  for (qsizetype i = 0; i < lines.size(); ++i)
    if (lines.at(i) != before.at(i)) changed.append(lines.at(i).trimmed());

  // Into the editor as an edit too so what is stored is what was shown.
  QTextCursor cursor(editor->document());
  cursor.select(QTextCursor::Document);
  cursor.insertText(lines.join(QLatin1Char('\n')));

  QMessageBox::information(
      this, tr("Library File"),
      tr("QSpice reads a backslash followed by n as a line break, even in a "
         "path. The backslash was changed to / in these lines:\n\n%1")
          .arg(changed.join(QLatin1Char('\n'))));
  QDialog::accept();
}

bool SchLibFileDlg::edit(QWidget *parent, const QString &raw,
                         const QString &schematicDir, QString &chosen,
                         bool relativeLinks) {
  SchLibFileDlg dlg(raw, schematicDir, parent, relativeLinks);
  if (dlg.exec() != QDialog::Accepted) return false;

  chosen = dlg.rawText();
  return true;
}
