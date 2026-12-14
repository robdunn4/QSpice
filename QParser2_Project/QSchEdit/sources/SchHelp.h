#pragma once

#include <QString>

class QWidget;

// QSpice's own help file, QSPICE.chm. The work is sch::link::help
// (QSpiceHelp.h, SchLink); this adds the message boxes and reads the
// page-name overrides from QSpiceHelpNdx.ini beside our settings file.
namespace SchHelp {

// Opens the help file at its default page.
bool showContents(QWidget *parent);

// Opens it at one topic -- a page name inside the CHM, such as
// "R-device.htm". A topic already showing is brought forward.
bool showTopic(QWidget *parent, const QString &pageName);

// Opens it at its Search tab and searches for `query`, as QSpice's
// Search Help does for selected text (sch::link::help::search()).
bool search(QWidget *parent, const QString &query);

// The help page for a symbol type, as the «type:» record stores it:
// "R", "QN", "MN", "Ø(.DLL)" -- in any case. Empty when there is no
// page for it.
//
// Mostly a RULE rather than a table -- the CHM names its device pages
// after the SPICE letter, so stripping a trailing N or P covers every
// polarity pair -- which is why it keeps working when QSpice adds a
// device. Only the handful that break the rule are listed, and the
// overrides file comes first.
QString pageForSymbolType(const QString &type);

// Closes any help window this process opened.
//
// Only OURS: a copy of the help the user opened from QSpice itself is
// left alone.
void closeAll();

} // namespace SchHelp
