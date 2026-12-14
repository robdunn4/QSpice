#include "AutoSymbolDlg.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "DlgHelp.h"

namespace {

// How much of the text is shown.  A whole library can run to megabytes,
// and the start is what tells the user what it is.
constexpr qsizetype kShownChars = 20000;

// The dialog's result for No: Accepted is Yes.  Rejected is Cancel.
constexpr int kAnswerNo = 2;

} // namespace

namespace AutoSymbolDlg {

Answer ask(QWidget *parent, const QString &text, const QString &fileName,
           bool offerEntire, bool &entireText, bool &excludeComments,
           bool symbolEditor) {
  entireText = false;

  QDialog box(parent);
  box.setWindowTitle(QObject::tr("Autogenerate Symbol"));
  box.setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(&box);

  const QString question =
      fileName.isEmpty()
          ? QObject::tr("Should a symbol for this model be created?")
          : QObject::tr("Should a symbol for the model in %1 be created?")
                .arg(fileName);
  QLabel *questionLbl = new QLabel(question, &box);
  questionLbl->setWordWrap(true);
  layout->addWidget(questionLbl);

  QPlainTextEdit *textBox = new QPlainTextEdit(&box);
  textBox->setReadOnly(true);
  textBox->setLineWrapMode(QPlainTextEdit::NoWrap);
  textBox->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  QString shown = text;
  shown.remove(QLatin1Char('\r'));
  if (shown.size() > kShownChars)
    shown = shown.left(kShownChars) + QChar(0x2026); // …
  textBox->setPlainText(shown);
  layout->addWidget(textBox, 1);

  QCheckBox *entireBox = nullptr;
  if (offerEntire) {
    entireBox = new QCheckBox(QObject::tr("Include entire file"), &box);
    entireBox->setToolTip(
        QObject::tr("Embed every line of the file in the symbol, not only "
                    "the subcircuit's"));
    layout->addWidget(entireBox);
  }

  QCheckBox *excludeBox = new QCheckBox(QObject::tr("Exclude Comments"), &box);
  excludeBox->setToolTip(
      QObject::tr("Leave comments out of the symbol, as QSpice does. Kept, "
                  "they can be read in the symbol's library file."));
  excludeBox->setChecked(excludeComments);
  layout->addWidget(excludeBox);

  // In the symbol editor, No is Cancel: There is nothing to place the
  // text as.
  QDialogButtonBox::StandardButtons which =
      QDialogButtonBox::Yes | QDialogButtonBox::No;
  if (!symbolEditor) which |= QDialogButtonBox::Cancel;

  QDialogButtonBox *buttons = new QDialogButtonBox(which, &box);
  buttons->button(QDialogButtonBox::Yes)->setDefault(true);
  QObject::connect(buttons->button(QDialogButtonBox::Yes),
                   &QPushButton::clicked, &box, &QDialog::accept);
  if (symbolEditor) {
    QObject::connect(buttons->button(QDialogButtonBox::No),
                     &QPushButton::clicked, &box, &QDialog::reject);
  } else {
    QObject::connect(buttons->button(QDialogButtonBox::No),
                     &QPushButton::clicked, &box,
                     [&box]() { box.done(kAnswerNo); });
    QObject::connect(buttons->button(QDialogButtonBox::Cancel),
                     &QPushButton::clicked, &box, &QDialog::reject);
  }
  dlghelp::addHelp(&box, buttons, QStringLiteral("auto.symbol"));
  layout->addWidget(buttons);

  box.resize(640, 420);
  const int result = box.exec();
  if (result != QDialog::Rejected) excludeComments = excludeBox->isChecked();

  if (result == QDialog::Accepted) {
    entireText = (entireBox != nullptr) && entireBox->isChecked();
    return Answer::Yes;
  }
  if (result == kAnswerNo) return Answer::No;
  return Answer::Cancel;
}

} // namespace AutoSymbolDlg
