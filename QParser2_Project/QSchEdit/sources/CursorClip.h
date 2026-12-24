#pragma once

#include <QRect>

class QWidget;

// Keeping the system pointer inside a rectangle -- Add Port keeps it on
// its block.
//
// On Windows this is the system's own clipping (ClipCursor), which holds
// the pointer smoothly at the edges. Elsewhere confine() does nothing,
// and the caller pulls the pointer back itself when it strays (see
// PinPlaceActivity).
//
// The clip is SYSTEM-WIDE while it lasts: whoever sets it must release
// it -- when its work ends, and whenever the application loses focus.
//
// No Q_OBJECT, so no moc.
namespace cursorclip {

// The pointer held to `globalRect` (global, device-independent pixels)
// of `widget`'s window. An empty rectangle releases it.
void confine(const QWidget *widget, const QRect &globalRect);

// The pointer free again.
void release();

} // namespace cursorclip
