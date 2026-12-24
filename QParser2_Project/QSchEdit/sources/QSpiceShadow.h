#pragma once

#include <QList>
#include <QString>
#include <QStringList>

class QWidget;

// QSchEdit's own copies ("shadows") of the QSpice settings it draws with:
// the CAD colors and sizes and the user symbol folders. QSchEdit only
// READS QSpice's registry settings; it draws with these copies, kept in
// QSchEdit.ini.
//
// Two sections, one line per setting, the registry's own names and text:
//
//   [QSpiceShadow]    what QSchEdit uses
//   [QSpiceLastSeen]  what QSpice had when QSchEdit last looked
//
// A copy EQUAL to what QSpice last had is FOLLOWING QSpice; one that
// differs is QSchEdit's own OVERRIDE. When QSpice's value changes:
//
//   - followed:   the user is asked whether to take QSpice's new value
//                 (Yes: copy and last-seen both become it; No: only
//                 last-seen does -- the copy becomes an override)
//   - overridden: nothing is asked; last-seen is updated quietly
//
// That works across runs too: last-seen is what tells "QSpice changed
// while QSchEdit was closed" from "the user overrode it". On the very
// first run there are no copies yet, and every setting starts out
// following QSpice.
//
// The values themselves are applied through sch::link::prefs::useValue(),
// so every accessor (and qspiceRenderStyle()) returns QSchEdit's copy.
namespace QSpiceShadow {

// One followed setting QSpice has changed.
struct Change {
  QString name;   // registry name, "CADlineWidth"
  QString ours;   // QSchEdit's copy, as text
  QString qspice; // QSpice's value now, as text
};

// What compare() found.
struct Result {
  QList<Change> pending; // followed settings QSpice changed: ask
  QStringList   applied; // names whose copy in use changed just now
};

// Reads the copies from the ini and QSpice's values from the registry,
// starts any missing copy as QSpice's value, notes overrides' new QSpice
// values quietly, and applies the copies to sch::link::prefs. Call after
// sch::link::prefs::load(). Asks nothing -- the caller asks about
// `pending` (ask()) and then calls accept() or decline().
Result compare();

// The user's answer. accept(): QSchEdit takes QSpice's values;
// decline(): it keeps its own, now overrides. Both write the ini.
// accept() applies the new values to sch::link::prefs.
void accept(const QList<Change> &changes);
void decline(const QList<Change> &changes);

// Asks whether to take QSpice's new values, listing them. True for Yes.
bool ask(QWidget *parent, const QList<Change> &changes);

// QSchEdit's own change to a setting (the symbol folders, say): the copy
// becomes `text`, written to the ini and applied. QSpice is not touched.
void setOurs(const QString &name, const QString &text);

// Whether `name` is one of the drawing values (colors, sizes) -- as
// against UserSymbolDirectories.
bool isDrawingValue(const QString &name);

// The registry name of the user symbol folders.
QString userSymbolDirectoriesName();

// Whether `name` is one of the 20 colors (a drawing value that is not a
// size).
bool isColor(const QString &name);

// The 20 colors, in QSpice's order (its Color Preferences list).
QStringList colorNames();

// A setting's name as the user knows it: QSpice's wording for the colors
// ("Wire Color"), with its spelling slips corrected.
QString label(const QString &name);

// QSpice's value for `name` now, read afresh from the registry (the stock
// value for one an older QSpice does not write).
QString qspiceValue(const QString &name);

// QSchEdit follows QSpice again for `names`: each copy, and what QSpice
// was last seen to have, become QSpice's value now -- written to the ini
// and applied.
void useQSpice(const QStringList &names);

} // namespace QSpiceShadow
