#pragma once

#include <QStringList>
#include <QStyledItemDelegate>

class QPainter;

// The editors for the Symbol Properties value column.
//
// Which editor a row gets is decided by the row itself, through a role
// it carries: a closed list becomes a combo box, everything else a line
// edit. A QLineEdit cannot hold a newline, which is the whole of the
// "single line of text" rule for descriptions and attributes.
class SymPropsDelegate : public QStyledItemDelegate {
  Q_OBJECT

public:
  // Set on a row to give it a drop-down of exactly these values.
  static constexpr int kChoicesRole = Qt::UserRole + 3;

  // Set on a row to mark it editable at all.
  static constexpr int kEditableRole = Qt::UserRole + 4;

  // Set on a row whose value is a NAME: no spaces allowed.
  static constexpr int kNameRole = Qt::UserRole + 8;

  // Set on a row that opens its own editor from a button in the cell --
  // the Library File row, whose value is a whole subcircuit crammed
  // into one line.
  static constexpr int kButtonRole = Qt::UserRole + 9;

  // Set on a drop-down row whose list is a suggestion rather than a
  // constraint: the user may type a value that is not in it.
  static constexpr int kOpenListRole = Qt::UserRole + 10;

  explicit SymPropsDelegate(QObject *parent = nullptr)
      : QStyledItemDelegate(parent) {}

  QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                        const QModelIndex &index) const override;

  void setEditorData(QWidget *editor, const QModelIndex &index) const override;

  void setModelData(QWidget *editor, QAbstractItemModel *model,
                    const QModelIndex &index) const override;

  // Draws the row's value and, on a button row, a document icon at the
  // cell's right edge. A row under a category has its name drawn from
  // under the category's name, over the empty branch area.
  void paint(QPainter *painter, const QStyleOptionViewItem &option,
             const QModelIndex &index) const override;

  // Catches a click on that icon.
  bool editorEvent(QEvent *event, QAbstractItemModel *model,
                   const QStyleOptionViewItem &option,
                   const QModelIndex          &index) override;

  // Where the icon sits within a cell -- shared by the painting and the
  // hit test, so the two cannot disagree about what was clicked.
  static QRect buttonRect(const QStyleOptionViewItem &option);

signals:
  // The user asked to open the big editor for this row.
  void buttonClicked(const QModelIndex &index);
};
