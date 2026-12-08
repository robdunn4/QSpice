#include "PinOrderDlg.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QVBoxLayout>

#include "DlgHelp.h"

namespace {
// Each row remembers which pin it was.
constexpr int kIndexRole = Qt::UserRole;
} // namespace

bool PinOrderDlg::edit(QWidget *parent, const QString &title,
                       const QString &note, const QStringList &rowNames,
                       const QStringList &posRoles, int current,
                       QList<int> &order) {
  PinOrderDlg dlg(parent, title, note, rowNames, posRoles, current);
  if (dlg.exec() != QDialog::Accepted) return false;

  order = dlg.result();

  for (int i = 0; i < order.size(); ++i)
    if (order[i] != i) return true;

  return false; // the order it had
}

PinOrderDlg::PinOrderDlg(QWidget *parent, const QString &title,
                         const QString &note, const QStringList &rowNames,
                         const QStringList &posRoles, int current)
    : QDialog(parent), names(rowNames), roles(posRoles) {
  setWindowTitle(title);

  QLabel *noteLbl = new QLabel(note, this);
  noteLbl->setWordWrap(true);

  list = new QListWidget(this);
  list->setDragDropMode(QAbstractItemView::InternalMove);
  list->setDefaultDropAction(Qt::MoveAction);
  list->setSelectionMode(QAbstractItemView::SingleSelection);

  for (int i = 0; i < names.size(); ++i) {
    QListWidgetItem *row = new QListWidgetItem(list);
    row->setData(kIndexRole, i);
  }
  renumber();

  if (current >= 0 && current < list->count()) list->setCurrentRow(current);
  else if (list->count() > 0) list->setCurrentRow(0);

  upBtn   = new QPushButton(tr("Move &Up"), this);
  downBtn = new QPushButton(tr("Move &Down"), this);

  QVBoxLayout *btnCol = new QVBoxLayout();
  btnCol->addWidget(upBtn);
  btnCol->addWidget(downBtn);
  btnCol->addStretch();

  QHBoxLayout *middle = new QHBoxLayout();
  middle->addWidget(list, 1);
  middle->addLayout(btnCol);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("pin.order"));

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->addWidget(noteLbl);
  layout->addLayout(middle, 1);
  layout->addWidget(buttons);

  connect(upBtn, &QPushButton::clicked, this, [this]() { moveCurrent(-1); });
  connect(downBtn, &QPushButton::clicked, this, [this]() { moveCurrent(1); });
  connect(list, &QListWidget::currentRowChanged, this,
          [this](int) { updtButtons(); });

  // A row dragged to a new place takes that place's number and role.
  connect(list->model(), &QAbstractItemModel::rowsMoved, this,
          [this]() { renumber(); });
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  updtButtons();
  resize(320, 360);
}

void PinOrderDlg::moveCurrent(int step) {
  const int from = list->currentRow();
  const int to   = from + step;
  if (from < 0 || to < 0 || to >= list->count()) return;

  QListWidgetItem *row = list->takeItem(from);
  list->insertItem(to, row);
  list->setCurrentRow(to);
  renumber();
}

void PinOrderDlg::renumber() {
  for (int i = 0; i < list->count(); ++i) {
    QListWidgetItem *row  = list->item(i);
    const QString    name = names.value(row->data(kIndexRole).toInt());
    const QString    role = roles.value(i);

    QString shown = QStringLiteral("%1  %2").arg(i).arg(name);
    if (!role.isEmpty()) shown += QStringLiteral("  (%1)").arg(role);
    row->setText(shown);
  }
}

void PinOrderDlg::updtButtons() {
  const int row = list->currentRow();
  upBtn->setEnabled(row > 0);
  downBtn->setEnabled(row >= 0 && row + 1 < list->count());
}

QList<int> PinOrderDlg::result() const {
  QList<int> order;
  for (int i = 0; i < list->count(); ++i)
    order.append(list->item(i)->data(kIndexRole).toInt());
  return order;
}
