#include "UserSymDirsDlg.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <QSpicePrefs.h>

#include "DlgHelp.h"

UserSymDirsDlg::UserSymDirsDlg(const QStringList &dirs, QWidget *parent)
    : QDialog(parent) {
  setWindowTitle(tr("User-Supplied Symbol Directories"));
  resize(560, 320);

  list = new QListWidget(this);
  for (const QString &dir : dirs) list->addItem(QDir::toNativeSeparators(dir));

  QPushButton *addBtn = new QPushButton(tr("&Add..."), this);
  removeBtn           = new QPushButton(tr("&Remove"), this);
  upBtn               = new QPushButton(tr("Move &Up"), this);
  downBtn             = new QPushButton(tr("Move &Down"), this);

  QVBoxLayout *btnCol = new QVBoxLayout();
  btnCol->addWidget(addBtn);
  btnCol->addWidget(removeBtn);
  btnCol->addSpacing(12);
  btnCol->addWidget(upBtn);
  btnCol->addWidget(downBtn);
  btnCol->addStretch();

  QHBoxLayout *body = new QHBoxLayout();
  body->addWidget(list);
  body->addLayout(btnCol);

  QDialogButtonBox *okCancel = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, okCancel, QStringLiteral("user.symdirs"));

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->addLayout(body);
  layout->addWidget(okCancel);

  connect(addBtn, &QPushButton::clicked, this, [this]() { addDir(); });
  connect(removeBtn, &QPushButton::clicked, this, [this]() { removeDir(); });
  connect(upBtn, &QPushButton::clicked, this, [this]() { moveSel(-1); });
  connect(downBtn, &QPushButton::clicked, this, [this]() { moveSel(1); });
  connect(list, &QListWidget::currentRowChanged, this,
          [this](int) { updtButtons(); });
  connect(okCancel, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(okCancel, &QDialogButtonBox::rejected, this, &QDialog::reject);

  if (list->count() > 0) list->setCurrentRow(0);
  updtButtons();
}

QStringList UserSymDirsDlg::dirs() const {
  QStringList out;
  for (int i = 0; i < list->count(); ++i) out.append(list->item(i)->text());
  return out;
}

void UserSymDirsDlg::addDir() {
  const QString dir = QFileDialog::getExistingDirectory(
      this, tr("Add a Symbol Directory"), QString());
  if (dir.isEmpty()) return; // canceled

  for (const QString &existing : dirs()) {
    if (!sch::link::prefs::sameDirectory(existing, dir)) continue;

    QMessageBox::information(this, windowTitle(),
                             tr("That folder is already in the list:\n%1")
                                 .arg(QDir::toNativeSeparators(dir)));
    return;
  }

  list->addItem(QDir::toNativeSeparators(dir));
  list->setCurrentRow(list->count() - 1);
}

void UserSymDirsDlg::removeDir() {
  const int row = list->currentRow();
  if (row < 0) return;

  delete list->takeItem(row);
  updtButtons();
}

void UserSymDirsDlg::moveSel(int step) {
  const int row = list->currentRow();
  const int to  = row + step;
  if (row < 0 || to < 0 || to >= list->count()) return;

  QListWidgetItem *item = list->takeItem(row);
  list->insertItem(to, item);
  list->setCurrentRow(to);
}

void UserSymDirsDlg::updtButtons() {
  const int row = list->currentRow();

  removeBtn->setEnabled(row >= 0);
  upBtn->setEnabled(row > 0);
  downBtn->setEnabled(row >= 0 && row < list->count() - 1);
}
