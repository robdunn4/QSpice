#include "SchOmittedDlg.h"

#include <QMessageBox>
#include <QObject>
#include <QStringList>
#include <QWidget>

#include <ErrorDlg.h>

namespace SchOmittedDlg {

void warn(QWidget *parent, const QString &title, const QString &intro,
          const QList<sch::core::recordrules::Omitted> &omitted,
          const QString &outro, const QString &kept,
          const std::function<void()> &report) {
  if (omitted.isEmpty()) return;

  QString text = intro + QStringLiteral("\n\n");
  for (const QString &line : sch::core::recordrules::summary(omitted))
    text += QStringLiteral("    ") + line + QLatin1Char('\n');
  if (!outro.isEmpty()) text += QLatin1Char('\n') + outro;

  QStringList details;
  for (const sch::core::recordrules::Omitted &one : omitted)
    details << QStringLiteral("%1 %2:\n    %3")
                   .arg(one.kind, one.where, one.record);

  sch::app::errordlg::Message message;
  message.kind         = sch::app::errordlg::Kind::Warning;
  message.title        = title;
  message.text         = text.trimmed();
  message.detailsIntro = QObject::tr("Every record left out:");
  message.details      = details.join(QLatin1Char('\n'));
  message.kept         = kept;
  message.report       = report;
  message.helpId       = QStringLiteral("file.parse");
  sch::app::errordlg::show(parent, message);
}

void warnLibraryNotes(QWidget *parent) {
  const QStringList notes = sch::core::recordrules::takeLibraryNotes();
  if (notes.isEmpty()) return;

  QString text =
      QObject::tr("Some symbol library files contain records a symbol may not "
                  "hold. Those records were left out, so these symbols are "
                  "placed without them:\n\n");
  for (const QString &note : notes)
    text += QStringLiteral("    ") + note + QLatin1Char('\n');
  text += QObject::tr(
      "\nThe library files themselves are unchanged. The log has every "
      "record.");

  QMessageBox::warning(parent, QObject::tr("Library Records Omitted"), text);
}

} // namespace SchOmittedDlg
