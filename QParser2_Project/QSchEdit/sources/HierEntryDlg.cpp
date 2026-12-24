#include "HierEntryDlg.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QRadioButton>
#include <QVBoxLayout>

#include "DlgHelp.h"
#include "DllBlock.h"
#include "SymPropsPnl.h"

namespace HierEntryDlg {

namespace {

enum Kind { Hierarchical = 0, Dll = 1, Other = 2 };

// The last choice, for the next time (this session only).
int     lastKind  = Hierarchical;
QString lastOther = QStringLiteral("X");

} // namespace

bool choose(QWidget *parent, QString &type) {
  QDialog dlg(parent);
  dlg.setWindowTitle(QObject::tr("Add Hierarchical Entry"));

  QVBoxLayout  *layout = new QVBoxLayout(&dlg);
  QButtonGroup *group  = new QButtonGroup(&dlg);

  QRadioButton *hierBtn =
      new QRadioButton(QObject::tr("&Hierarchical Schematic"), &dlg);
  QRadioButton *dllBtn   = new QRadioButton(QObject::tr("&DLL Block"), &dlg);
  QRadioButton *otherBtn = new QRadioButton(QObject::tr("&Other:"), &dlg);
  group->addButton(hierBtn, Hierarchical);
  group->addButton(dllBtn, Dll);
  group->addButton(otherBtn, Other);

  // Every other type QSpice accepts, as Symbol Properties lists them.
  QComboBox *otherBox = new QComboBox(&dlg);
  for (const QString &code : SymPropsPnl::symbolTypes()) {
    if (code.isEmpty() || code == DllBlock::typeName()) continue;
    otherBox->addItem(code);
  }
  otherBox->setCurrentText(lastOther);

  layout->addWidget(hierBtn);
  layout->addWidget(dllBtn);

  QHBoxLayout *otherRow = new QHBoxLayout();
  otherRow->addWidget(otherBtn);
  otherRow->addWidget(otherBox);
  otherRow->addStretch(1);
  layout->addLayout(otherRow);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  dlghelp::addHelp(&dlg, buttons, QStringLiteral("hier.entry"));
  layout->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg,
                   &QDialog::reject);

  // The list is for Other; choosing from it chooses Other.
  otherBox->setEnabled(lastKind == Other);
  QObject::connect(otherBtn, &QRadioButton::toggled, otherBox,
                   &QComboBox::setEnabled);

  group->button(lastKind)->setChecked(true);
  group->button(lastKind)->setFocus();

  if (dlg.exec() != QDialog::Accepted) return false;

  lastKind  = group->checkedId();
  lastOther = otherBox->currentText();

  if (lastKind == Dll) type = DllBlock::typeName();
  else if (lastKind == Other) type = lastOther;
  else type.clear();
  return true;
}

QString blockText(const QString &type, const QString &refdes,
                  const QString &name) {
  // The box: QSpice's drawn block -- blue outline, gray fill, P9 = 1 (the
  // block flag). Its top edge at y = 200; the name sits on it, anchored
  // at its bottom center (alignment 14), and the designator one grid
  // step higher.
  QString text = QStringLiteral("«schematic\n"
                                "  «component (0,0) 0 0\n"
                                "    «symbol\n");
  if (!type.isEmpty()) text += QStringLiteral("      «type: %1»\n").arg(type);

  text += QStringLiteral("      «shorted pins: false»\n"
                         "      «rect (-400,-200) (400,200) 0 0 0 0xff0000 "
                         "0xc8c8c8 -1 1 -1»\n"
                         "      «text (0,300) 1 14 0 0x1000000 -1 -1 \"%1\"»\n"
                         "      «text (0,200) 0.681 14 0 0x1000000 -1 -1 "
                         "\"%2\"»\n"
                         "    »\n"
                         "  »\n"
                         "»\n")
              .arg(refdes, name);
  return text;
}

} // namespace HierEntryDlg
