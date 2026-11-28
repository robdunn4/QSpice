#include "CursorClip.h"

#include <QWidget>
#include <QWindow>

#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

void cursorclip::confine(const QWidget *widget, const QRect &globalRect) {
  if (widget == nullptr || globalRect.isEmpty()) {
    release();
    return;
  }

#ifdef Q_OS_WIN
  const QWidget *top    = widget->window();
  const QWindow *handle = (top != nullptr) ? top->windowHandle() : nullptr;
  if (handle == nullptr) return;

  // ClipCursor works in PHYSICAL screen pixels. Within one window the
  // scale is uniform, so the rectangle is taken in the window's client
  // coordinates, scaled, and then placed on the screen by Windows itself
  // -- right on any monitor, at any scaling.
  const double dpr  = handle->devicePixelRatio();
  const QPoint from = top->mapFromGlobal(globalRect.topLeft());
  const QPoint to   = top->mapFromGlobal(globalRect.bottomRight());

  POINT topLeft{static_cast<LONG>(std::lround(from.x() * dpr)),
                static_cast<LONG>(std::lround(from.y() * dpr))};
  POINT bottomRight{static_cast<LONG>(std::lround((to.x() + 1) * dpr)),
                    static_cast<LONG>(std::lround((to.y() + 1) * dpr))};

  const HWND hwnd = reinterpret_cast<HWND>(handle->winId());
  if (!ClientToScreen(hwnd, &topLeft) || !ClientToScreen(hwnd, &bottomRight))
    return;

  // RECT's right and bottom are EXCLUSIVE.
  const RECT clip{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
  ClipCursor(&clip);
#endif
}

void cursorclip::release() {
#ifdef Q_OS_WIN
  ClipCursor(nullptr);
#endif
}
