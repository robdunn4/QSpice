#include "TextViewWin.h"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QVBoxLayout>

#include <LogDetail.h>
#include <SchStringDecode.h>

#include "DlgHelp.h"

TextViewWin::TextViewWin(QWidget *parent) : QMainWindow(parent) {
  // A window of its own, not a child widget painted into the parent.
  setWindowFlag(Qt::Window);
  setAttribute(Qt::WA_DeleteOnClose);
  resize(800, 600);

  textEdit = new QPlainTextEdit(this);
  textEdit->setReadOnly(true);
  textEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
  textEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

  messageLbl = new QLabel(this);
  messageLbl->setWordWrap(true);
  messageLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
  messageLbl->setContentsMargins(4, 2, 4, 2);
  messageLbl->setVisible(false);

  QWidget     *central = new QWidget(this);
  QVBoxLayout *layout  = new QVBoxLayout(central);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(textEdit);
  layout->addWidget(messageLbl);

  // The buttons, at the bottom right. Closed also by Alt+F4 and the
  // title bar -- no Escape, no Ctrl+W.
  showSrcBtn             = new QPushButton(central);
  refreshBtn             = new QPushButton(tr("&Refresh"), central);
  saveAsBtn              = new QPushButton(tr("Save &As..."), central);
  QPushButton *closeBtn  = new QPushButton(tr("&Close"), central);
  QHBoxLayout *buttonRow = new QHBoxLayout();
  buttonRow->setContentsMargins(8, 6, 8, 8);
  buttonRow->addWidget(showSrcBtn);
  buttonRow->addStretch(1);
  buttonRow->addWidget(refreshBtn);
  buttonRow->addWidget(saveAsBtn);
  buttonRow->addWidget(closeBtn);

  // Help, at the far right: the page for what the window shows. The
  // caller names it (dlghelp::setHelpId(): "netlist.view", say); until
  // then, the contents.
  dlghelp::setHelpId(this, QStringLiteral("text.view"));
  dlghelp::addHelpButton(this, buttonRow);
  layout->addLayout(buttonRow);
  setCentralWidget(central);

  connect(saveAsBtn, &QPushButton::clicked, this, &TextViewWin::saveAs);
  connect(refreshBtn, &QPushButton::clicked, this, [this]() {
    if (refreshHandler) refreshHandler();
  });
  refreshBtn->setVisible(false);
  connect(showSrcBtn, &QPushButton::clicked, this, [this]() {
    if (showSrcHandler) showSrcHandler();
  });
  showSrcBtn->setVisible(false);
  connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);

  // Save is gone with the menu: both of its keys mean Save As.
  saveAsAct = new QAction(this);
  saveAsAct->setShortcuts(
      {QKeySequence(QKeySequence::Save), QKeySequence(QKeySequence::SaveAs)});
  saveAsAct->setShortcutContext(Qt::WindowShortcut);
  addAction(saveAsAct);
  connect(saveAsAct, &QAction::triggered, this, &TextViewWin::saveAs);

  // Nothing to save until there is text.
  saveAsBtn->setEnabled(false);
  saveAsAct->setEnabled(false);

  fileFilters << tr("Text Files (*.txt *.log)") << tr("All Files (*.*)");
}

void TextViewWin::setDocTitle(const QString &title) {
  docTitle = title;
  updtTitle();
}

void TextViewWin::setFileFilters(const QStringList &filters) {
  if (filters.isEmpty()) return;
  fileFilters = filters;
}

void TextViewWin::setSuggestedPath(const QString &path) {
  suggestedPath = path;
}

void TextViewWin::setText(const QString &text, Encoding enc) {
  encoding = enc;
  haveRaw  = false;
  rawBytes.clear();

  // Where the reader was, kept: refreshed text is usually much the same,
  // and a jump to the top would lose their place.
  const int top  = textEdit->verticalScrollBar()->value();
  const int left = textEdit->horizontalScrollBar()->value();
  textEdit->setPlainText(text);
  textEdit->verticalScrollBar()->setValue(top);
  textEdit->horizontalScrollBar()->setValue(left);

  saveAsBtn->setEnabled(true);
  saveAsAct->setEnabled(true);
}

void TextViewWin::setRefreshHandler(std::function<void()> handler) {
  refreshHandler = std::move(handler);
  refreshBtn->setVisible(static_cast<bool>(refreshHandler));
}

void TextViewWin::setRefreshing(bool busy) { refreshBtn->setEnabled(!busy); }

void TextViewWin::setShowSourceHandler(const QString        &label,
                                       std::function<void()> handler) {
  showSrcHandler = std::move(handler);
  showSrcBtn->setText(label);
  showSrcBtn->setVisible(static_cast<bool>(showSrcHandler));
}

QTextDocument *TextViewWin::document() const { return textEdit->document(); }

void TextViewWin::setTextFont(const QFont &font) { textEdit->setFont(font); }

void TextViewWin::setPaperColors(const QColor &paper, const QColor &ink) {
  QPalette palette = textEdit->palette();
  for (const QPalette::ColorGroup group :
       {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
    palette.setColor(group, QPalette::Base, paper);
    palette.setColor(group, QPalette::Text, ink);
  }
  textEdit->setPalette(palette);
}

void TextViewWin::setRawText(const QByteArray &raw, const QString &shown) {
  setText(shown);
  rawBytes = raw;
  haveRaw  = true;
}

void TextViewWin::setMessage(const QString &message) {
  messageLbl->setText(message);
  messageLbl->setVisible(!message.isEmpty());
}

bool TextViewWin::saveAs() {
  if (!saveAsBtn->isEnabled()) return false;

  const QString startAt = filePath.isEmpty() ? suggestedPath : filePath;

  QString selected = fileFilters.first();
  QString path     = QFileDialog::getSaveFileName(
      this, tr("Save As"), startAt, fileFilters.join(QStringLiteral(";;")),
      &selected);
  if (path.isEmpty()) return false; // canceled

  // The dialog does not always add the extension: add the chosen type's
  // first one when the name has none at all.
  const QString suffix = defaultSuffix(selected);
  if (!suffix.isEmpty() && QFileInfo(path).suffix().isEmpty()) path += suffix;

  if (!writeTo(path)) return false;

  filePath = path;
  updtTitle();
  return true;
}

bool TextViewWin::writeTo(const QString &path) {
  QByteArray bytes = rawBytes;

  if (!haveRaw) {
    QString text = textEdit->toPlainText();
    text.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));

    // ANSI here means Windows-1252, QSpice's set -- not the machine's
    // code page, which differs outside Western locales.
    bool fits = true;
    bytes     = (encoding == Encoding::Utf8) ? text.toUtf8()
                                             : sch::core::encodeCp1252(text, &fits);
    if (!fits) bytes = text.toUtf8();
  }

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly)) {
    qWarning().noquote() << "Save text:" << file.errorString() << "|"
                         << sch::app::logdetail::file(path);
    QMessageBox::critical(
        this, tr("Save"),
        tr("Could not open file for writing:\n%1\n\n%2")
            .arg(QDir::toNativeSeparators(path), file.errorString()));
    return false;
  }

  const qint64 written = file.write(bytes);
  file.close();

  if (written == bytes.size()) return true;

  qWarning().noquote() << "Save text: wrote" << written << "of" << bytes.size()
                       << "bytes:" << file.errorString() << "|"
                       << sch::app::logdetail::file(path);
  QMessageBox::critical(
      this, tr("Save"),
      tr("Wrote only %1 of %2 bytes to:\n%3\n\n%4")
          .arg(QString::number(written), QString::number(bytes.size()),
               QDir::toNativeSeparators(path), file.errorString()));
  return false;
}

void TextViewWin::updtTitle() {
  if (filePath.isEmpty()) {
    setWindowTitle(docTitle);
    return;
  }

  setWindowTitle(QStringLiteral("%1 - %2").arg(
      QFileInfo(filePath).fileName(),
      QDir::toNativeSeparators(QFileInfo(filePath).absolutePath())));
}

QString TextViewWin::defaultSuffix(const QString &fileFilter) {
  static const QRegularExpression firstExt(
      QStringLiteral(R"(\*(\.[^\s;)*]+))"));

  const QRegularExpressionMatch match = firstExt.match(fileFilter);
  if (!match.hasMatch()) return QString();

  const QString ext = match.captured(1);
  return (ext == QStringLiteral(".*")) ? QString() : ext;
}
