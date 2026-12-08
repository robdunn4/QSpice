#include "SymPinAssocDlg.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QObject>
#include <QVBoxLayout>

#include <memory>

#include <ArgUtils2.h>
#include <ItemPin.h>
#include <SchStringDecode.h>

#include "DlgHelp.h"
#include "SymPinRefs.h"

namespace {

// How an index reads: "(none)", "2 - P3", or "5 (no such pin)".
QString describe(int index, const QStringList &pinNames) {
  if (index < 0) return QObject::tr("(none)");
  if (index >= pinNames.size())
    return QObject::tr("%1 (no such pin)").arg(index);
  return QStringLiteral("%1 - %2").arg(index).arg(pinNames.at(index));
}

} // namespace

namespace SymPinAssocDlg {

bool choose(QWidget *parent, int current, const QStringList &pinNames,
            int &chosen) {
  QDialog dlg(parent);
  dlg.setWindowTitle(QObject::tr("Associated Pin"));

  QLabel    *currentLbl = new QLabel(describe(current, pinNames), &dlg);
  QComboBox *pinBox     = new QComboBox(&dlg);

  pinBox->addItem(describe(-1, pinNames), -1);
  for (int i = 0; i < pinNames.size(); ++i)
    pinBox->addItem(describe(i, pinNames), i);

  // The current pin preselected; an index with no pin, none.
  const int at = pinBox->findData(current);
  pinBox->setCurrentIndex(at >= 0 ? at : 0);

  QFormLayout *form = new QFormLayout;
  form->addRow(QObject::tr("Current pin:"), currentLbl);
  form->addRow(QObject::tr("&New pin:"), pinBox);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  dlghelp::addHelp(&dlg, buttons, QStringLiteral("pin.assoc"));
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg,
                   &QDialog::reject);

  QVBoxLayout *layout = new QVBoxLayout(&dlg);
  layout->addLayout(form);
  if (pinNames.isEmpty())
    layout->addWidget(
        new QLabel(QObject::tr("This symbol has no pins."), &dlg));
  layout->addWidget(buttons);

  pinBox->setFocus();
  if (dlg.exec() != QDialog::Accepted) return false;

  chosen = pinBox->currentData().toInt();
  return true;
}

bool chooseFor(QWidget *parent, const NodePtr &record, int &chosen) {
  const ArgPinNdx *field = SymPinRefs::pinNdxOf(record);
  if (field == nullptr || record->parent() == nullptr) return false;

  // The symbol's pins, in record order: their position is the index.
  QStringList pinNames;
  for (const NodePtr &child : record->parent()->children()) {
    if (child->getEnumID() != QPI::PIN) continue;

    const ItemPinPtr pin = std::static_pointer_cast<ItemPin>(child->item());
    pinNames.append(sch::core::decodeQSpiceString(pin->pinLabel.getValue()));
  }

  const int current = field->getValue();
  if (!choose(parent, current, pinNames, chosen)) return false;
  return chosen != current;
}

} // namespace SymPinAssocDlg
