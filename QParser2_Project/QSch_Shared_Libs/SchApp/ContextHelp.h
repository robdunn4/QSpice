#pragma once

#include <QObject>
#include <QString>

class QEvent;
class QWidget;

// Context-sensitive help: F1 anywhere in the program -- the main window, a
// modal dialog, a control with focus -- asks for the help of the most
// specific context that has a help ID, through SchCore's requestHelp()
// (SchHelpRequest.h): the program shows the page (QSchView: in the web
// browser, ViewerWin::showHelp()). Dialogs' Help buttons ask the same way.
//
// A help ID is a widget's "helpId" property (kHelpIdProperty), set where
// the widget is made: setProperty(kHelpIdProperty, "print.dialog"). Shared
// dialogs (SchOutput) carry generic IDs; each program says which of its
// pages an ID means.
namespace sch::app {

inline constexpr const char *kHelpIdProperty = "helpId";

// The help ID for `from` (or, if null, the widget with focus, else the
// active window): its own, else the nearest ancestor's. Empty if none
// has one.
QString contextId(QWidget *from = nullptr);

// Catches F1 for the whole program and asks for the context's help
// (contextId(), sch::core::requestHelp()). Installed on the application, it
// takes F1 before any shortcut can, so it works inside modal dialogs too -- a
// main window's F1 shortcut is blocked there. An action may still SHOW F1 as
// its shortcut. Owned by the application; installed once, later calls are
// ignored.
class F1Filter : public QObject {
public:
  static void install();

  bool eventFilter(QObject *watched, QEvent *event) override;

protected:
  F1Filter();
};

} // namespace sch::app
