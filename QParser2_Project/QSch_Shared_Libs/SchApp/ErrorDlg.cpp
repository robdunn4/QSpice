#include "ErrorDlg.h"

#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <QDir>
#include <QFileInfo>

#include <SchHelpRequest.h>

#include "AppLog.h"
#include "ContextHelp.h"
#include "PathLabel.h"

namespace sch::app::errordlg {
namespace {

// The paragraph under a failure whose evidence is kept.
QString reportText(const QString &kept) {
  QString text = QObject::tr(
      "To report this, click Save Diagnostic Report now or use Help > Save "
      "Diagnostic Report before closing this window.");
  if (!kept.isEmpty())
    text += QLatin1Char(' ') +
            QObject::tr("A copy of %1 is kept until then.").arg(kept);
  return text;
}

// A label whose text can be selected and copied, wrapped to the dialog.
QLabel *textLabel(const QString &text, QWidget *parent) {
  QLabel *label = new QLabel(text, parent);
  label->setTextFormat(Qt::PlainText); // file names and parser text as is
  label->setWordWrap(true);
  label->setTextInteractionFlags(Qt::TextSelectableByMouse |
                                 Qt::TextSelectableByKeyboard);
  label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
  return label;
}

class Dialog : public QDialog {
public:
  Dialog(QWidget *parent, const QString &text)
      : QDialog(parent), allText(text) {}

protected:
  // Ctrl+C with nothing selected: The whole message, as a QMessageBox
  // copies it.  A selection is copied by the label that has it.
  void keyPressEvent(QKeyEvent *event) override {
    if (event->matches(QKeySequence::Copy)) {
      const QLabel *focus = qobject_cast<const QLabel *>(focusWidget());
      if (focus == nullptr || !focus->hasSelectedText()) {
        QApplication::clipboard()->setText(allText);
        return;
      }
    }
    QDialog::keyPressEvent(event);
  }

  void showEvent(QShowEvent *event) override {
    QDialog::showEvent(event);
    // What a QMessageBox does as it shows: Screen readers announce it,
    // and Windows may sound it.
    QAccessibleEvent alert(this, QAccessible::Alert);
    QAccessible::updateAccessibility(&alert);
  }

  QString allText;
};

} // namespace

void show(QWidget *parent, const Message &message) {
  const bool isError      = message.kind == Kind::Error;
  const bool offersReport = static_cast<bool>(message.report);

  // Everything, for the log and for Ctrl+C.
  const QString nativePath = QDir::toNativeSeparators(message.path);
  QString       all        = message.text;
  if (!nativePath.isEmpty()) all += QStringLiteral("\n\n") + nativePath;
  if (!message.detailsIntro.isEmpty())
    all += QStringLiteral("\n\n") + message.detailsIntro;
  if (!message.details.isEmpty())
    all += QStringLiteral("\n\n") + message.details;
  if (offersReport) all += QStringLiteral("\n\n") + reportText(message.kept);

  sch::app::log::boxShown(isError ? QStringLiteral("Error")
                                  : QStringLiteral("Warning"),
                          message.title, all);

  Dialog dlg(parent, message.title + QStringLiteral("\n\n") + all);
  dlg.setWindowTitle(message.title);
  dlg.setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(&dlg);

  // The icon at the top left of the text, as a message box has it.
  QHBoxLayout *top  = new QHBoxLayout;
  QLabel      *icon = new QLabel(&dlg);
  const int    size =
      dlg.style()->pixelMetric(QStyle::PM_MessageBoxIconSize, nullptr, &dlg);
  icon->setPixmap(dlg.style()
                      ->standardIcon(isError ? QStyle::SP_MessageBoxCritical
                                             : QStyle::SP_MessageBoxWarning,
                                     nullptr, &dlg)
                      .pixmap(size, size));
  icon->setAlignment(Qt::AlignTop);
  top->addWidget(icon, 0, Qt::AlignTop);

  QVBoxLayout *texts = new QVBoxLayout;
  texts->addWidget(textLabel(message.text, &dlg));
  if (!nativePath.isEmpty()) {
    // Set apart from the text as its paragraphs are.
    texts->addSpacing(dlg.fontMetrics().lineSpacing() / 2);
    texts->addWidget(new PathLabel(nativePath, &dlg));
  }
  if (!message.detailsIntro.isEmpty())
    texts->addWidget(textLabel(message.detailsIntro, &dlg));
  top->addLayout(texts, 1);
  layout->addLayout(top);

  if (!message.details.isEmpty()) {
    QPlainTextEdit *box = new QPlainTextEdit(&dlg);
    box->setReadOnly(true);
    box->setLineWrapMode(QPlainTextEdit::NoWrap);
    box->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    box->setPlainText(message.details);
    layout->addWidget(box, 1);
  }

  if (offersReport)
    layout->addWidget(textLabel(reportText(message.kept), &dlg));
  if (message.details.isEmpty()) layout->addStretch(1);

  QDialogButtonBox *buttons = new QDialogButtonBox(&dlg);
  bool              report  = false;
  if (offersReport) {
    QPushButton *save = buttons->addButton(
        QObject::tr("Save Diagnostic Report..."), QDialogButtonBox::ActionRole);
    QObject::connect(save, &QPushButton::clicked, &dlg, [&dlg, &report]() {
      report = true;
      dlg.accept();
    });
  }
  QPushButton *ok = buttons->addButton(QDialogButtonBox::Ok);
  ok->setDefault(true);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);
  if (!message.helpId.isEmpty()) {
    dlg.setProperty(kHelpIdProperty, message.helpId); // F1
    if (sch::core::helpAvailable()) {
      QPushButton *help =
          buttons->addButton(QObject::tr("Help"), QDialogButtonBox::HelpRole);
      const QString helpId = message.helpId;
      QObject::connect(help, &QPushButton::clicked, &dlg,
                       [helpId]() { sch::core::requestHelp(helpId); });
    }
  }
  layout->addWidget(buttons);

  // Wide enough for the whole path, if there is one and the screen allows.
  const int pathWidth = dlg.fontMetrics().horizontalAdvance(nativePath);
  const int width =
      qBound(message.details.isEmpty() ? 520 : 640, pathWidth + size + 80, 900);
  dlg.resize(width, message.details.isEmpty() ? dlg.sizeHint().height() : 400);
  ok->setFocus();
  dlg.exec();

  if (report) message.report();
}

QString parseErrorText(const QString &error, int line) {
  QString text = error;
  if (!text.isEmpty()) text[0] = text.at(0).toUpper();
  if (line > 0) text = QObject::tr("Line %1: %2").arg(line).arg(text);
  return text;
}

QString fileMessage(const QString &what, const QString &path,
                    const QString &reason) {
  return QStringLiteral("%1\n\n%2")
      .arg(what.arg(QFileInfo(path).fileName()), reason);
}

} // namespace sch::app::errordlg
