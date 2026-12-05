#include "ContextHelp.h"

#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QVariant>
#include <QWidget>

#include <SchHelpRequest.h>

namespace sch::app {

QString contextId(QWidget *from) {
  QWidget *widget = from;
  if (widget == nullptr) widget = QApplication::focusWidget();
  if (widget == nullptr) widget = QApplication::activeModalWidget();
  if (widget == nullptr) widget = QApplication::activeWindow();

  for (; widget != nullptr; widget = widget->parentWidget()) {
    const QString id = widget->property(kHelpIdProperty).toString();
    if (!id.isEmpty()) return id;
  }
  return QString();
}

F1Filter::F1Filter() : QObject(qApp) {}

void F1Filter::install() {
  // Once per program: a second filter would answer F1 twice.
  static bool installed = false;
  if (qApp == nullptr || installed) return;
  installed = true;
  qApp->installEventFilter(new F1Filter());
}

bool F1Filter::eventFilter(QObject *watched, QEvent *event) {
  const QEvent::Type type = event->type();
  if (type != QEvent::ShortcutOverride && type != QEvent::KeyPress)
    return QObject::eventFilter(watched, event);

  const QKeyEvent *key = static_cast<const QKeyEvent *>(event);
  if (key->key() != Qt::Key_F1 || key->modifiers() != Qt::NoModifier)
    return QObject::eventFilter(watched, event);

  // Accepting the override keeps F1 from any shortcut, so the KeyPress
  // comes here next, once, whatever window it is in.
  if (type == QEvent::ShortcutOverride) {
    event->accept();
    return true;
  }

  // The same key press reaches the filter once per object it is sent
  // through (the window, then the widget); only the first counts.
  if (key->isAutoRepeat()) return true;
  if (watched != QApplication::focusObject() &&
      QApplication::focusObject() != nullptr)
    return false;

  sch::core::requestHelp(contextId());
  return true;
}

} // namespace sch::app
