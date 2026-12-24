#pragma once

#include <QString>

class QWidget;

// A short notice centered on a view -- "Allow Overlapping Pins Disabled"
// -- that goes away by itself after kViewNoticeMs. One per host: a new
// notice replaces the one showing and starts the time again. It takes no
// clicks, so work carries on underneath it.
inline constexpr int kViewNoticeMs = 1500;

void showViewNotice(QWidget *host, const QString &text);
