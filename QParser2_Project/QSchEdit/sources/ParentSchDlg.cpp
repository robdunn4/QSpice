#include "ParentSchDlg.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QVBoxLayout>

#include "DlgHelp.h"

ParentSchDlg::ParentSchDlg(const QStringList &parents,
                           const QStringList &openOnes,
                           const QString &childPath, QWidget *parent)
    : QDialog(parent) {
  setWindowTitle(tr("Open Parent Schematic"));

  const QFileInfo child(childPath);
  QDir            above(child.absolutePath());
  const bool      hasAbove = above.cdUp();

  // Where the search looked, for either sentence.
  QString where = QDir::toNativeSeparators(child.absolutePath());
  if (hasAbove)
    where = tr("%1 or the folder above it")
                .arg(QDir::toNativeSeparators(child.absolutePath()));

  QVBoxLayout *layout = new QVBoxLayout(this);

  QDialogButtonBox *buttons   = new QDialogButtonBox(this);
  QPushButton      *createBtn = buttons->addButton(tr("Create New Parent..."),
                                                   QDialogButtonBox::ActionRole);
  buttons->addButton(QDialogButtonBox::Cancel);
  dlghelp::addHelp(this, buttons, QStringLiteral("parent.schematic"));

  if (parents.isEmpty()) {
    QLabel *none = new QLabel(tr("No schematic in %1 has a block that opens "
                                 "%2.")
                                  .arg(where, child.fileName()),
                              this);
    none->setWordWrap(true);
    layout->addWidget(none);
  } else {
    QLabel *intro =
        new QLabel(tr("These schematics have a block that opens %1:")
                       .arg(child.fileName()),
                   this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    list = new QListWidget(this);
    for (const QString &path : parents) {
      QString text = QDir::toNativeSeparators(path);
      if (openOnes.contains(path)) text += tr("   (open)");

      QListWidgetItem *item = new QListWidgetItem(text, list);
      item->setData(Qt::UserRole, path);
    }
    list->setCurrentRow(0);
    list->setMinimumWidth(480);
    layout->addWidget(list);

    openBtn = buttons->addButton(tr("Open"), QDialogButtonBox::AcceptRole);
    openBtn->setDefault(true);
    connect(openBtn, &QPushButton::clicked, this,
            [this]() { finish(Choice::Open); });
    connect(list, &QListWidget::itemDoubleClicked, this,
            [this]() { finish(Choice::Open); });
  }

  layout->addWidget(buttons);

  connect(createBtn, &QPushButton::clicked, this,
          [this]() { finish(Choice::Create); });
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void ParentSchDlg::finish(Choice choice) {
  chosen = choice;

  if (choice == Choice::Open) {
    const QListWidgetItem *item =
        (list != nullptr) ? list->currentItem() : nullptr;
    if (item == nullptr) return;
    chosenPath = item->data(Qt::UserRole).toString();
  }

  accept();
}
