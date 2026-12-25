#include "OutputPnl.h"

#include <QAction>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMenu>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace {

// Console output is a log, not a document: a long run must not grow
// without bound.
constexpr int kMaxBlocks = 20000;

// The keys a console handles itself.
bool isConsoleKey(const QKeyEvent *key) {
  return key->matches(QKeySequence::Copy) ||
         key->matches(QKeySequence::SelectAll);
}

} // namespace

QPlainTextEdit *OutputPnl::makeConsole() {
  QPlainTextEdit *edit = new QPlainTextEdit(this);
  edit->setReadOnly(true);
  edit->setLineWrapMode(QPlainTextEdit::NoWrap);
  edit->setMaximumBlockCount(kMaxBlocks);
  edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  edit->setTextInteractionFlags(Qt::TextSelectableByMouse |
                                Qt::TextSelectableByKeyboard);

  edit->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(edit, &QWidget::customContextMenuRequested, this,
          [this, edit](const QPoint &pos) { showMenu(edit, pos); });

  edit->installEventFilter(this);
  return edit;
}

void OutputPnl::showMenu(QPlainTextEdit *console, const QPoint &pos) {
  QMenu *menu = console->createStandardContextMenu(pos);
  menu->setAttribute(Qt::WA_DeleteOnClose);

  // Qt's read-only menu shows no key for Select All; it has one here.
  for (QAction *action : menu->actions()) {
    if (action->objectName() != QStringLiteral("select-all")) continue;
    action->setShortcut(QKeySequence::SelectAll);
    action->setShortcutVisibleInContextMenu(true);
  }

  menu->addSeparator();
  QAction *clearAct = menu->addAction(tr("Clear"));
  clearAct->setEnabled(!console->document()->isEmpty());
  connect(clearAct, &QAction::triggered, console, &QPlainTextEdit::clear);

  menu->popup(console->viewport()->mapToGlobal(pos));
}

bool OutputPnl::eventFilter(QObject *watched, QEvent *event) {
  QPlainTextEdit *console = qobject_cast<QPlainTextEdit *>(watched);
  if (console == nullptr) return QTabWidget::eventFilter(watched, event);

  const QEvent::Type type = event->type();
  if (type != QEvent::ShortcutOverride && type != QEvent::KeyPress)
    return QTabWidget::eventFilter(watched, event);

  QKeyEvent *key = static_cast<QKeyEvent *>(event);
  if (!isConsoleKey(key)) return QTabWidget::eventFilter(watched, event);

  // Claimed: the key comes here as a key press instead of firing the
  // window's shortcut. A read-only console does not claim it by itself.
  if (type == QEvent::ShortcutOverride) {
    key->accept();
    return true;
  }

  if (key->matches(QKeySequence::Copy)) console->copy();
  else console->selectAll();
  return true;
}

OutputPnl::OutputPnl(QWidget *parent) : QTabWidget(parent) {
  setTabPosition(QTabWidget::South);

  simEdit     = makeConsole();
  postEdit    = makeConsole();
  compileEdit = makeConsole();
  msgEdit     = makeConsole();

  addTab(simEdit, tr("Simulation"));
  addTab(postEdit, tr("Post Process"));
  addTab(compileEdit, tr("Compile"));
  addTab(msgEdit, tr("Messages"));
}

QString OutputPnl::text(Console console) const {
  return edit(console)->toPlainText();
}

QPlainTextEdit *OutputPnl::edit(Console console) const {
  if (console == Console::Messages) return msgEdit;
  if (console == Console::Compile) return compileEdit;
  return console == Console::Simulation ? simEdit : postEdit;
}

void OutputPnl::append(Console console, const QString &text) {
  if (text.isEmpty()) return;

  QPlainTextEdit *target = edit(console);
  QScrollBar     *bar    = target->verticalScrollBar();
  const bool      atEnd  = bar->value() >= bar->maximum();

  // Inserted at the end without moving the user's selection.
  QTextCursor cursor(target->document());
  cursor.movePosition(QTextCursor::End);

  QString plain = text;
  plain.remove(QLatin1Char('\r'));
  cursor.insertText(plain);

  if (atEnd) bar->setValue(bar->maximum());
}

void OutputPnl::appendLine(Console console, const QString &line) {
  QPlainTextEdit *target = edit(console);

  // An unfinished last line -- the simulator's text need not end with
  // one -- is ended first, so this starts a line of its own.
  QString text = line;
  if (!target->document()->lastBlock().text().isEmpty())
    text.prepend(QLatin1Char('\n'));
  if (!text.endsWith(QLatin1Char('\n'))) text.append(QLatin1Char('\n'));

  append(console, text);
}

void OutputPnl::clear(Console console) { edit(console)->clear(); }

void OutputPnl::clearAll() {
  simEdit->clear();
  postEdit->clear();
  compileEdit->clear();
  msgEdit->clear();
}

void OutputPnl::showConsole(Console console) {
  setCurrentWidget(edit(console));
}
