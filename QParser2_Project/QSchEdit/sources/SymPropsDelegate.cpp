#include "SymPropsDelegate.h"

#include "SchListEdit.h"
#include "SchNameEdit.h"

#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QStandardItemModel>
#include <QStyle>
#include <QTimer>
#include <QTreeView>

QWidget *SymPropsDelegate::createEditor(QWidget                    *parent,
                                        const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const {
  if (!index.data(kEditableRole).toBool()) return nullptr;

  const QStringList choices = index.data(kChoicesRole).toStringList();

  // An OPEN list gets a text field with the list on a button beside it;
  // see SchListEdit for why not an editable combo.
  if (!choices.isEmpty() && index.data(kOpenListRole).toBool())
    return new SchListEdit(choices, parent);

  if (!choices.isEmpty()) {
    // OPEN or CLOSED, per row. The shorted-pins flag really is
    // true-or-false, so its list is the whole of what is allowed. The
    // symbol type list is what QSpice OFFERS, not a guarantee -- a file
    // can carry a type we have not cataloged, and refusing to let the
    // user type one would make the pane unable to express its own
    // input.
    QComboBox *combo = new QComboBox(parent);

    // A CHECK MARK against the current value, exactly one at a time.
    //
    // Built from a model rather than addItems() so each row can carry a
    // check state. The items are checkABLE but not USER-checkable: the
    // view still draws the indicator, while a click selects the row and
    // closes the popup as normal instead of toggling a box and leaving
    // the popup open.
    QStandardItemModel *model = new QStandardItemModel(combo);

    for (const QString &choice : choices) {
      QStandardItem *entry = new QStandardItem(choice);
      entry->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
      entry->setData(Qt::Unchecked, Qt::CheckStateRole);
      model->appendRow(entry);
    }

    combo->setModel(model);

    // Exactly one: the old mark is cleared as the new one is set, so
    // the invariant holds without having to scan the list.
    const auto markCurrent = [combo, model](int now) {
      for (int row = 0; row < model->rowCount(); ++row)
        model->item(row)->setData(row == now ? Qt::Checked : Qt::Unchecked,
                                  Qt::CheckStateRole);
    };

    connect(combo, &QComboBox::currentIndexChanged, combo, markCurrent);

    // A pick COMMITS at once, as the editor closing would: a choice
    // attribute's LOOKUP merge, say, shows straight away instead of when
    // the pointer next leaves the cell (Robert, 2026-12-03). The same
    // pair Qt sends on focus-out. Escape picks nothing, so nothing
    // changes; the value already there pushes nothing
    // (SymPropsPnl::onValueEdited()).
    SymPropsDelegate *self = const_cast<SymPropsDelegate *>(this);
    connect(combo, &QComboBox::activated, self, [self, combo](int) {
      emit self->commitData(combo);
      emit self->closeEditor(combo, QAbstractItemDelegate::NoHint);
    });

    // TIGHT rows in the popup. A list of 33 one- and two-character
    // values at the default item height is mostly empty space, and long
    // enough to need scrolling for no reason.
    //
    // A view of its own is required: the default popup is not a
    // QListView whose stylesheet we can reach, and setting a height on
    // the combo itself styles the closed control, not the list.
    //
    QListView *list = new QListView(combo);
    list->setUniformItemSizes(true);
    list->setSpacing(0);
    list->setStyleSheet(
        QStringLiteral("QListView::item { padding: 0px; margin: 0px; }"));

    combo->setView(list);

    // OPAQUE, or the view's own painting of the cell shows through --
    // the row is selected while being edited, so its white-on-blue text
    // appears behind the editor's black text.
    combo->setAutoFillBackground(true);
    combo->setAttribute(Qt::WA_OpaquePaintEvent, false);

    // A CLOSED list opens as soon as the editor does: picking from it is
    // the only thing that can be done, and without this the user clicks
    // three times to change one value.
    //
    // An OPEN list does NOT, because the popup covers the text field --
    // there would be no way to type a value that is not in the list,
    // which is the whole point of the list being open.
    //
    // Queued, because the editor is not yet placed or shown when
    // createEditor() returns, and a popup from an unplaced widget
    // appears in the wrong spot.
    QTimer::singleShot(0, combo, [combo]() { combo->showPopup(); });

    return combo;
  }

  // A name field rejects spaces; anything else takes arbitrary text.
  QLineEdit *line = index.data(kNameRole).toBool() ? new SchNameEdit(parent)
                                                   : new QLineEdit(parent);

  // Same reason as the combo: without this the cell's own text shows
  // through the editor.
  line->setAutoFillBackground(true);

  return line;
}

void SymPropsDelegate::setEditorData(QWidget           *editor,
                                     const QModelIndex &index) const {
  const QString value = index.data(Qt::EditRole).toString();

  if (SchListEdit *list = dynamic_cast<SchListEdit *>(editor)) {
    list->setText(value);
    return;
  }

  if (QComboBox *combo = qobject_cast<QComboBox *>(editor)) {
    // CASE-INSENSITIVE: "Allow Shorted Pins" is shown as True/False and
    // stored as true/false, so an exact match would leave the current
    // value unselected and unchecked every time.
    const int at = combo->findText(value, Qt::MatchFixedString);

    // A value not in the list -- an older file, or one QSpice wrote that
    // we have not cataloged -- selects nothing rather than silently
    // becoming the first entry. On an OPEN list it still has to be
    // SHOWN, or opening the editor would blank a value it cannot
    // represent.
    combo->setCurrentIndex(at);

    // Nothing selected shows what the cell shows -- a Multiple Choice's
    // "(select one)" -- rather than a blank box.
    if (at < 0) combo->setPlaceholderText(value);

    // Marked HERE as well as on change: setting an index that already
    // matches emits nothing, so the first value would open unchecked.
    if (QStandardItemModel *model =
            qobject_cast<QStandardItemModel *>(combo->model())) {
      for (int row = 0; row < model->rowCount(); ++row)
        model->item(row)->setData(row == at ? Qt::Checked : Qt::Unchecked,
                                  Qt::CheckStateRole);
    }

    return;
  }

  if (QLineEdit *line = qobject_cast<QLineEdit *>(editor)) line->setText(value);
}

void SymPropsDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                    const QModelIndex &index) const {
  if (SchListEdit *list = dynamic_cast<SchListEdit *>(editor)) {
    model->setData(index, list->text(), Qt::EditRole);
    return;
  }

  if (QComboBox *combo = qobject_cast<QComboBox *>(editor)) {
    model->setData(index, combo->currentText(), Qt::EditRole);
    return;
  }

  if (QLineEdit *line = qobject_cast<QLineEdit *>(editor))
    model->setData(index, line->text(), Qt::EditRole);
}

QRect SymPropsDelegate::buttonRect(const QStyleOptionViewItem &option) {
  // A square at the cell's right edge, inset by a pixel so it does not
  // touch the grid line.
  const int side = qMin(option.rect.height() - 2, 18);

  return QRect(option.rect.right() - side - 1,
               option.rect.top() + (option.rect.height() - side) / 2, side,
               side);
}

void SymPropsDelegate::paint(QPainter                   *painter,
                             const QStyleOptionViewItem &option,
                             const QModelIndex          &index) const {
  // A row under a category: its NAME starts under the category's name
  // rather than one indentation further in -- drawn over its branch
  // area, which holds nothing (Robert, 2026-11-18).
  if (index.column() == 0 && index.parent().isValid())
    if (const QTreeView *tree =
            qobject_cast<const QTreeView *>(option.widget)) {
      QStyleOptionViewItem shifted = option;
      shifted.rect.adjust(-tree->indentation(), 0, 0, 0);
      QStyledItemDelegate::paint(painter, shifted, index);
      return;
    }

  if (!index.data(kButtonRole).toBool()) {
    QStyledItemDelegate::paint(painter, option, index);
    return;
  }

  // The TEXT gets the cell minus the button, so a long value is elided
  // before it reaches the icon rather than running underneath it.
  QStyleOptionViewItem textOpt = option;
  textOpt.rect.setRight(buttonRect(option).left() - 2);

  QStyledItemDelegate::paint(painter, textOpt, index);

  const QRect at = buttonRect(option);

  const QIcon icon =
      QApplication::style()->standardIcon(QStyle::SP_FileDialogDetailedView);

  icon.paint(painter, at);
}

bool SymPropsDelegate::editorEvent(QEvent *event, QAbstractItemModel *model,
                                   const QStyleOptionViewItem &option,
                                   const QModelIndex          &index) {
  if (index.data(kButtonRole).toBool() &&
      event->type() == QEvent::MouseButtonRelease) {
    const QMouseEvent *mouse = static_cast<QMouseEvent *>(event);

    if (buttonRect(option).contains(mouse->pos())) {
      emit buttonClicked(index);
      return true; // consumed: the click opened a dialog, not an editor
    }
  }

  return QStyledItemDelegate::editorEvent(event, model, option, index);
}
