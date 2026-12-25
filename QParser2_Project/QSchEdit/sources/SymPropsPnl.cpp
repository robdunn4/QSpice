#include "SymPropsPnl.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QEvent>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QSplitter>
#include <QStyle>
#include <QStyleFactory>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <ArgUtils2.h>
#include <ItemDesc.h>
#include <ItemLib.h>
#include <ItemPin.h>
#include <ItemShort.h>
#include <ItemSym.h>
#include <ItemText.h>
#include <ItemType.h>
#include <ProgAttr.h>
#include <SchItemPin.h>
#include <SchMicro.h>
#include <SchStringDecode.h>
#include <SchTextLayout.h>

#include "DllBlock.h"
#include "SchLibFileDlg.h"
#include "SetSymFieldCmd.h"
#include "SymPropsDelegate.h"

// SchRender names used in this file.
using sch::render::SchItemPin;

Q_DECLARE_METATYPE(NodePtr)

namespace {

// Column layout.
constexpr int kColName  = 0;
constexpr int kColInvis = 1;
constexpr int kColValue = 2;

// Where each row keeps the text for the description pane.
constexpr int kHelpRole = Qt::UserRole + 1;

// The pin NODE a row stands for, on pin rows only.
constexpr int kPinRole = Qt::UserRole + 2;

// The text NODE a row stands for, on attribute rows only.
constexpr int kAttrRole = Qt::UserRole + 12;

// True on a sub-header row (addSubHeader()).
constexpr int kSubHeaderRole = Qt::UserRole + 13;

// `role` of `palette` moved `amount` (0 to 1) of the way toward its text
// color: 0.12 of white toward black is the light gray #E0E0E0.
QColor tint(const QPalette &palette, QPalette::ColorRole role, double amount) {
  const QColor from = palette.color(role);
  const QColor to   = palette.color(QPalette::Text);
  const auto   mix  = [amount](int a, int b) {
    return static_cast<int>(std::lround(a + (b - a) * amount));
  };
  return QColor(mix(from.red(), to.red()), mix(from.green(), to.green()),
                mix(from.blue(), to.blue()));
}

// What an editable row WRITES TO: the record node, and which field of
// it. Kept on the row so the commit does not have to work out from the
// row's position what it was showing.
constexpr int kNodeRole  = Qt::UserRole + 5;
constexpr int kFieldRole = Qt::UserRole + 6;

// What the cell held BEFORE the current edit -- the command needs the
// value being replaced, and by commit time the row already shows the
// new one.
constexpr int kOldValueRole = Qt::UserRole + 7;

// On a row that shows a Programmable Attribute's VALUE alone: the cell
// edits only what is between the angle brackets, and kOldValueRole holds
// the record's WHOLE text, which the commit puts the new value into.
constexpr int kProgAttrRole = Qt::UserRole + 11;

// The symbol types QSpice accepts, in its own order -- blank first,
// which means a HIERARCHICAL schematic.
//
// The tail is Windows-1252 high-byte characters, and the DLL entry
// stores the whole label, parentheses included -- in upper case, as
// QSpice's files hold it, though its own list shows "Ø(.dll)".
const QStringList kSymbolTypes = {
    QString(),
    QStringLiteral("B"),
    QStringLiteral("C"),
    QStringLiteral("D"),
    QStringLiteral("E"),
    QStringLiteral("F"),
    QStringLiteral("G"),
    QStringLiteral("H"),
    QStringLiteral("I"),
    QStringLiteral("JN"),
    QStringLiteral("JP"),
    QStringLiteral("L"),
    QStringLiteral("MN"),
    QStringLiteral("MP"),
    QStringLiteral("O"),
    QStringLiteral("QN"),
    QStringLiteral("QP"),
    QStringLiteral("R"),
    QStringLiteral("S"),
    QStringLiteral("T"),
    QStringLiteral("U"),
    QStringLiteral("V"),
    QStringLiteral("W"),
    QStringLiteral("X"),
    QStringLiteral("Y"),
    QStringLiteral("ZN"),
    QStringLiteral("ZP"),
    QStringLiteral("\u00C5"),
    QStringLiteral("\u00A5"),
    QStringLiteral("\u20AC"),
    QStringLiteral("\u00A3"),
    QStringLiteral("\u00D8(.DLL)"),
    QStringLiteral("\u00D7"),
};

// Shown capitalized, as the pane displays the value; the FILE holds
// lower case, which SetSymFieldCmd writes from the bool it stores.
const QStringList kBoolChoices = {QStringLiteral("True"),
                                  QStringLiteral("False")};

// "1st", "2nd", "3rd", "4th" ... with the teens handled: 11th, 12th and
// 13th, not 11st, 12nd, 13rd.
QString ordinal(int n) {
  const int lastTwo = n % 100;
  const int last    = n % 10;

  const char *suffix = "th";
  if (lastTwo < 11 || lastTwo > 13) {
    if (last == 1) suffix = "st";
    else if (last == 2) suffix = "nd";
    else if (last == 3) suffix = "rd";
  }

  return QStringLiteral("%1%2").arg(n).arg(QString::fromLatin1(suffix));
}

template <typename T> std::shared_ptr<T> recordOf(const NodePtr &node) {
  return (node == nullptr) ? nullptr
                           : std::static_pointer_cast<T>(node->item());
}

// The grid as QSpice's Symbol Properties pane draws it (Robert,
// 2026-11-18):
//
// - No connector lines: only a small box -- minus while expanded, plus
//   while collapsed -- on a category row. It still toggles: Qt's own
//   click handling finds the same branch area. The rows under it have
//   their names drawn from under the category's name (SymPropsDelegate).
// - ONE divider before the value column, down the whole grid, dragged
//   like a splitter: it widens or narrows the name column; the Invis.
//   column keeps its width. Not remembered between sessions.
class PaneTree : public QTreeWidget {
public:
  explicit PaneTree(QWidget *parent) : QTreeWidget(parent) {
    viewport()->setMouseTracking(true);
  }

protected:
  // Within this many pixels of the divider, the pointer grabs it.
  static constexpr int kGrab = 3;

  // Neither side narrower than this.
  static constexpr int kMinWidth = 40;

  int dividerX() const { return header()->sectionViewportPosition(kColValue); }

  bool nearDivider(const QPoint &pos) const {
    return std::abs(pos.x() - dividerX()) <= kGrab;
  }

  void mousePressEvent(QMouseEvent *event) override {
    if (event->button() == Qt::LeftButton && nearDivider(event->pos())) {
      dragging = true;
      event->accept();
      return;
    }
    QTreeWidget::mousePressEvent(event);
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (dragging) {
      const int invis = columnWidth(kColInvis);
      const int most  = viewport()->width() - invis - kMinWidth;
      const int name  = event->pos().x() - invis +
                       header()->offset(); // the scrolled-off part
      setColumnWidth(kColName,
                     std::clamp(name, kMinWidth, std::max(kMinWidth, most)));
      event->accept();
      return;
    }

    if (nearDivider(event->pos())) viewport()->setCursor(Qt::SplitHCursor);
    else viewport()->unsetCursor();
    QTreeWidget::mouseMoveEvent(event);
  }

  void mouseReleaseEvent(QMouseEvent *event) override {
    if (dragging && event->button() == Qt::LeftButton) {
      dragging = false;
      event->accept();
      return;
    }
    QTreeWidget::mouseReleaseEvent(event);
  }

  void mouseDoubleClickEvent(QMouseEvent *event) override {
    // On the divider: nothing -- not an edit of the row under it.
    if (nearDivider(event->pos())) {
      event->accept();
      return;
    }
    QTreeWidget::mouseDoubleClickEvent(event);
  }

  void drawBranches(QPainter *painter, const QRect &rect,
                    const QModelIndex &index) const override {
    if (!model()->hasChildren(index)) return;

    // In the LAST indentation step of the branch area: the row's own.
    const int    step = indentation();
    const QRect  cell(rect.right() - step + 1, rect.top(), step, rect.height());
    const int    side = std::min(9, std::min(cell.width(), cell.height()) - 2);
    const QRect  box(cell.center().x() - side / 2, cell.center().y() - side / 2,
                     side, side);
    const QColor ink = palette().color(QPalette::Text);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(palette().color(QPalette::Mid));
    painter->setBrush(palette().color(QPalette::Base));
    painter->drawRect(box);

    painter->setPen(ink);
    const int y = box.center().y();
    const int x = box.center().x();
    painter->drawLine(box.left() + 2, y, box.right() - 2, y);
    if (!isExpanded(index))
      painter->drawLine(x, box.top() + 2, x, box.bottom() - 2);
    painter->restore();
  }

  bool dragging = false;
};

} // namespace

SymPropsPnl::SymPropsPnl(QWidget *parent) : QWidget(parent) {
  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);

  // --- Grid over description pane ---
  QSplitter *splitter = new QSplitter(Qt::Vertical, this);

  grid_ = new PaneTree(splitter);
  grid_->setColumnCount(3);
  grid_->setHeaderHidden(true);
  grid_->setRootIsDecorated(true);
  grid_->setSelectionMode(QAbstractItemView::SingleSelection);
  // A click on an ALREADY-SELECTED row opens the editor, as does a
  // double-click or a keypress. The first click on a row still only
  // selects it, so choosing a row to read its help or highlight its pin
  // does not start an edit -- but changing a value then takes two
  // clicks rather than three.
  grid_->setEditTriggers(QAbstractItemView::SelectedClicked |
                         QAbstractItemView::DoubleClicked |
                         QAbstractItemView::EditKeyPressed);

  SymPropsDelegate *delegate = new SymPropsDelegate(this);

  // On EVERY column, not just the value column.
  //
  // Qt::ItemIsEditable is a flag on the ITEM, so setting it to make the
  // value editable made the whole ROW editable -- and the other columns,
  // having no delegate of ours, got Qt's default editor. The delegate
  // refuses any cell without the editable role, and only value cells
  // carry it.
  grid_->setItemDelegate(delegate);

  connect(delegate, &SymPropsDelegate::buttonClicked, this,
          &SymPropsPnl::onCellButton);

  connect(grid_, &QTreeWidget::itemChanged, this, &SymPropsPnl::onValueEdited);

  // The same +/- boxes as the symbol browser, for the same reason.
  if (QStyle *classic = QStyleFactory::create(QStringLiteral("Windows"))) {
    classic->setParent(grid_);
    grid_->setStyle(classic);
  }

  grid_->header()->setStretchLastSection(true);
  grid_->header()->setSectionResizeMode(kColName, QHeaderView::Interactive);
  grid_->header()->setSectionResizeMode(kColInvis,
                                        QHeaderView::ResizeToContents);
  grid_->setColumnWidth(kColName, 140);

  // The description pane: bordered, gray, the selected row's name in bold
  // with its explanation beneath -- the MFC grid's layout.
  QFrame *helpFrame = new QFrame(splitter);
  helpFrame_        = helpFrame;
  helpFrame->setFrameShape(QFrame::StyledPanel);
  helpFrame->setAutoFillBackground(true);
  helpFrame->setBackgroundRole(QPalette::Window);
  applyShades();

  QVBoxLayout *helpLayout = new QVBoxLayout(helpFrame);
  helpLayout->setContentsMargins(6, 4, 6, 4);

  helpName_  = new QLabel(helpFrame);
  QFont bold = helpName_->font();
  bold.setBold(true);
  helpName_->setFont(bold);

  helpText_ = new QLabel(helpFrame);
  helpText_->setWordWrap(true);
  helpText_->setAlignment(Qt::AlignTop | Qt::AlignLeft);

  helpLayout->addWidget(helpName_);
  helpLayout->addWidget(helpText_, 1);

  splitter->addWidget(grid_);
  splitter->addWidget(helpFrame);
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 0);
  splitter->setSizes({400, 70});

  layout->addWidget(splitter);

  connect(grid_, &QTreeWidget::currentItemChanged, this,
          [this](QTreeWidgetItem *current, QTreeWidgetItem *) {
            onCurrentRowChanged(current);
          });
  connect(grid_, &QTreeWidget::itemDoubleClicked, this,
          &SymPropsPnl::onRowDoubleClicked);

  // A click on the row already current changes nothing above, but should
  // point at its part again: a selected part is marked briefly each time.
  connect(grid_, &QTreeWidget::itemClicked, this,
          [this](QTreeWidgetItem *row, int) {
            emit partHighlightRequested(partOf(row));
          });

  grid_->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(grid_, &QWidget::customContextMenuRequested, this,
          &SymPropsPnl::onGridMenu);

  clearGrid();
}

void SymPropsPnl::clearGrid() {
  // Filling the grid sets cell text, which is indistinguishable from a
  // user edit at the signal level. The flag is what tells them apart.
  loading_ = true;

  // Nothing selected means nothing highlighted.
  emit partHighlightRequested(nullptr);

  grid_->clear();
  helpName_->clear();
  helpText_->clear();
  inDocument_ = false;
}

void SymPropsPnl::changeEvent(QEvent *event) {
  QWidget::changeEvent(event);
  if (event->type() == QEvent::PaletteChange ||
      event->type() == QEvent::ApplicationPaletteChange)
    applyShades();
}

void SymPropsPnl::applyShades() {
  // From the pane's own palette: The children's may not have caught up
  // yet when the change arrives, and the description pane's Window is
  // set here.
  if (helpFrame_ != nullptr && grid_ != nullptr) {
    QPalette helpPalette = helpFrame_->palette();
    helpPalette.setColor(QPalette::Window,
                         tint(palette(), QPalette::Base, 0.09));
    helpFrame_->setPalette(helpPalette);
  }
  if (grid_ == nullptr) return;

  const QBrush shade(tint(palette(), QPalette::Base, 0.12));
  const QBrush gray(tint(palette(), QPalette::Base, 0.5));
  for (QTreeWidgetItemIterator it(grid_); *it != nullptr; ++it) {
    QTreeWidgetItem *item      = *it;
    const bool       heading   = (item->parent() == nullptr);
    const bool       subHeader = item->data(kColName, kSubHeaderRole).toBool();
    if (!heading && !subHeader) continue;

    for (int col = 0; col < grid_->columnCount(); ++col)
      if (heading) item->setBackground(col, shade);
      else item->setForeground(col, gray);
  }
}

QTreeWidgetItem *SymPropsPnl::addCategory(const QString &name,
                                          const QString &help) {
  QTreeWidgetItem *item = new QTreeWidgetItem(grid_);
  item->setText(kColName, name);
  item->setData(kColName, kHelpRole, help);

  QFont bold = item->font(kColName);
  bold.setBold(true);
  item->setFont(kColName, bold);

  const QBrush shade(tint(palette(), QPalette::Base, 0.12));
  for (int col = 0; col < grid_->columnCount(); ++col)
    item->setBackground(col, shade);

  item->setFirstColumnSpanned(true);
  item->setExpanded(true);
  return item;
}

QTreeWidgetItem *SymPropsPnl::addSubHeader(QTreeWidgetItem *category,
                                           const QString   &nameCol,
                                           const QString   &invisCol,
                                           const QString   &valueCol) {
  QTreeWidgetItem *item = new QTreeWidgetItem(category);
  item->setText(kColName, nameCol);
  item->setText(kColInvis, invisCol);
  item->setText(kColValue, valueCol);

  // A caption for the rows beneath, not a property: gray, and not
  // selectable, so the description pane never has to explain it.
  item->setFlags(Qt::ItemIsEnabled);
  item->setData(kColName, kSubHeaderRole, true);
  const QBrush gray(tint(palette(), QPalette::Base, 0.5));
  for (int col = 0; col < grid_->columnCount(); ++col)
    item->setForeground(col, gray);

  return item;
}

QString SymPropsPnl::cellValue(const sch::progattr::ProgAttr &attr,
                               const QString                 &value) {
  if (attr.kind == sch::progattr::Kind::Choice && value.isEmpty())
    return tr("(select one)");
  return value;
}

void SymPropsPnl::makeEditable(QTreeWidgetItem *row, const NodePtr &node,
                               int field, const QStringList &choices,
                               bool isName) {
  if (row == nullptr || node == nullptr) return;

  row->setData(kColValue, kNodeRole, QVariant::fromValue(node));
  row->setData(kColValue, kFieldRole, field);
  row->setData(kColValue, SymPropsDelegate::kEditableRole, true);

  if (!choices.isEmpty())
    row->setData(kColValue, SymPropsDelegate::kChoicesRole, choices);

  // NAMES take no spaces: a net name, a pin's net, a reference
  // designator. Descriptions and ordinary attributes do.
  if (isName) row->setData(kColValue, SymPropsDelegate::kNameRole, true);

  row->setData(kColValue, kOldValueRole, row->text(kColValue));
  row->setFlags(row->flags() | Qt::ItemIsEditable);
}

QTreeWidgetItem *SymPropsPnl::addRow(QTreeWidgetItem *category,
                                     const QString &name, bool invisible,
                                     const QString &value, const QString &help,
                                     bool showInvis) {
  QTreeWidgetItem *item = new QTreeWidgetItem(category);
  item->setText(kColName, name);
  item->setText(kColValue, value);
  item->setData(kColName, kHelpRole, help);

  if (showInvis && invisible)
    item->setText(kColInvis, QStringLiteral("\u2714"));
  item->setTextAlignment(kColInvis, Qt::AlignCenter);

  return item;
}

void SymPropsPnl::selectPart(const NodePtr &partNode) {
  if (partNode == nullptr) return;

  for (QTreeWidgetItemIterator it(grid_); *it != nullptr; ++it) {
    if (partOf(*it) != partNode) continue;

    grid_->setCurrentItem(*it);
    grid_->scrollToItem(*it);
    return;
  }
}

void SymPropsPnl::onCurrentRowChanged(QTreeWidgetItem *current) {
  if (current == nullptr) {
    helpName_->clear();
    helpText_->clear();
    return;
  }

  // The row's own label as the heading, as QSpice does -- the category
  // name for a category, "Name:" or "1st attribute" for an attribute,
  // the numbered pin for a pin. Rows with nothing more to say leave the
  // body empty rather than restating the heading.
  helpName_->setText(current->text(kColName).trimmed());
  helpText_->setText(current->data(kColName, kHelpRole).toString());

  // Point the schematic at the same pin or attribute. Any other row
  // sends null, which clears whatever was highlighted.
  emit partHighlightRequested(partOf(current));
}

QStringList SymPropsPnl::symbolTypes() { return kSymbolTypes; }

void SymPropsPnl::leaveEvent(QEvent *event) {
  QWidget::leaveEvent(event);
  emit pointerLeft();
}

NodePtr SymPropsPnl::partOf(const QTreeWidgetItem *row) {
  if (row == nullptr) return nullptr;

  QVariant part = row->data(kColName, kPinRole);
  if (!part.isValid()) part = row->data(kColName, kAttrRole);
  return part.isValid() ? part.value<NodePtr>() : nullptr;
}

void SymPropsPnl::onRowDoubleClicked(QTreeWidgetItem *row, int column) {
  // The NAME only: a double-click on the value is an edit.
  if (column != kColName) return;

  const NodePtr part = partOf(row);
  if (part != nullptr) emit partChosen(part, QApplication::keyboardModifiers());
}

void SymPropsPnl::onCellButton(const QModelIndex &index) {
  QTreeWidgetItem *row = grid_->itemFromIndex(index);
  if (row == nullptr) return;

  // EVERYTHING the commit needs is taken BEFORE the dialog opens.
  //
  // The dialog is modal and runs a nested event loop, during which the
  // grid can be rebuilt -- a selection change or an undo-stack signal is
  // enough -- and a rebuild deletes every row. Holding the row pointer
  // across the dialog and writing to it afterwards is a use-after-free,
  // which is exactly what it did.
  const QVariant nodeVar = row->data(kColValue, kNodeRole);
  if (!nodeVar.isValid()) return;

  const NodePtr node   = nodeVar.value<NodePtr>();
  const int     field  = row->data(kColValue, kFieldRole).toInt();
  const QString before = row->data(kColValue, kOldValueRole).toString();

  if (node == nullptr) return;

  QString after;
  if (!SchLibFileDlg::edit(this, before, schematicDir_, after, relativeLinks_))
    return;

  if (after == before) return;

  // The row is NOT touched here. Pushing the change rebuilds the grid
  // through the ordinary refresh, which shows the new value -- and the
  // row that would have been updated may no longer exist.
  emit fieldEdited(node, field, before, after);
}

void SymPropsPnl::onGridMenu(const QPoint &pos) {
  if (!inDocument_) return;

  QTreeWidgetItem *row    = grid_->itemAt(pos);
  const int        column = grid_->columnAt(pos.x());
  if (row == nullptr || (column != kColName && column != kColInvis)) return;

  const QVariant attr = row->data(kColName, kAttrRole);
  if (!attr.isValid()) return;

  const NodePtr     node = attr.value<NodePtr>();
  const ItemTextPtr rec  = recordOf<ItemText>(node);
  if (rec == nullptr) return;

  grid_->setCurrentItem(row);

  // Taken BEFORE the menu runs: its event loop can rebuild the grid.
  const bool comment = rec->textFlags.isComment();
  const bool hidden  = rec->textFlags.isHidden();

  QMenu    menu(this);
  QAction *commentAct = menu.addAction(tr("Comment"));
  commentAct->setCheckable(true);
  commentAct->setChecked(comment);

  // The hidden BIT alone: an attribute hidden by its alignment stays
  // hidden either way (Robert, 2026-11-17).
  QAction *visibleAct = menu.addAction(tr("Visible"));
  visibleAct->setCheckable(true);
  visibleAct->setChecked(!hidden);

  const QString yes = QStringLiteral("true");
  const QString no  = QStringLiteral("false");

  QAction *chosen = menu.exec(grid_->viewport()->mapToGlobal(pos));
  if (chosen == commentAct)
    emit fieldEdited(node, static_cast<int>(SetSymFieldCmd::Field::TextComment),
                     comment ? yes : no, comment ? no : yes);
  else if (chosen == visibleAct)
    emit fieldEdited(node, static_cast<int>(SetSymFieldCmd::Field::TextHidden),
                     hidden ? yes : no, hidden ? no : yes);
}

void SymPropsPnl::onValueEdited(QTreeWidgetItem *row, int column) {
  if (row == nullptr || column != kColValue || loading_) return;

  // The dialog path already emitted and already updated the stored
  // value, so the setText() it did lands here with nothing left to
  // report -- before == after, and the guard below returns.

  const QVariant nodeVar = row->data(kColValue, kNodeRole);
  if (!nodeVar.isValid()) return;

  const NodePtr node = nodeVar.value<NodePtr>();
  if (node == nullptr) return;

  const QString before = row->data(kColValue, kOldValueRole).toString();
  QString       after  = row->text(kColValue);

  // An attribute other than the name: each u standing for micro becomes
  // the micro sign, as QSpice does on commit (SchMicro.h) -- shown in the
  // cell too.
  const bool textField = row->data(kColValue, kFieldRole).toInt() ==
                         static_cast<int>(SetSymFieldCmd::Field::TextContent);
  if (textField && sch::core::convertsMicroOnCommit(node)) {
    const QString micro = sch::core::withMicroSigns(after);
    if (micro != after) {
      after    = micro;
      loading_ = true;
      row->setText(kColValue, after);
      loading_ = false;
    }
  }

  // A Programmable Attribute's cell holds only its value; the record
  // keeps its name and description, and only the value changes -- taken
  // by the kind's own rules first, as QSpice takes it: an Integer's is
  // trimmed, cut to its leading whole number and clamped to its range.
  // When that changes what was typed, a beep says so, and the cell shows
  // what is actually stored.
  if (row->data(kColValue, kProgAttrRole).toBool()) {
    bool          adjusted = false;
    const QString value =
        sch::progattr::parse(before).acceptValue(after, &adjusted);

    if (adjusted) QApplication::beep();

    // A Choice with nothing selected shows the prompt, not an empty cell
    // -- dismissing its list without picking leaves it at that.
    const sch::progattr::ProgAttr attr  = sch::progattr::parse(before);
    const QString                 shown = cellValue(attr, value);

    if (shown != after) {
      // Ours, not the user's: no second commit from this write.
      loading_ = true;
      row->setText(kColValue, shown);
      loading_ = false;
    }

    after = sch::progattr::withValue(before, value);
  }

  if (after == before) return;

  // Remembered for the NEXT edit of this row, since the row now shows
  // the new value and the command has to know what it replaced.
  row->setData(kColValue, kOldValueRole, after);

  emit fieldEdited(node, row->data(kColValue, kFieldRole).toInt(), before,
                   after);
}

void SymPropsPnl::showComponent(const NodePtr &component,
                                QGraphicsItem *compItem) {
  clearGrid();

  if (component == nullptr || component->getEnumID() != QPI::COMP) {
    loading_ = false;
    return;
  }

  const NodePtr symNode = component->findFirstOf(QPI::SYM);
  if (symNode == nullptr) {
    loading_ = false;
    return;
  }

  showSymbolGrid(symNode, false, DllBlock::isDllBlock(component), compItem);
}

void SymPropsPnl::showSymbol(const NodePtr &symNode) {
  clearGrid();

  if (symNode == nullptr || symNode->getEnumID() != QPI::SYM) {
    loading_ = false;
    return;
  }

  // A DLL symbol's pins are ports, as a DLL block's are.
  showSymbolGrid(symNode, true, DllBlock::isDllSymbol(symNode), nullptr);
}

void SymPropsPnl::showSymbolGrid(const NodePtr &symNode, bool inDocument,
                                 bool dllBlock, QGraphicsItem *compItem) {
  inDocument_ = inDocument;

  // A record the symbol lacks is edited through the SYMBOL node in a
  // symbol document -- SetSymFieldCmd adds it -- and not at all on a
  // placed component, whose symbol is left as its library made it.
  const auto target = [&symNode, inDocument](const NodePtr &record) {
    return (record != nullptr || !inDocument) ? record : symNode;
  };

  // --- Basics ---
  QTreeWidgetItem *basics = addCategory(tr("Basics"), QString());

  // From the «type:» record, NOT the «symbol» line. The symbol line
  // carries the symbol's NAME -- "AnalogLatch" -- while its SPICE type
  // is a separate record inside it. They coincide for stock parts like
  // a resistor, whose name and type are both "R", which is how reading
  // the wrong one went unnoticed until a symbol whose name differs.
  const NodePtr     typeNode = symNode->findFirstOf(QPI::TYPE);
  const ItemTypePtr type     = recordOf<ItemType>(typeNode);
  QTreeWidgetItem  *typeRow  = addRow(
      basics, tr("Symbol Type"), false,
      (type != nullptr) ? sch::core::decodeQSpiceString(type->text.getValue())
                          : QString(),
      tr("Determines if the symbol netlists as a subcircuit, "
             "hierarchical block, or a specific SPICE device."),
      false);

  makeEditable(typeRow, target(typeNode),
               static_cast<int>(SetSymFieldCmd::Field::Type), kSymbolTypes);

  // The type list is what QSpice offers, not a limit: a value outside it
  // can be typed, and then no entry is ticked.
  typeRow->setData(kColValue, SymPropsDelegate::kOpenListRole, true);

  const NodePtr     descNode = symNode->findFirstOf(QPI::DESC);
  const ItemDescPtr desc     = recordOf<ItemDesc>(descNode);
  QTreeWidgetItem  *descRow  = addRow(
      basics, tr("Description"), false,
      (desc != nullptr) ? sch::core::decodeQSpiceString(desc->text.getValue())
                          : QString(),
      tr("Optional description in the interest of documenting the "
             "symbol."),
      false);

  makeEditable(descRow, target(descNode),
               static_cast<int>(SetSymFieldCmd::Field::Description));

  // Absent means false: the record appears only when it says something.
  const NodePtr      shortedNode = symNode->findFirstOf(QPI::SHORTED);
  const ItemShortPtr shorted     = recordOf<ItemShort>(shortedNode);
  const bool         allowShorted =
      (shorted != nullptr) && shorted->bShorted.getValue();
  QTreeWidgetItem *shortedRow = addRow(
      basics, tr("Allow Shorted Pins"), false,
      allowShorted ? tr("True") : tr("False"),
      tr("Direct wire connections between pins will not be removed."), false);

  makeEditable(shortedRow, target(shortedNode),
               static_cast<int>(SetSymFieldCmd::Field::ShortedPins),
               kBoolChoices);

  QString       rawLib;
  const NodePtr libNode = symNode->findFirstOf(QPI::LIB);

  if (const ItemLibPtr lib = recordOf<ItemLib>(libNode))
    rawLib = sch::core::decodeQSpiceString(lib->libText.getValue());

  // Embedded text is a whole subcircuit on one line -- unreadable in a
  // cell, and misleading if truncated -- so the cell says WHAT it is and
  // the button opens it. A file name is shown as itself.
  const bool       embedded = SchLibFileDlg::isEmbedded(rawLib);
  const QString    libFile  = embedded ? tr("[Embedded]") : rawLib;
  QTreeWidgetItem *libRow =
      addRow(basics, tr("Library File"), false, libFile,
             // QSpice's own wording, with its "libary" typo corrected.
             tr("Specifies the name of a library file to include when this "
                "symbol is instanced on a schematic."),
             false);

  // The SYMBOL node, not the record: the record is optional, and a
  // symbol without one (any stock R, C, L) must still be able to gain
  // one -- see SetSymFieldCmd::applyLibFile(). Passing the absent record
  // left the row unlinked, so its button silently did nothing.
  makeEditable(libRow, symNode,
               static_cast<int>(SetSymFieldCmd::Field::LibraryFile));

  // Edited through its OWN dialog, reached by the button in the cell --
  // see SchLibFileDlg.
  libRow->setData(kColValue, SymPropsDelegate::kButtonRole, true);

  // The value the commit compares against is the RAW string, not what
  // the cell displays: makeEditable() takes it from the cell, and for
  // embedded text that would be the words "[Embedded]".
  libRow->setData(kColValue, kOldValueRole, rawLib);

  // EMBEDDED text is not editable in place. The cell shows a stand-in,
  // so committing an in-place edit would replace the subcircuit with
  // the word "[Embedded]" -- the trap the old stand-in had, which is
  // why the button exists.
  if (embedded) {
    libRow->setData(kColValue, SymPropsDelegate::kEditableRole, false);
    libRow->setFlags(libRow->flags() & ~Qt::ItemIsEditable);
  }

  // --- String Attributes ---
  //
  // In RECORD ORDER, which is what the labels mean: record 0 is the
  // instance name, record 1 the "1st attribute", and so on. That is the
  // same positional identity the rest of the code relies on for the
  // reference designator.
  QTreeWidgetItem *attrs = addCategory(tr("String Attributes"), QString());

  addSubHeader(attrs, tr("Text Order"), tr("Invis."), tr("Content"));

  // A DLL's or a hierarchical schematic's (blank type) second text is a
  // FILE NAME, not an attribute (Robert). By the type alone: a LOOKUP
  // symbol, say, gives its texts other meanings.
  const ItemTypePtr typeRec =
      recordOf<ItemType>(symNode->findFirstOf(QPI::TYPE));
  const QString typeText =
      (typeRec != nullptr)
          ? sch::core::decodeQSpiceString(typeRec->text.getValue()).trimmed()
          : QString();
  const bool namesFile = dllBlock || typeText.isEmpty();

  int textIndex = 0;
  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;

    const ItemTextPtr text = recordOf<ItemText>(child);
    if (text == nullptr) continue;

    // The same rule the renderer uses to decide whether to draw it: the
    // record's own hidden bit -- the only thing that hides a text, as
    // QSpice's Invis. column shows it. Shown here from the record, so
    // the pane and the drawing cannot disagree about what is visible.
    const bool hidden = text->textFlags.isHidden();

    const QString content =
        sch::core::decodeQSpiceString(text->text.getValue());

    // An attribute written as a Programmable Attribute, with View > Raw
    // Attributes off, shows as QSpice shows it: the row is named by the
    // attribute's NAME, the cell holds only its VALUE, and the
    // description pane shows the name over its DESCRIPTION. With Raw
    // Attributes on it is an ordinary attribute, its text as stored.
    // Never the instance name, record 0.
    const sch::progattr::ProgAttr attr =
        (textIndex > 0 && !sch::render::SchRawText::enabled)
            ? sch::progattr::parse(content)
            : sch::progattr::ProgAttr();

    QTreeWidgetItem *row = nullptr;

    if (textIndex == 0)
      row = addRow(attrs, tr("    Name:"), hidden, content, QString(), true);
    else if (textIndex == 1 && namesFile)
      row = addRow(attrs, tr("    File Name:"), hidden, content,
                   dllBlock ? tr("The DLL this block runs, without its "
                                 "extension.")
                            : tr("The schematic this block stands for."),
                   true);
    else if (attr.isProgrammable())
      row = addRow(attrs, attr.name, hidden, cellValue(attr, attr.value),
                   attr.helpText(), true);
    else
      row = addRow(attrs, tr("%1 attribute").arg(ordinal(textIndex)), hidden,
                   content, QString(), true);

    // The schematic's text for this record: highlighted while the row is
    // selected, selected when its name is double-clicked.
    row->setData(kColName, kAttrRole, QVariant::fromValue(child));

    // Record 0 is the REFERENCE DESIGNATOR, which takes no spaces. The
    // attributes after it are ordinary text.
    // A Choice is a CLOSED drop-down of its items: picking is the only
    // way to change it.
    makeEditable(
        row, child, static_cast<int>(SetSymFieldCmd::Field::TextContent),
        attr.kind == sch::progattr::Kind::Choice ? attr.choices : QStringList(),
        /*isName=*/textIndex == 0);

    // The commit puts the edited value into the record's whole text, so
    // that is what it must start from -- not the cell's value alone.
    if (attr.isProgrammable()) {
      row->setData(kColValue, kProgAttrRole, true);
      row->setData(kColValue, kOldValueRole, content);
    }

    ++textIndex;
  }

  // --- Pin Nets ---
  QTreeWidgetItem *pins = addCategory(tr("Pin Nets"), QString());

  addSubHeader(pins, tr("Pin Name"), tr("Invis."), tr("Net"));

  // A DLL block's ports show their direction, as QSpice's pane does:
  // [0 "name" (I)] -- I, O, or C for DLL's GND; a red circled "!" while
  // not complete.

  int pinIndex = 0;
  int unsetCount = 0;
  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::PIN) continue;

    const ItemPinPtr pin = recordOf<ItemPin>(child);
    if (pin == nullptr) continue;

    const QString label =
        sch::core::decodeQSpiceString(pin->pinLabel.getValue());
    const QString net = sch::core::decodeQSpiceString(pin->netName.getValue());

    // What the row SHOWS: the record's own net when it has one, else
    // the net actually wired to the pin. Connecting a wire deliberately
    // leaves the record alone, so a connected pin's row was blank --
    // the pane knew the pin was connected (its marker vanishes) but had
    // nothing to name.
    QString shownNet = net;

    if (shownNet.trimmed().isEmpty() && compItem != nullptr) {
      for (QGraphicsItem *pinItem : compItem->childItems()) {
        const SchItemPin *asPin = dynamic_cast<const SchItemPin *>(pinItem);
        if (asPin == nullptr || asPin->node() != child) continue;

        shownNet = asPin->connectedNetName();
        break;
      }
    }

    // INFERRED: pins have no visibility bit of their own -- ArgPinInfo
    // carries only port and data types -- so a pin tied to a net inside
    // the symbol is taken to be the invisible one. That is the rule the
    // renderer uses to hide such pins, and it matches QSpice's display
    // for the one sample seen.
    const bool hidden = !net.trimmed().isEmpty();

    QString rowName = QStringLiteral("  %1 \"%2\"").arg(pinIndex).arg(label);
    // A DLL port's type, "???" for each part not set, and what to do about
    // it (Robert, 2026-12-14).
    const QString problem =
        dllBlock ? SchItemPin::portProblem(pin->pinInfo.getValue()) : QString();
    const bool unset = !problem.isEmpty();
    if (dllBlock)
      rowName += QStringLiteral(" (%1)").arg(DllBlock::portCode(*pin));

    QString help = tr("Pin order: %1").arg(pinIndex);
    if (unset)
      help += tr("\n\nPort type not set: %1.  Choose Input or OutPut and a "
                 "data type from the pin's right-click menu.")
                  .arg(problem);

    QTreeWidgetItem *row = addRow(pins, rowName, hidden, shownNet, help, true);
    if (unset) {
      ++unsetCount;
      row->setToolTip(kColName, help);
    }

    row->setData(kColName, kPinRole, QVariant::fromValue(child));

    makeEditable(row, child, static_cast<int>(SetSymFieldCmd::Field::PinNet),
                 QStringList(), /*isName=*/true);

    // The row may be showing a CONNECTED name that the record does not
    // contain. Editing writes the record, so the value being replaced is
    // the record's -- not what is on screen -- or committing an
    // untouched row would write the connected name into the symbol and
    // make it an internal connection.
    row->setData(kColValue, kOldValueRole, net);

    ++pinIndex;
  }

  // Spelled out: "%n port(s)" needs a translation file to become "3
  // ports", and QSchEdit has none.
  if (unsetCount == 1) pins->setText(kColName, tr("Pin Nets (1 port not set)"));
  else if (unsetCount > 1)
    pins->setText(kColName, tr("Pin Nets (%1 ports not set)").arg(unsetCount));

  loading_ = false;
}
