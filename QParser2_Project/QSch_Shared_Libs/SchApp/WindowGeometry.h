#pragma once

#include <QByteArray>
#include <QWidget>

namespace sch::app {

// A window's saved geometry (QWidget::saveGeometry()) put back -- but
// never maximized (Robert, 2026-12-20).  What Qt saves for a maximized
// window keeps the size and position it had before, so dropping the
// maximized state opens it at those.  The user can still maximize it.
// Done on restoring rather than on saving, so a settings file that
// already says "maximized" is covered too.
//
// False if nothing was restored (`saved` empty or not Qt's geometry):
// The caller sizes the window itself.
//
// Header-only.
inline bool restoreWindowGeometry(QWidget *window, const QByteArray &saved) {
  if (window == nullptr || saved.isEmpty()) return false;
  if (!window->restoreGeometry(saved)) return false;

  if (window->windowState().testFlag(Qt::WindowMaximized))
    window->setWindowState(window->windowState() & ~Qt::WindowMaximized);
  return true;
}

} // namespace sch::app
