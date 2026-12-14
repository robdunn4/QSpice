#pragma once

#include <QString>

class QWidget;

// The About box every program shows: its name and version, the shared
// libraries it was linked with -- each as it reports itself -- and the
// program's own icon beside the text.
//
// Below the libraries: What it was built with (compiler, Qt), the
// system it runs on, QSpice's folder, and the build time of each QSpice
// program.  Copy puts the same information on the clipboard as plain text
// for a problem report.
namespace sch::app {

// The libraries, one row each (name, version), lowest first: each depends
// only on those above it. Rich text, for QMessageBox.
QString libraryVersionsHtml();

// Everything the About box shows, as plain text with aligned columns --
// what Copy puts on the clipboard.  `version` as for showAbout().
QString aboutText(const QString &programName, const QString &version);

// Shows the box, modal. `version` as the program formats it for its About
// box: "0.1.0 (RELEASE)" or "0.1.0 (DEBUG)".
//
// `helpId`, if not empty, is the help page to open from the box's Help
// button and with F1 (see sch::core::requestHelp()).  Empty, or with no
// help handler set, the box has no Help button.
void showAbout(QWidget *parent, const QString &programName,
               const QString &version, const QString &helpId = QString());

}   // namespace sch::app
