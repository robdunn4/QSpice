#include "SchNetDescDlg.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

#include "DlgHelp.h"

SchNetDescDlg::SchNetDescDlg(const QString &text, QWidget *parent)
    : QDialog(parent) {
  setWindowTitle(tr("Port Description"));
  setModal(true);

  QVBoxLayout *layout = new QVBoxLayout(this);

  QLabel *blurb =
      new QLabel(tr("A description added to a port in the interest of "
                    "documentation."),
                 this);
  blurb->setAlignment(Qt::AlignHCenter);
  blurb->setWordWrap(true);
  layout->addWidget(blurb);

  editor = new QLineEdit(this);
  editor->setText(text);
  layout->addWidget(editor);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("port.description"));
  layout->addWidget(buttons);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  // Sized for the blurb rather than the field: one line of text needs
  // no height.
  resize(440, 0);
}

QString SchNetDescDlg::text() const {
  // simplified() as well as the control's own single-line nature: a
  // paste carrying line breaks is joined rather than truncated at the
  // first one, and the surrounding whitespace that leaves behind is
  // collapsed.
  return editor->text().simplified();
}

bool SchNetDescDlg::edit(QWidget *parent, const QString &before,
                         QString &after) {
  SchNetDescDlg dlg(before, parent);
  if (dlg.exec() != QDialog::Accepted) return false;

  after = dlg.text();
  return true;
}
