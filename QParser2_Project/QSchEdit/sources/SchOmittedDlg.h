#pragma once

#include <QList>
#include <QString>

#include <SchRecordRules.h>

class QWidget;

// The dialogs that report records SchRecordRules left out -- the editor's
// half of it, split out so the rules themselves need no widgets.
//
// No moc.
namespace SchOmittedDlg {

// `intro`, the summary (count per kind and place), then `outro`; every
// record under Show Details.
void warn(QWidget *parent, const QString &title, const QString &intro,
          const QList<sch::core::recordrules::Omitted> &omitted,
          const QString                                &outro);

// Shows (and clears) the notes the symbol libraries collected while
// loading, if there are any -- one dialog for all of them.
void warnLibraryNotes(QWidget *parent);

} // namespace SchOmittedDlg
