#include "NewFileDlg.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

#include "DlgHelp.h"

namespace {

// The list's pictures, in pixels.
constexpr int kIconSize = 32;

// Each item's description, kept in the item.
constexpr int kDescriptionRole = Qt::UserRole + 1;

} // namespace

NewFileDlg::NewFileDlg(const QIcon &schematic, const QIcon &symbol,
                       const QIcon &ascii, QWidget *parent)
    : QDialog(parent) {
  setWindowTitle(tr("Start a New File"));
  setWindowFlag(Qt::WindowContextHelpButtonHint, false);

  QVBoxLayout *layout = new QVBoxLayout(this);

  list = new QListWidget(this);
  list->setIconSize(QSize(kIconSize, kIconSize));
  list->setSelectionMode(QAbstractItemView::SingleSelection);
  list->setUniformItemSizes(true);
  list->setSpacing(2);

  struct Entry {
    QIcon   icon;
    QString name;
    QString about;
    Kind    kind;
  };
  const QList<Entry> entries = {
      {schematic, tr("Schematic"), tr("A new, untitled schematic."),
       Kind::Schematic},
      {symbol, tr("Symbol"), tr("A new, untitled symbol."), Kind::Symbol},
      {ascii, tr("ASCII File"),
       tr("A new, empty file in the editor for text files."), Kind::AsciiFile},
  };

  for (const Entry &entry : entries) {
    QListWidgetItem *item = new QListWidgetItem(entry.icon, entry.name, list);
    item->setData(Qt::UserRole, static_cast<int>(entry.kind));
    item->setData(kDescriptionRole, entry.about);
  }

  // Tall enough for all three, with no scroll bar.  Every row's own
  // height is added, with the spacing around each row and a little to
  // spare: The Windows 11 style draws rows taller than the first row's
  // size hint alone, which left a scroll bar (Robert, 2026-12-06).
  int listHeight = 2 * list->frameWidth() + list->spacing() * 2 + 8;
  for (int row = 0; row < list->count(); ++row)
    listHeight += std::max(list->sizeHintForRow(row), kIconSize + 4) +
                  list->spacing() * 2;
  list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list->setFixedHeight(listHeight);
  layout->addWidget(list);

  description = new QLabel(this);
  description->setWordWrap(true);
  description->setMinimumHeight(description->fontMetrics().lineSpacing() * 2);
  description->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  layout->addWidget(description);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("new.file"));
  layout->addWidget(buttons);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(list, &QListWidget::currentRowChanged, this,
          [this](int) { showDescription(); });
  connect(list, &QListWidget::itemDoubleClicked, this,
          [this](QListWidgetItem *) { accept(); });

  list->setCurrentRow(0);
  list->setFocus();
  showDescription();

  setMinimumWidth(360);
}

NewFileDlg::Kind NewFileDlg::chosen() const {
  const QListWidgetItem *item = list->currentItem();
  if (item == nullptr) return Kind::Schematic;
  return static_cast<Kind>(item->data(Qt::UserRole).toInt());
}

void NewFileDlg::showDescription() {
  const QListWidgetItem *item = list->currentItem();
  description->setText(
      item == nullptr ? QString() : item->data(kDescriptionRole).toString());
}
