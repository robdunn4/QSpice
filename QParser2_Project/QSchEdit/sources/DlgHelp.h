#pragma once

#include <QBoxLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include <ContextHelp.h>
#include <SchHelpRequest.h>

// Help for QSchEdit's own dialogs, as SchOutput's print dialogs have it
// (Robert, 2026-12-06): the dialog's help ID -- for F1, through SchApp's
// F1Filter -- and, when the program offers help, a Help button in its
// button box. QDialogButtonBox puts a HelpRole button where the platform
// does: at the far right on Windows. MainWin::helpPage() says which page
// each ID opens.
//
// Header-only, no Q_OBJECT.
namespace dlghelp {

// Gives `dialog` the help ID `helpId`, and `buttons` a Help button that
// asks for it -- the button only if help is offered (SchHelpRequest.h).
inline void addHelp(QWidget *dialog, QDialogButtonBox *buttons,
                    const QString &helpId) {
  dialog->setProperty(sch::app::kHelpIdProperty, helpId);
  if (!sch::core::helpAvailable()) return;

  QPushButton *help = buttons->addButton(QDialogButtonBox::tr("Help"),
                                         QDialogButtonBox::HelpRole);
  QObject::connect(help, &QPushButton::clicked, dialog,
                   [helpId]() { sch::core::requestHelp(helpId); });
}

// For a window with a row of buttons of its own rather than a button
// box (the Interactive BOM, the text window): a Help button added at the
// end of `row` -- the far right -- if help is offered. It asks for
// `window`'s help ID when clicked, so a caller may change the ID later
// (setHelpId()). Null if help is not offered.
inline QPushButton *addHelpButton(QWidget *window, QBoxLayout *row) {
  if (!sch::core::helpAvailable()) return nullptr;

  QPushButton *help = new QPushButton(QPushButton::tr("Help"), window);
  row->addWidget(help);
  QObject::connect(help, &QPushButton::clicked, window, [window]() {
    sch::core::requestHelp(
        window->property(sch::app::kHelpIdProperty).toString());
  });
  return help;
}

// Gives `dialog` the help ID `helpId` only: F1 opens its page. For a
// dialog with no button box of ours -- a message box, Qt's print preview.
inline void setHelpId(QWidget *dialog, const QString &helpId) {
  dialog->setProperty(sch::app::kHelpIdProperty, helpId);
}

// Not help, but shared by QSchEdit's dialogs the same way: Asks whether
// to discard the changes not yet applied, for a dialog closed by Cancel,
// Escape, or its close button (Robert, 2026-12-22).  True to discard; the
// default answer keeps the dialog open.
inline bool confirmDiscard(QWidget *dialog, const QString &title) {
  return QMessageBox::question(
             dialog, title,
             QMessageBox::tr("Discard the changes not yet applied?"),
             QMessageBox::Discard | QMessageBox::Cancel,
             QMessageBox::Cancel) == QMessageBox::Discard;
}

} // namespace dlghelp
