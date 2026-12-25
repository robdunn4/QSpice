#include "BomWin.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsScene>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QIcon>
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>
#include <QTreeView>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
#include <algorithm>
#include <optional>

#include <ItemLib.h>
#include <ItemSym.h>
#include <ItemText.h>
#include <ItemType.h>
#include <ItemTypes.h>
#include <LogDetail.h>
#include <SchHierBlock.h>
#include <SchItemComp.h>
#include <SchMicro.h>
#include <SchStringDecode.h>

#include "DlgHelp.h"
#include "DllBlock.h"
#include "SchLibFileDlg.h"
#include "SchView.h"
#include "SetSymFieldCmd.h"
#include "StdValueDlg.h"
#include "Version.h"

using sch::render::SchItemComp;

namespace {

// Where a model line keeps its place: the line (an index into `rows`), and
// for a part's line under a group, the part (an index into `parts`; -1 on
// a line of its own).
constexpr int kRowRole  = Qt::UserRole + 1;
constexpr int kPartRole = Qt::UserRole + 2;

// "R2" before "R10": runs of digits compare as numbers, the rest without
// regard to case.
int naturalCompare(const QString &a, const QString &b) {
  qsizetype i = 0;
  qsizetype j = 0;
  while (i < a.size() && j < b.size()) {
    const bool aDigit = a.at(i).isDigit();
    const bool bDigit = b.at(j).isDigit();

    if (aDigit && bDigit) {
      qsizetype iEnd = i;
      qsizetype jEnd = j;
      while (iEnd < a.size() && a.at(iEnd).isDigit()) ++iEnd;
      while (jEnd < b.size() && b.at(jEnd).isDigit()) ++jEnd;

      // Leading zeros aside, a longer run is a larger number.
      QStringView aRun = QStringView(a).mid(i, iEnd - i);
      QStringView bRun = QStringView(b).mid(j, jEnd - j);
      while (aRun.size() > 1 && aRun.front() == QLatin1Char('0'))
        aRun = aRun.mid(1);
      while (bRun.size() > 1 && bRun.front() == QLatin1Char('0'))
        bRun = bRun.mid(1);
      if (aRun.size() != bRun.size()) return aRun.size() < bRun.size() ? -1 : 1;
      const int cmp = aRun.compare(bRun);
      if (cmp != 0) return cmp;

      i = iEnd;
      j = jEnd;
      continue;
    }

    const int cmp = QString::compare(a.at(i), b.at(j), Qt::CaseInsensitive);
    if (cmp != 0) return cmp;
    ++i;
    ++j;
  }

  if (i < a.size()) return 1;
  if (j < b.size()) return -1;
  return 0;
}

// A CSV field, quoted when it must be.
QString csvField(const QString &text) {
  if (!text.contains(QLatin1Char(',')) && !text.contains(QLatin1Char('"')) &&
      !text.contains(QLatin1Char('\n')) && !text.contains(QLatin1Char('\r')))
    return text;

  QString quoted = text;
  quoted.replace(QLatin1Char('"'), QStringLiteral("\"\""));
  return QLatin1Char('"') + quoted + QLatin1Char('"');
}

// A clear button's icon: a gray disc with a white "x" in it, at the sizes
// a line edit may ask for.
QIcon clearIcon(const QColor &disc) {
  QIcon icon;
  for (const int size : {16, 20, 24, 32, 48}) {
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(disc);
    const qreal margin = size / 8.0;
    painter.drawEllipse(
        QRectF(margin, margin, size - 2 * margin, size - 2 * margin));

    QPen pen(Qt::white);
    pen.setWidthF(size / 10.0);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    const qreal   arm = size * 0.17;
    const QPointF mid(size / 2.0, size / 2.0);
    painter.drawLine(mid + QPointF(-arm, -arm), mid + QPointF(arm, arm));
    painter.drawLine(mid + QPointF(-arm, arm), mid + QPointF(arm, -arm));
    painter.end();

    icon.addPixmap(pixmap);
  }
  return icon;
}

bool writeFile(const QString &path, const QByteArray &bytes, QString &error) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    error = file.errorString();
    return false;
  }
  if (file.write(bytes) != bytes.size()) {
    error = file.errorString();
    return false;
  }
  return true;
}

} // namespace

// ---------------------------------------------------------------------------
// A pending edit, on the BOM's own undo stack: parts' Values set to one
// text. Undone, each part's pending edit is what it was.
// ---------------------------------------------------------------------------

class BomPendingCmd : public QUndoCommand {
public:
  BomPendingCmd(BomWin *bomIn, const QList<NodePtr> &nodesIn,
                const QString &valueIn, const QString &text)
      : QUndoCommand(text), bom(bomIn), nodes(nodesIn), value(valueIn) {
    for (const NodePtr &node : nodes) {
      const QHash<const TreeNode *, QString>::const_iterator it =
          bom->pending.constFind(node.get());
      if (it == bom->pending.constEnd()) before.append(std::nullopt);
      else before.append(it.value());
    }
  }

  void redo() override {
    for (const NodePtr &node : nodes) bom->pending.insert(node.get(), value);
    bom->updtCells();
  }

  void undo() override {
    for (qsizetype i = 0; i < nodes.size(); ++i)
      if (before.at(i).has_value())
        bom->pending.insert(nodes.at(i).get(), *before.at(i));
      else bom->pending.remove(nodes.at(i).get());
    bom->updtCells();
  }

protected:
  BomWin                       *bom = nullptr;
  QList<NodePtr>                nodes; // kept: their keys stay valid
  QString                       value;
  QList<std::optional<QString>> before;
};

// ---------------------------------------------------------------------------
// The table: a QTreeView, so a group's parts can be shown below it. Its
// first column holds only a group's triangle -- drawn here, black, right
// when closed and down when open; a click anywhere in that column opens or
// closes it. Ctrl+C and Ctrl+V go to the BOM.
// ---------------------------------------------------------------------------

class BomTree : public QTreeView {
public:
  explicit BomTree(QWidget *parent) : QTreeView(parent) {}

  std::function<void()> onCopy;
  std::function<void()> onPaste;

protected:
  void drawBranches(QPainter *painter, const QRect &rect,
                    const QModelIndex &index) const override {
    // Nothing for a line with no parts below it: no triangle, no lines.
    const QModelIndex first = index.sibling(index.row(), 0);
    if (!model()->hasChildren(first)) return;

    const int    size = std::min(indentation(), rect.height()) * 2 / 3;
    const QPoint mid(rect.right() - indentation() / 2, rect.center().y());

    QPainterPath path;
    if (isExpanded(first)) {
      path.moveTo(mid.x() - size / 2, mid.y() - size / 4);
      path.lineTo(mid.x() + size / 2, mid.y() - size / 4);
      path.lineTo(mid.x(), mid.y() + size / 4 + 1);
    } else {
      path.moveTo(mid.x() - size / 4, mid.y() - size / 2);
      path.lineTo(mid.x() + size / 4 + 1, mid.y());
      path.lineTo(mid.x() - size / 4, mid.y() + size / 2);
    }
    path.closeSubpath();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillPath(path, palette().color(QPalette::Text));
    painter->restore();
  }

  void mousePressEvent(QMouseEvent *event) override {
    const QModelIndex index = indexAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && index.isValid() &&
        index.column() == 0) {
      const QModelIndex first = index.sibling(index.row(), 0);
      if (model()->hasChildren(first)) setExpanded(first, !isExpanded(first));
      return;
    }
    QTreeView::mousePressEvent(event);
  }

  void keyPressEvent(QKeyEvent *event) override {
    if (event->matches(QKeySequence::Copy) && onCopy) {
      onCopy();
      return;
    }
    if (event->matches(QKeySequence::Paste) && onPaste) {
      onPaste();
      return;
    }
    QTreeView::keyPressEvent(event);
  }
};

// ---------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------

BomWin::BomWin(const Hooks &hooksIn) : QWidget(nullptr), hooks(hooksIn) {
  setWindowTitle(tr("BOM[*]"));
  pendingUndo = new QUndoStack(this);
  buildUi();
  resize(900, 520);
}

void BomWin::buildUi() {
  QVBoxLayout *layout = new QVBoxLayout(this);

  // Filter, its settings, and Group by: above the table.
  QGridLayout *grid = new QGridLayout();
  buildFilterBar(grid);
  layout->addLayout(grid);

  groupBox = new QCheckBox(tr("&Group identical parts"), this);
  groupBox->setToolTip(tr("One line per kind of part -- Type, Symbol, Value, "
                          "Other Attributes, Library, DNS and Jumper alike -- "
                          "with its parts below it"));
  connect(groupBox, &QCheckBox::toggled, this, [this](bool on) {
    grouped = on;
    rows.clear(); // rebuilt from scratch, sorted afresh
    rebuildRows(parts);
    fillModel();
    tree->resizeColumnToContents(ColRef); // a group's RefIDs are longer
  });
  // The two switches for what the table shows, under the filter.
  QHBoxLayout *viewRow = new QHBoxLayout();
  viewRow->addWidget(groupBox);
  viewRow->addSpacing(16);
  viewRow->addWidget(onlyPendingBox);
  viewRow->addStretch(1);
  layout->addLayout(viewRow);

  model = new QStandardItemModel(0, ColCount, this);
  for (int col = 0; col < ColCount; ++col)
    model->setHeaderData(col, Qt::Horizontal, headerText(col));

  tree = new BomTree(this);
  tree->setModel(model);
  tree->setSelectionBehavior(QAbstractItemView::SelectItems);
  tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
  tree->setEditTriggers(QAbstractItemView::DoubleClicked |
                        QAbstractItemView::EditKeyPressed |
                        QAbstractItemView::AnyKeyPressed);
  tree->setExpandsOnDoubleClick(false);
  tree->setItemsExpandable(true);
  tree->setUniformRowHeights(true);
  tree->setAlternatingRowColors(true);
  tree->setWordWrap(false);
  tree->setIndentation(16);
  tree->setRootIsDecorated(false);
  tree->onCopy  = [this]() { copyCell(); };
  tree->onPaste = [this]() { pasteCells(); };

  // The classic Windows style, as the Symbol & IP Browser and Symbol
  // Properties have: no fill under the pointer, and selected cells in
  // white on blue -- the application's Windows 11 style draws them black
  // on blue. Parented to the table: setStyle() does not take ownership.
  if (QStyle *classic = QStyleFactory::create(QStringLiteral("Windows"))) {
    classic->setParent(tree);
    tree->setStyle(classic);
  }

  QHeaderView *header = tree->header();
  header->setSectionsMovable(true);
  header->setSectionsClickable(true);
  header->setSortIndicatorShown(true);
  header->setSortIndicator(-1, Qt::AscendingOrder);
  header->setStretchLastSection(true);
  header->setSectionResizeMode(ColArrow, QHeaderView::Fixed);
  header->resizeSection(ColArrow, tree->indentation() * 2 + 4);
  applyColumnVisibility();

  connect(header, &QHeaderView::sectionClicked, this, [this](int col) {
    if (col == ColArrow) return;
    sortBy(col);
  });

  // The arrow column stays first.
  connect(header, &QHeaderView::sectionMoved, this, [this, header]() {
    if (header->visualIndex(ColArrow) == 0) return;
    const QSignalBlocker block(header);
    header->moveSection(header->visualIndex(ColArrow), 0);
  });

  buildHeaderMenu();
  buildTreeMenu();

  // Cells are selected in one column at a time: one in another column,
  // added with Ctrl or Shift, starts the selection over there.
  connect(tree->selectionModel(), &QItemSelectionModel::selectionChanged, this,
          [this]() {
            const QModelIndex current = tree->currentIndex();
            if (!current.isValid()) return;

            const QModelIndexList selected =
                tree->selectionModel()->selectedIndexes();
            QItemSelection keep;
            bool           other = false;
            for (const QModelIndex &index : selected) {
              if (index.column() != current.column()) {
                other = true;
                continue;
              }
              keep.select(index, index);
            }
            if (!other) return;

            const QSignalBlocker block(tree->selectionModel());
            tree->selectionModel()->select(keep,
                                           QItemSelectionModel::ClearAndSelect);
            tree->viewport()->update();
          });

  connect(tree, &QAbstractItemView::doubleClicked, this,
          [this](const QModelIndex &index) {
            if (index.column() == ColRef) crossProbe(index);
          });
  connect(model, &QStandardItemModel::itemChanged, this,
          [this](QStandardItem *item) {
            if (filling) return;
            onCellEdited(item);
          });

  layout->addWidget(tree, 1);

  statusLbl = new QLabel(this);
  layout->addWidget(statusLbl);

  QHBoxLayout *buttons = new QHBoxLayout();
  buildButtons(buttons);
  layout->addLayout(buttons);

  // Keys: the switch to the schematic (Interactive BOM's own keys), Undo
  // and Redo of the pending edits, Ctrl+F to the filter.
  switchAct = new QAction(this);
  switchAct->setShortcutContext(Qt::WindowShortcut);
  addAction(switchAct);
  connect(switchAct, &QAction::triggered, this, [this]() {
    if (hooks.showOwner) hooks.showOwner();
  });
  if (hooks.switchAct != nullptr)
    connect(hooks.switchAct, &QAction::changed, this, &BomWin::updtSwitchKeys);

  QAction *undoAct = new QAction(this);
  undoAct->setShortcuts(QKeySequence::Undo);
  QAction *redoAct = new QAction(this);
  redoAct->setShortcuts(QKeySequence::Redo);
  for (QAction *act : {undoAct, redoAct}) {
    act->setShortcutContext(Qt::WindowShortcut);
    addAction(act);
  }
  connect(undoAct, &QAction::triggered, pendingUndo, &QUndoStack::undo);
  connect(redoAct, &QAction::triggered, pendingUndo, &QUndoStack::redo);

  QShortcut *filterKey = new QShortcut(QKeySequence::Find, this);
  connect(filterKey, &QShortcut::activated, this, [this]() {
    filterEdit->setFocus();
    filterEdit->selectAll();
  });

  updtSwitchKeys();
  updtStatus();
}

void BomWin::buildFilterBar(QGridLayout *grid) {
  filterEdit = new QLineEdit(this);
  filterEdit->setPlaceholderText(tr("Show only the lines that match"));

  // Its clear button: a circled "x" at the right end, shown while there is
  // text -- Qt's own is a faint "x" under the Windows 11 style.
  QColor disc = filterEdit->palette().color(QPalette::Text);
  disc.setAlphaF(0.45f); // a float: QColor takes one
  QAction *clearAct =
      filterEdit->addAction(clearIcon(disc), QLineEdit::TrailingPosition);
  clearAct->setToolTip(tr("Clear the filter"));
  clearAct->setVisible(false);
  connect(clearAct, &QAction::triggered, filterEdit, &QLineEdit::clear);
  connect(filterEdit, &QLineEdit::textChanged, clearAct,
          [clearAct](const QString &text) {
            clearAct->setVisible(!text.isEmpty());
          });

  scopeCombo = new QComboBox(this);
  scopeCombo->addItem(tr("All Columns"), -1);
  for (int col = ColRef; col < ColCount; ++col) {
    if (col == ColQty) continue;
    scopeCombo->addItem(headerText(col), col);
  }

  // Wildcards, matching anywhere in a cell: "ZTX" finds ZTX753, "*.txt"
  // the library files, "R1" R1 and R10 alike. A regular expression is as
  // written: ^R1$ for R1 alone, \* for an asterisk.
  caseBox  = new QCheckBox(tr("Match &case"), this);
  regexBox = new QCheckBox(tr("Re&gular expression"), this);
  regexBox->setToolTip(tr("The filter as a regular expression -- ^R1$ for R1 "
                          "alone. Otherwise * and ? are wildcards, matching "
                          "anywhere in a cell."));
  filterEdit->setToolTip(tr("* any characters, ? any one -- anywhere in a "
                            "cell"));

  onlyPendingBox = new QCheckBox(tr("Show only &pending"), this);
  onlyPendingBox->setToolTip(tr("Only the parts with edits not yet applied"));

  QLabel *filterLbl = new QLabel(tr("&Filter:"), this);
  filterLbl->setBuddy(filterEdit);
  QLabel *inLbl = new QLabel(tr("&In:"), this);
  inLbl->setBuddy(scopeCombo);

  //   Filter:  In: [All v]  [..........]  [ ] Match case  [ ] Regular ...
  grid->addWidget(filterLbl, 0, 0);
  grid->addWidget(inLbl, 0, 1);
  grid->addWidget(scopeCombo, 0, 2);
  grid->addWidget(filterEdit, 0, 3);
  grid->addWidget(caseBox, 0, 4);
  grid->addWidget(regexBox, 0, 5);
  grid->setColumnStretch(3, 1);

  const std::function<void()> filterChanged = [this]() {
    applyFilter();
    updtCells(); // a group line's lock follows the filter
  };
  connect(filterEdit, &QLineEdit::textChanged, this, filterChanged);
  connect(scopeCombo, &QComboBox::currentIndexChanged, this, filterChanged);
  connect(caseBox, &QCheckBox::toggled, this, filterChanged);
  connect(regexBox, &QCheckBox::toggled, this, filterChanged);
  connect(onlyPendingBox, &QCheckBox::toggled, this, filterChanged);
}

void BomWin::buildButtons(QHBoxLayout *row) {
  QPushButton *showBtn = new QPushButton(tr("Show Sc&hematic"), this);

  pendingLbl = new QLabel(this);
  applyBtn   = new QPushButton(tr("&Apply"), this);
  applyBtn->setToolTip(tr("Make the pending edits in the schematic, as one "
                          "step its Undo takes back"));
  discardBtn = new QPushButton(tr("&Discard"), this);
  discardBtn->setToolTip(tr("Drop the pending edits"));

  QPushButton *copyBtn = new QPushButton(tr("&Copy Table"), this);
  copyBtn->setToolTip(tr("Copy the whole table, tab-separated"));
  // One way to write a file (Robert, 2026-12-06): Save As, as text,
  // CSV, or HTML by the type chosen. No Save: each file is a snapshot of the
  // table, never a document to write over unasked.
  QPushButton *saveAsBtn = new QPushButton(tr("Save &As..."), this);
  saveAsBtn->setToolTip(tr("Save the table as text, CSV, or HTML"));
  QPushButton *closeBtn  = new QPushButton(tr("Close"), this);

  // The schematic at the left; the edits, then the table's output and
  // Close, at the right.
  row->addWidget(showBtn);
  row->addStretch(1);
  row->addWidget(pendingLbl);
  row->addWidget(applyBtn);
  row->addWidget(discardBtn);
  row->addSpacing(16);
  for (QPushButton *btn : {copyBtn, saveAsBtn, closeBtn}) row->addWidget(btn);

  // Help, at the far right: the Interactive BOM page (MainWin::
  // helpPage()); F1 in the window too.
  dlghelp::setHelpId(this, QStringLiteral("bom"));
  dlghelp::addHelpButton(this, row);
  for (QPushButton *btn :
       {showBtn, applyBtn, discardBtn, copyBtn, saveAsBtn, closeBtn})
    btn->setAutoDefault(false);

  connect(showBtn, &QPushButton::clicked, this, [this]() {
    if (hooks.showOwner) hooks.showOwner();
  });
  connect(applyBtn, &QPushButton::clicked, this, &BomWin::applyPending);
  connect(discardBtn, &QPushButton::clicked, this, &BomWin::discardPending);
  connect(copyBtn, &QPushButton::clicked, this, &BomWin::copyTable);
  connect(saveAsBtn, &QPushButton::clicked, this, &BomWin::saveAs);
  connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);
}

void BomWin::buildHeaderMenu() {
  QHeaderView *header = tree->header();
  header->setContextMenuPolicy(Qt::CustomContextMenu);

  connect(header, &QHeaderView::customContextMenuRequested, this,
          [this, header](const QPoint &pos) {
            QMenu menu(this);
            for (int col = ColValue; col < ColCount; ++col) {
              QAction *act = menu.addAction(headerText(col));
              act->setCheckable(true);
              act->setChecked(!hiddenCols.contains(col));
              connect(act, &QAction::toggled, this, [this, col](bool shown) {
                if (shown) hiddenCols.remove(col);
                else hiddenCols.insert(col);
                applyColumnVisibility();
                applyFilter();
              });
            }
            menu.exec(header->mapToGlobal(pos));
          });
}

void BomWin::buildTreeMenu() {
  tree->setContextMenuPolicy(Qt::CustomContextMenu);

  connect(
      tree, &QWidget::customContextMenuRequested, this,
      [this](const QPoint &pos) {
        QMenu    menu(this);
        QAction *copyAct = menu.addAction(tr("&Copy"), this, &BomWin::copyCell);
        copyAct->setShortcut(QKeySequence::Copy);
        QAction *pasteAct =
            menu.addAction(tr("&Paste"), this, &BomWin::pasteCells);
        pasteAct->setShortcut(QKeySequence::Paste);

        if (grouped) {
          menu.addSeparator();
          menu.addAction(tr("E&xpand All"), tree, &QTreeView::expandAll);
          menu.addAction(tr("C&ollapse All"), tree, &QTreeView::collapseAll);
        }
        menu.exec(tree->viewport()->mapToGlobal(pos));
      });
}

QString BomWin::headerText(int col) const {
  switch (col) {
  case ColArrow:
    return QString();
  case ColRef:
    return tr("RefID");
  case ColQty:
    return tr("Qty");
  case ColValue:
    return tr("Value");
  case ColType:
    return tr("Type");
  case ColSymbol:
    return tr("Symbol");
  case ColDns:
    return tr("DNS");
  case ColJumper:
    return tr("Jumper");
  case ColOther:
    return tr("Other Attributes");
  case ColLib:
    return tr("Library");
  default:
    return QString();
  }
}

void BomWin::applyColumnVisibility() {
  // The arrow and Qty columns belong to the grouped view.
  tree->setColumnHidden(ColArrow, !grouped);
  for (int col = ColRef; col < ColCount; ++col) {
    const bool hide = (col == ColQty && !grouped) || hiddenCols.contains(col);
    tree->setColumnHidden(col, hide);
  }
}

// ---------------------------------------------------------------------------
// The document
// ---------------------------------------------------------------------------

void BomWin::setView(SchView *newView) {
  for (const QMetaObject::Connection &conn : viewConns) disconnect(conn);
  viewConns.clear();

  view = newView;
  parts.clear();
  rows.clear();
  pending.clear();
  pendingUndo->clear();

  if (newView != nullptr)
    viewConns.append(connect(newView->undoStack(), &QUndoStack::indexChanged,
                             this, &BomWin::queueRefresh));

  if (isVisible()) refresh();
}

void BomWin::setDocTitle(const QString &name, bool modified) {
  docName = name;
  setWindowTitle(tr("BOM — %1[*]").arg(name));
  setWindowModified(modified);
}

void BomWin::showAndRaise() {
  if (isMinimized()) showNormal();
  else show();
  raise();
  activateWindow();
}

bool BomWin::viewAlive() const {
  return view != nullptr && view->scene() != nullptr;
}

QSet<SchItemComp *> BomWin::liveComps() const {
  QSet<SchItemComp *> live;
  if (!viewAlive()) return live;

  for (QGraphicsItem *item : view->scene()->items()) {
    if (item->parentItem() != nullptr) continue;
    if (SchItemComp *comp = dynamic_cast<SchItemComp *>(item))
      live.insert(comp);
  }
  return live;
}

void BomWin::queueRefresh() {
  if (refreshQueued || !isVisible()) return;
  refreshQueued = true;
  QTimer::singleShot(0, this, [this]() {
    refreshQueued = false;
    refresh();
  });
}

void BomWin::refresh() {
  const QList<Part> fresh = readParts();

  // Pending edits of parts no longer in the document are dropped.
  QSet<const TreeNode *> present;
  for (const Part &part : fresh) present.insert(part.node.get());
  for (QHash<const TreeNode *, QString>::iterator it = pending.begin();
       it != pending.end();) {
    if (present.contains(it.key())) ++it;
    else it = pending.erase(it);
  }

  rebuildRows(fresh);
  parts = fresh;
  fillModel();
}

QList<BomWin::Part> BomWin::readParts() const {
  QList<Part> found;
  if (!viewAlive()) return found;

  const NodePtr root = view->tree().root();
  if (root == nullptr) return found;

  // The file's order. A component not among the document's records --
  // content floating under the cursor before it is placed -- is not a
  // part yet.
  QHash<const TreeNode *, int> order;
  int                          at = 0;
  for (const NodePtr &child : root->children()) order.insert(child.get(), at++);

  QList<QPair<int, SchItemComp *>> comps;
  for (QGraphicsItem *item : view->scene()->items()) {
    if (item->parentItem() != nullptr) continue;

    SchItemComp *comp = dynamic_cast<SchItemComp *>(item);
    if (comp == nullptr || comp->node() == nullptr) continue;

    const QHash<const TreeNode *, int>::const_iterator it =
        order.constFind(comp->node().get());
    if (it == order.constEnd()) continue;
    comps.append({it.value(), comp});
  }
  std::sort(
      comps.begin(), comps.end(),
      [](const QPair<int, SchItemComp *> &a,
         const QPair<int, SchItemComp *> &b) { return a.first < b.first; });

  for (const QPair<int, SchItemComp *> &entry : comps) {
    SchItemComp  *comp = entry.second;
    const NodePtr node = comp->node();

    Part part;
    part.comp = comp;
    part.node = node;

    // A block's "do not stuff" is QSpice's Disable Block -- DNS too.
    part.dns    = (comp->stuffCode() == 1);
    part.jumper = (comp->stuffCode() == 2);

    const NodePtr symNode = node->findFirstOf(QPI::SYM);
    if (symNode == nullptr) {
      found.append(part);
      continue;
    }

    if (const ItemSymPtr sym =
            std::static_pointer_cast<ItemSym>(symNode->item()))
      part.symbol = sch::core::decodeQSpiceString(sym->text.getValue());

    const NodePtr typeNode = symNode->findFirstOf(QPI::TYPE);
    if (typeNode != nullptr)
      if (const ItemTypePtr type =
              std::static_pointer_cast<ItemType>(typeNode->item()))
        part.type = sch::core::decodeQSpiceString(type->text.getValue());

    const NodePtr libNode = symNode->findFirstOf(QPI::LIB);
    if (libNode != nullptr) {
      if (const ItemLibPtr lib =
              std::static_pointer_cast<ItemLib>(libNode->item())) {
        const QString raw =
            sch::core::decodeQSpiceString(lib->libText.getValue());
        if (SchLibFileDlg::isEmbedded(raw)) part.lib = tr("[Embedded]");
        else if (!raw.trimmed().isEmpty())
          part.lib = QFileInfo(raw.trimmed()).fileName();
      }
    }

    // Positional: record 0 the designator, 1 the value, the rest other
    // attributes -- the visible ones only.
    QStringList others;
    int         textIndex = 0;
    for (const NodePtr &child : symNode->children()) {
      if (child->getEnumID() != QPI::TEXT) continue;

      const ItemTextPtr text =
          std::static_pointer_cast<ItemText>(child->item());
      const int index = textIndex++;
      if (text == nullptr) continue;

      const QString content =
          sch::core::decodeQSpiceString(text->text.getValue());
      if (index == 0) {
        part.name = content;
        continue;
      }
      if (index == 1) {
        part.value     = content;
        part.valueNode = child;
        continue;
      }
      if (!text->textFlags.isHidden()) others.append(content);
    }
    part.other = others.join(QStringLiteral("; "));

    found.append(part);
  }

  return found;
}

void BomWin::rebuildRows(const QList<Part> &fresh) {
  // Grouped: one line per kind of part, in the order each kind is first
  // met, then sorted as the header clicks asked. The SCHEMATIC's values
  // group -- pending ones do not, until applied.
  if (grouped) {
    rows.clear();
    QHash<QString, int> groupOf;
    for (int i = 0; i < fresh.size(); ++i) {
      const Part   &part = fresh.at(i);
      const QString key  = QStringList{part.type,
                                      part.symbol,
                                      part.value,
                                      part.other,
                                      part.lib,
                                      QString::number(part.dns ? 1 : 0),
                                      QString::number(part.jumper ? 1 : 0)}
                              .join(QChar(0x1F));
      const QHash<QString, int>::const_iterator it = groupOf.constFind(key);
      if (it != groupOf.constEnd()) {
        rows[it.value()].parts.append(i);
        continue;
      }
      groupOf.insert(key, static_cast<int>(rows.size()));
      rows.append(Row{{i}});
    }

    // A group's parts in RefID order: R1, R2, R10.
    for (Row &row : rows)
      std::stable_sort(
          row.parts.begin(), row.parts.end(), [&fresh](int a, int b) {
            return naturalCompare(fresh.at(a).name, fresh.at(b).name) < 0;
          });

    // Sorted with the fresh parts in place: the sort reads `parts`.
    const QList<Part> kept = parts;
    parts                  = fresh;
    applySortKeys();
    parts = kept;
    return;
  }

  // One line per part. Lines already shown keep their places -- a change
  // in the schematic does not re-sort the table -- and new parts go at
  // the end, in the file's order.
  QHash<const TreeNode *, int> placeOf;
  for (int i = 0; i < rows.size(); ++i) {
    if (rows.at(i).parts.isEmpty()) continue;
    const int old = rows.at(i).parts.first();
    if (old < 0 || old >= parts.size()) continue;
    placeOf.insert(parts.at(old).node.get(), i);
  }

  QList<QPair<int, int>> placed; // (old place, fresh index)
  QList<int>             added;
  for (int i = 0; i < fresh.size(); ++i) {
    const QHash<const TreeNode *, int>::const_iterator it =
        placeOf.constFind(fresh.at(i).node.get());
    if (it == placeOf.constEnd()) added.append(i);
    else placed.append({it.value(), i});
  }
  std::sort(placed.begin(), placed.end());

  rows.clear();
  for (const QPair<int, int> &entry : placed) rows.append(Row{{entry.second}});
  for (const int i : added) rows.append(Row{{i}});

  // Nothing carried over -- the first time, or a Revert that read every
  // part anew: the sort is applied afresh.
  if (placed.isEmpty()) {
    const QList<Part> kept = parts;
    parts                  = fresh;
    applySortKeys();
    parts = kept;
  }
}

void BomWin::fillModel() {
  // Where the user was: the current cell's part and column, the groups
  // open, and the scroll position.
  const TreeNode *currentNode = nullptr;
  bool            currentSub  = false;
  int             currentCol  = ColValue;
  {
    const QModelIndex current = tree->currentIndex();
    if (current.isValid()) {
      const QList<int> at = partsAt(current);
      if (!at.isEmpty() && at.first() < parts.size()) {
        currentNode = parts.at(at.first()).node.get();
        currentSub  = current.parent().isValid();
        currentCol  = current.column();
      }
    }
  }
  QSet<const TreeNode *> open;
  for (int r = 0; r < model->rowCount(); ++r) {
    const QModelIndex first = model->index(r, 0);
    if (!tree->isExpanded(first)) continue;
    const QList<int> at = partsAt(first);
    if (!at.isEmpty() && at.first() < parts.size())
      open.insert(parts.at(at.first()).node.get());
  }
  const int scroll = tree->verticalScrollBar()->value();

  filling = true;
  model->removeRows(0, model->rowCount());

  for (int col = 0; col < ColCount; ++col)
    model->setHeaderData(col, Qt::Horizontal, headerText(col));

  const auto makeItems = [](int rowIndex, int partIndex) {
    QList<QStandardItem *> items;
    for (int col = 0; col < ColCount; ++col) {
      QStandardItem *item = new QStandardItem();
      item->setFlags(col == ColArrow
                         ? Qt::ItemIsEnabled
                         : Qt::ItemIsEnabled | Qt::ItemIsSelectable);
      if (col == ColQty || col == ColDns || col == ColJumper)
        item->setTextAlignment(col == ColQty ? Qt::AlignRight | Qt::AlignVCenter
                                             : Qt::AlignCenter);
      items.append(item);
    }
    items.first()->setData(rowIndex, kRowRole);
    items.first()->setData(partIndex, kPartRole);
    return items;
  };

  QModelIndex currentIdx;
  for (int r = 0; r < rows.size(); ++r) {
    const Row             &row  = rows.at(r);
    QList<QStandardItem *> line = makeItems(r, -1);
    model->appendRow(line);

    // A group's parts, below its line.
    const bool group = grouped && row.parts.size() > 1;
    if (group) {
      for (const int i : row.parts) {
        QList<QStandardItem *> sub = makeItems(r, i);
        line.first()->appendRow(sub);
        if (currentSub && parts.at(i).node.get() == currentNode)
          currentIdx = sub.at(currentCol)->index();
      }
    }

    if (row.parts.isEmpty()) continue;
    const TreeNode *firstNode = parts.at(row.parts.first()).node.get();
    if (!currentSub && firstNode == currentNode)
      currentIdx = line.at(currentCol)->index();
    if (group && open.contains(firstNode))
      tree->setExpanded(line.first()->index(), true);
  }

  filling = false;

  // Grouped, the arrow column holds the triangles (BomTree::drawBranches).
  tree->setRootIsDecorated(grouped);
  applyColumnVisibility();
  updtCells();
  applyFilter();

  if (firstFill && !rows.isEmpty()) {
    firstFill = false;
    for (int col = ColRef; col < ColCount; ++col)
      tree->resizeColumnToContents(col);
  }

  if (currentIdx.isValid())
    tree->selectionModel()->setCurrentIndex(currentIdx,
                                            QItemSelectionModel::NoUpdate);
  tree->verticalScrollBar()->setValue(scroll);
}

void BomWin::updtCells() {
  filling = true;
  for (int r = 0; r < model->rowCount() && r < rows.size(); ++r) {
    const Row &row = rows.at(r);

    QList<QStandardItem *> line;
    for (int col = 0; col < ColCount; ++col) line.append(model->item(r, col));
    const bool group = grouped && row.parts.size() > 1;
    setRowCells(line, row, group);

    QStandardItem *first = model->item(r, 0);
    for (int k = 0; k < first->rowCount(); ++k) {
      QList<QStandardItem *> sub;
      for (int col = 0; col < ColCount; ++col) sub.append(first->child(k, col));
      const int part = sub.first()->data(kPartRole).toInt();
      setRowCells(sub, Row{{part}}, false);
    }
  }
  filling = false;

  updtStatus();
}

void BomWin::setRowCells(const QList<QStandardItem *> &items, const Row &row,
                         bool groupLine) {
  if (row.parts.isEmpty()) return;

  // Pending: in bold. A group line, if any of its parts is.
  bool anyPending = false;
  bool allValues  = true;
  for (const int i : row.parts) {
    anyPending = anyPending || isPending(i);
    allValues  = allValues && parts.at(i).valueNode != nullptr;
  }
  const bool locked = groupLine && groupLocked(row);

  for (int col = ColRef; col < ColCount; ++col) {
    QStandardItem *item = items.at(col);
    QString        text = cellText(row, col);
    if (col == ColQty && !groupLine) text.clear();
    if (item->text() != text) item->setText(text);
  }

  QStandardItem *valueItem = items.at(ColValue);
  Qt::ItemFlags  flags     = valueItem->flags();
  flags.setFlag(Qt::ItemIsEditable, allValues && !locked);
  valueItem->setFlags(flags);

  QFont font = tree->font();
  font.setBold(anyPending);
  valueItem->setFont(font);

  // Locked -- the filter hides some of the group's parts: grayed.
  valueItem->setData(locked ? QVariant(tree->palette().color(QPalette::Disabled,
                                                             QPalette::Text))
                            : QVariant(),
                     Qt::ForegroundRole);
}

// ---------------------------------------------------------------------------
// Cell text
// ---------------------------------------------------------------------------

QString BomWin::shownValue(int part) const {
  const Part                                            &p = parts.at(part);
  const QHash<const TreeNode *, QString>::const_iterator it =
      pending.constFind(p.node.get());
  return (it == pending.constEnd()) ? p.value : it.value();
}

bool BomWin::isPending(int part) const {
  const Part                                            &p = parts.at(part);
  const QHash<const TreeNode *, QString>::const_iterator it =
      pending.constFind(p.node.get());
  return it != pending.constEnd() && it.value() != p.value;
}

QString BomWin::partCell(int part, int col) const {
  const Part   &p     = parts.at(part);
  const QString check = QStringLiteral("✓");

  switch (col) {
  case ColRef:
    return p.name;
  case ColValue:
    return shownValue(part);
  case ColType:
    return p.type;
  case ColSymbol:
    return p.symbol;
  case ColDns:
    return p.dns ? check : QString();
  case ColJumper:
    return p.jumper ? check : QString();
  case ColOther:
    return p.other;
  case ColLib:
    return p.lib;
  default:
    return QString();
  }
}

QString BomWin::cellText(const Row &row, int col) const {
  if (row.parts.isEmpty()) return QString();
  if (row.parts.size() == 1)
    return (col == ColQty) ? QStringLiteral("1")
                           : partCell(row.parts.first(), col);

  switch (col) {
  case ColQty:
    return QString::number(row.parts.size());
  case ColRef:
    return refList(row.parts);
  case ColValue: {
    // Alike once grouped; pending edits to some parts may part them.
    const QString first = shownValue(row.parts.first());
    for (const int i : row.parts)
      if (shownValue(i) != first) return tr("(multiple values)");
    return first;
  }
  default:
    return partCell(row.parts.first(), col);
  }
}

QString BomWin::refList(const QList<int> &partIdx) const {
  // Each name split into its letters and number: "R12" is ("R", 12).
  // Names that do not end in a number stand alone.
  static const QRegularExpression kSplit(QStringLiteral("^(.*\\D)(\\d+)$"));

  QStringList out;
  qsizetype   i = 0;
  while (i < partIdx.size()) {
    const QString                 name  = parts.at(partIdx.at(i)).name;
    const QRegularExpressionMatch match = kSplit.match(name);
    if (!match.hasMatch()) {
      out.append(name);
      ++i;
      continue;
    }

    // As far as the same prefix runs on with the next number each time.
    const QString prefix = match.captured(1);
    qlonglong     number = match.captured(2).toLongLong();
    qsizetype     end    = i + 1;
    while (end < partIdx.size()) {
      const QRegularExpressionMatch next =
          kSplit.match(parts.at(partIdx.at(end)).name);
      if (!next.hasMatch() || next.captured(1) != prefix ||
          next.captured(2).toLongLong() != number + 1)
        break;
      ++number;
      ++end;
    }

    // Three or more: R3-R5. Fewer: each name.
    if (end - i >= 3)
      out.append(name + QLatin1Char('-') + parts.at(partIdx.at(end - 1)).name);
    else
      for (qsizetype k = i; k < end; ++k)
        out.append(parts.at(partIdx.at(k)).name);
    i = end;
  }

  return out.join(QStringLiteral(", "));
}

// ---------------------------------------------------------------------------
// Lines and parts
// ---------------------------------------------------------------------------

QList<int> BomWin::partsAt(const QModelIndex &index) const {
  if (!index.isValid()) return {};
  const QModelIndex first = index.sibling(index.row(), 0);
  const int         row   = first.data(kRowRole).toInt();
  const int         part  = first.data(kPartRole).toInt();
  if (row < 0 || row >= rows.size()) return {};
  if (part >= 0) return {part};
  return rows.at(row).parts;
}

bool BomWin::isGroupLine(const QModelIndex &index) const {
  if (!index.isValid() || index.parent().isValid()) return false;
  return partsAt(index).size() > 1;
}

// ---------------------------------------------------------------------------
// Sorting
// ---------------------------------------------------------------------------

void BomWin::sortBy(int col) {
  // The same column again reverses it; another sorts ascending.
  Qt::SortOrder order = Qt::AscendingOrder;
  if (!sortKeys.isEmpty() && sortKeys.last().first == col &&
      sortKeys.last().second == Qt::AscendingOrder)
    order = Qt::DescendingOrder;

  for (qsizetype i = sortKeys.size() - 1; i >= 0; --i)
    if (sortKeys.at(i).first == col) sortKeys.removeAt(i);
  sortKeys.append({col, order});

  stableSort(col, order);
  tree->header()->setSortIndicator(col, order);
  fillModel();
}

void BomWin::applySortKeys() {
  for (const QPair<int, Qt::SortOrder> &key : sortKeys)
    stableSort(key.first, key.second);
}

void BomWin::stableSort(int col, Qt::SortOrder order) {
  const bool ascending = (order == Qt::AscendingOrder);
  std::stable_sort(rows.begin(), rows.end(),
                   [this, col, ascending](const Row &a, const Row &b) {
                     return ascending ? lessThan(a, b, col)
                                      : lessThan(b, a, col);
                   });
}

bool BomWin::lessThan(const Row &a, const Row &b, int col) const {
  if (col == ColQty) return a.parts.size() < b.parts.size();

  const QString textA = cellText(a, col);
  const QString textB = cellText(b, col);

  // Values by what they are worth -- 4.7k before 10k -- numbers before
  // words (model names).
  if (col == ColValue) {
    double     valueA = 0.0;
    double     valueB = 0.0;
    const bool numA   = StdValueDlg::parseValue(textA, valueA);
    const bool numB   = StdValueDlg::parseValue(textB, valueB);
    if (numA && numB && valueA != valueB) return valueA < valueB;
    if (numA != numB) return numA;
  }

  return naturalCompare(textA, textB) < 0;
}

// ---------------------------------------------------------------------------
// Filter
// ---------------------------------------------------------------------------

QRegularExpression BomWin::filterRegex() const {
  const QString text = filterEdit->text();
  if (text.isEmpty()) return QRegularExpression();

  // Regular expression: as typed. Wildcards: "*" any run of characters,
  // "?" any one, the rest as typed -- anywhere in the cell.
  QString pattern = text;
  if (!regexBox->isChecked()) {
    pattern = QRegularExpression::escape(text);
    pattern.replace(QStringLiteral("\\*"), QStringLiteral(".*"));
    pattern.replace(QStringLiteral("\\?"), QStringLiteral("."));
  }

  QRegularExpression::PatternOptions options =
      QRegularExpression::UseUnicodePropertiesOption;
  if (!caseBox->isChecked())
    options |= QRegularExpression::CaseInsensitiveOption;
  return QRegularExpression(pattern, options);
}

bool BomWin::filterActive() const {
  if (onlyPendingBox->isChecked()) return true;
  return !filterEdit->text().isEmpty() && filterRegex().isValid();
}

QList<int> BomWin::searchCols() const {
  const int scope = scopeCombo->currentData().toInt();
  if (scope >= 0) return {scope};

  QList<int> cols;
  for (int col = ColRef; col < ColCount; ++col)
    if (col != ColQty && !tree->isColumnHidden(col)) cols.append(col);
  return cols;
}

bool BomWin::partPasses(int part) const {
  if (onlyPendingBox->isChecked() && !isPending(part)) return false;
  if (filterEdit->text().isEmpty()) return true;

  const QRegularExpression re = filterRegex();
  if (!re.isValid()) return true;

  for (const int col : searchCols())
    if (re.match(partCell(part, col)).hasMatch()) return true;
  return false;
}

void BomWin::applyFilter() {
  // A line shows if any of its parts pass; under a group's line, only the
  // parts that pass.
  const bool active = filterActive();
  for (int r = 0; r < model->rowCount() && r < rows.size(); ++r) {
    bool any = !active;
    if (active)
      for (const int i : rows.at(r).parts) any = any || partPasses(i);
    tree->setRowHidden(r, QModelIndex(), !any);

    QStandardItem    *first  = model->item(r, 0);
    const QModelIndex parent = first->index();
    for (int k = 0; k < first->rowCount(); ++k) {
      const int part = first->child(k, 0)->data(kPartRole).toInt();
      tree->setRowHidden(k, parent, active && !partPasses(part));
    }
  }
  updtStatus();
}

bool BomWin::groupLocked(const Row &row) const {
  if (row.parts.size() < 2 || !filterActive()) return false;
  for (const int i : row.parts)
    if (!partPasses(i)) return true;
  return false;
}

// ---------------------------------------------------------------------------
// Editing
// ---------------------------------------------------------------------------

void BomWin::onCellEdited(QStandardItem *item) {
  const QModelIndex index = item->index();
  if (index.column() != ColValue) return;

  // Each u standing for micro becomes the micro sign, as QSpice does when
  // a value's edit is committed (SchMicro.h).
  const QString    text    = sch::core::withMicroSigns(item->text());
  const QList<int> targets = partsAt(index);
  const bool       group   = isGroupLine(index);

  QList<int> valid;
  for (const int i : targets)
    if (parts.at(i).valueNode != nullptr) valid.append(i);

  // Nothing to change -- or a group line the filter has partly hidden:
  // the cell goes back.
  const int  rowIdx = index.sibling(index.row(), 0).data(kRowRole).toInt();
  const bool locked = group && rowIdx >= 0 && rowIdx < rows.size() &&
                      groupLocked(rows.at(rowIdx));
  if (valid.isEmpty() || locked) {
    updtCells();
    return;
  }

  pushPending(valid, text, group ? tr("Edit Group Value") : tr("Edit Value"));
}

void BomWin::pushPending(const QList<int> &targets, const QString &value,
                         const QString &stepText) {
  QList<NodePtr> nodes;
  for (const int i : targets)
    if (shownValue(i) != value) nodes.append(parts.at(i).node);

  if (nodes.isEmpty()) {
    updtCells(); // the cell as it was
    return;
  }
  pendingUndo->push(new BomPendingCmd(this, nodes, value, stepText));
  applyFilter(); // Show only pending follows
}

QList<int> BomWin::selectedValueTargets() const {
  QList<int> targets;
  QSet<int>  seen;
  for (const QModelIndex &index : tree->selectionModel()->selectedIndexes()) {
    if (index.column() != ColValue) continue;
    if (!model->itemFromIndex(index)->isEditable()) continue;
    for (const int i : partsAt(index)) {
      if (seen.contains(i) || parts.at(i).valueNode == nullptr) continue;
      seen.insert(i);
      targets.append(i);
    }
  }
  return targets;
}

void BomWin::copyCell() {
  // One cell only: the value to paste elsewhere.
  const QModelIndexList selected = tree->selectionModel()->selectedIndexes();
  if (selected.size() != 1) {
    QApplication::beep();
    statusLbl->setText(tr("Select one cell to copy."));
    return;
  }
  QApplication::clipboard()->setText(selected.first().data().toString());
}

void BomWin::pasteCells() {
  // The clipboard's first line, into every Value cell selected.
  QString value = QApplication::clipboard()->text();
  value         = value.section(QLatin1Char('\n'), 0, 0);
  value.remove(QLatin1Char('\r'));
  value = sch::core::withMicroSigns(value); // a commit, as an edit is

  const QList<int> targets = selectedValueTargets();
  if (targets.isEmpty() || value.isEmpty()) {
    QApplication::beep();
    statusLbl->setText(tr("Select Value cells to paste into."));
    return;
  }
  pushPending(targets, value, tr("Paste Value"));
}

int BomWin::pendingCount() const {
  int count = 0;
  for (int i = 0; i < parts.size(); ++i)
    if (isPending(i)) ++count;
  return count;
}

void BomWin::applyPending() {
  if (!viewAlive() || pendingCount() == 0) return;

  const QSet<SchItemComp *> live  = liveComps();
  QUndoCommand             *step  = new QUndoCommand(tr("Apply BOM Changes"));
  int                       edits = 0;
  for (int i = 0; i < parts.size(); ++i) {
    const Part &part = parts.at(i);
    if (!isPending(i) || part.valueNode == nullptr || !live.contains(part.comp))
      continue;
    new SetSymFieldCmd(part.valueNode, SetSymFieldCmd::Field::TextContent,
                       part.value, shownValue(i), part.comp, step);
    ++edits;
  }

  // Applied, or not to be: the BOM's own edits end here either way.
  pending.clear();
  pendingUndo->clear();

  if (edits == 0) {
    delete step;
    updtCells();
    return;
  }

  view->endLiveMode(true);
  view->undoStack()->push(step); // the refresh that follows regroups
}

void BomWin::discardPending() {
  pending.clear();
  pendingUndo->clear();
  updtCells();
  applyFilter();
}

bool BomWin::settlePending() {
  const int count = pendingCount();
  if (count == 0) return true;

  if (isHidden()) show();
  raise();

  QMessageBox  box(QMessageBox::Question, tr("Interactive BOM"),
                   tr("The BOM has %n edit(s) not yet applied to the schematic.",
                      nullptr, count),
                   QMessageBox::NoButton, this);
  QPushButton *apply = box.addButton(tr("Apply"), QMessageBox::AcceptRole);
  QPushButton *discard =
      box.addButton(tr("Discard"), QMessageBox::DestructiveRole);
  box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(apply);
  box.exec();

  if (box.clickedButton() == apply) {
    applyPending();
    return true;
  }
  if (box.clickedButton() == discard) {
    discardPending();
    return true;
  }
  return false;
}

bool BomWin::confirmOutput(const QString &title) {
  const int count = pendingCount();
  if (count == 0) return true;

  QMessageBox  box(QMessageBox::Warning, title,
                   tr("This BOM includes %n change(s) not yet applied to the "
                       "schematic. Continue?",
                      nullptr, count),
                   QMessageBox::NoButton, this);
  QPushButton *proceed = box.addButton(tr("Continue"), QMessageBox::AcceptRole);
  QPushButton *apply =
      box.addButton(tr("Apply and Continue"), QMessageBox::AcceptRole);
  box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(proceed);
  box.exec();

  if (box.clickedButton() == apply) {
    applyPending();
    return true;
  }
  return box.clickedButton() == proceed;
}

// ---------------------------------------------------------------------------
// The schematic
// ---------------------------------------------------------------------------

void BomWin::crossProbe(const QModelIndex &index) {
  if (!viewAlive()) return;

  const QSet<SchItemComp *> live = liveComps();
  QList<SchItemComp *>      comps;
  for (const int i : partsAt(index))
    if (live.contains(parts.at(i).comp)) comps.append(parts.at(i).comp);
  if (comps.isEmpty()) {
    QApplication::beep();
    return;
  }

  // The line's parts, in place of the schematic's selection -- as one
  // selection change, not one per item.
  view->endLiveMode(true);
  QGraphicsScene *scene = view->scene();
  {
    const QSignalBlocker block(scene);
    scene->clearSelection();
    for (SchItemComp *comp : comps) comp->setSelected(true);
  }
  emit scene->selectionChanged();

  // The area, with a margin of the largest part's size all round.
  QRectF       area;
  qreal        largest = 0.0;
  QList<qreal> widths;
  for (SchItemComp *comp : comps) {
    const QRectF box = comp->sceneBoundingRect();
    area             = area.isNull() ? box : area.united(box);
    largest          = std::max({largest, box.width(), box.height()});
    widths.append(box.width());
  }
  area.adjust(-largest, -largest, largest, largest);

  // Never closer than a typical part -- the median width -- taking a
  // tenth of the view's width.
  std::sort(widths.begin(), widths.end());
  const qreal minWidth = 10.0 * widths.at(widths.size() / 2);
  if (area.width() < minWidth) {
    const qreal grow = (minWidth - area.width()) / 2.0;
    area.adjust(-grow, 0.0, grow, 0.0);
  }

  // Fitted, then held within the view's own zoom limits, about the middle
  // of the view; then centered, with room to pan all round.
  view->fitInView(area, Qt::KeepAspectRatio);
  const QGraphicsView::ViewportAnchor anchor = view->transformationAnchor();
  view->setTransformationAnchor(QGraphicsView::AnchorViewCenter);
  view->zoomBy(1.0);
  view->setTransformationAnchor(anchor);
  view->ensurePanRoom();
  view->centerOn(area.center());

  if (hooks.showOwner) hooks.showOwner();
}

// ---------------------------------------------------------------------------
// Output
// ---------------------------------------------------------------------------

QList<int> BomWin::outputCols(bool shownOnly) const {
  // In the order the header shows them; the arrow column is the table's
  // own, and Qty belongs to the grouped view.
  QList<int>         cols;
  const QHeaderView *header = tree->header();
  for (int visual = 0; visual < ColCount; ++visual) {
    const int col = header->logicalIndex(visual);
    if (col == ColArrow) continue;
    if (col == ColQty && !grouped) continue;
    if (shownOnly && tree->isColumnHidden(col)) continue;
    cols.append(col);
  }
  return cols;
}

QList<int> BomWin::outputRows() const {
  QList<int> out;
  for (int r = 0; r < model->rowCount() && r < rows.size(); ++r)
    if (!tree->isRowHidden(r, QModelIndex())) out.append(r);
  return out;
}

QString BomWin::tableAsText() const {
  // The table as shown: the shown lines and columns, in their order,
  // padded to line up in a fixed-width font.
  const QList<int> cols  = outputCols(true);
  const QList<int> lines = outputRows();

  QList<qsizetype> widths;
  for (const int col : cols) {
    qsizetype width = headerText(col).size();
    for (const int r : lines)
      width = std::max(width, cellText(rows.at(r), col).size());
    widths.append(width);
  }

  const auto line = [&cols, &widths](const QStringList &cells) {
    QString text;
    for (qsizetype c = 0; c < cols.size(); ++c) {
      if (c > 0) text += QStringLiteral("  ");
      text += (c + 1 < cols.size()) ? cells.at(c).leftJustified(widths.at(c))
                                    : cells.at(c);
    }
    return text;
  };

  QStringList out;
  if (!docName.isEmpty())
    out << tr("Bill of Materials: %1").arg(docName) << QString();

  QStringList heads;
  QStringList rules;
  for (qsizetype c = 0; c < cols.size(); ++c) {
    heads.append(headerText(cols.at(c)));
    rules.append(QString(widths.at(c), QLatin1Char('-')));
  }
  out << line(heads) << line(rules);

  for (const int r : lines) {
    QStringList cells;
    for (const int col : cols) cells.append(cellText(rows.at(r), col));
    out << line(cells);
  }

  return out.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

QString BomWin::tableAsSeparated(QChar separator) const {
  // The shown lines, every column -- hidden ones too -- in the header's
  // order.
  const QList<int> cols = outputCols(false);
  const bool       csv  = (separator == QLatin1Char(','));

  const auto field = [csv](QString text) {
    if (csv) return csvField(text);
    text.replace(QLatin1Char('\t'), QLatin1Char(' '));
    text.replace(QLatin1Char('\n'), QLatin1Char(' '));
    text.remove(QLatin1Char('\r'));
    return text;
  };

  QStringList out;
  QStringList heads;
  for (const int col : cols) heads.append(field(headerText(col)));
  out << heads.join(separator);

  for (const int r : outputRows()) {
    QStringList cells;
    for (const int col : cols) cells.append(field(cellText(rows.at(r), col)));
    out << cells.join(separator);
  }

  return out.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n");
}

QString BomWin::tableAsHtml() const {
  const QList<int> cols  = outputCols(true);
  const QList<int> lines = outputRows();

  // Escaped, line breaks kept.
  const auto html = [](const QString &text) {
    QString out = text.toHtmlEscaped();
    out.remove(QLatin1Char('\r'));
    out.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return out;
  };

  // --- The heading ---
  QList<QPair<QString, QString>> info;

  const bool    saved = viewAlive() && !view->filePath().isEmpty();
  const QString where = saved ? QDir::toNativeSeparators(view->filePath())
                              : tr("%1 (not saved)").arg(docName);
  info.append({tr("Schematic"), where});
  info.append({tr("Generated"), QDateTime::currentDateTime().toString(
                                    QStringLiteral("yyyy.MM.dd hh:mm:ss"))});
  info.append({tr("By"), QStringLiteral("%1 %2").arg(
                             QString::fromLatin1(Version::kProgramName),
                             QString::fromStdString(Version::versionStr()))});

  info.append(
      {tr("Parts"), grouped ? tr("%1 parts in %2 lines; %3 lines in this table")
                                  .arg(parts.size())
                                  .arg(rows.size())
                                  .arg(lines.size())
                            : tr("%1 parts; %2 in this table")
                                  .arg(parts.size())
                                  .arg(lines.size())});

  if (!filterEdit->text().isEmpty()) {
    QStringList how{scopeCombo->currentText()};
    if (regexBox->isChecked()) how.append(tr("regular expression"));
    if (caseBox->isChecked()) how.append(tr("match case"));
    info.append({tr("Filter"),
                 QStringLiteral("\u201C%1\u201D (%2)")
                     .arg(filterEdit->text(), how.join(QStringLiteral("; ")))});
  }
  if (onlyPendingBox->isChecked())
    info.append({tr("Shown"), tr("Only parts with changes not yet applied")});

  if (viewAlive() && view->undoStack() != nullptr &&
      !view->undoStack()->isClean())
    info.append({tr("Note"), tr("The schematic has changes not yet saved. "
                                "This BOM includes them.")});
  const int pendingNow = pendingCount();
  if (pendingNow > 0)
    info.append(
        {tr("Note"), tr("This BOM includes %n change(s) not yet applied to the "
                        "schematic.",
                        nullptr, pendingNow)});

  // --- The page ---
  const QString title = tr("Bill of Materials: %1").arg(docName);

  QString out;
  out += QStringLiteral("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta "
                        "charset=\"utf-8\">\n");
  out += QStringLiteral("<title>%1</title>\n").arg(html(title));
  out += QStringLiteral(
      "<style>\n"
      "body { font-family: \"Segoe UI\", Arial, sans-serif; font-size: 10pt; "
      "margin: 16px; color: #000; }\n"
      "h1 { font-size: 14pt; margin: 0 0 8px 0; }\n"
      "table.info { border-collapse: collapse; margin-bottom: 12px; }\n"
      "table.info td { padding: 1px 12px 1px 0; vertical-align: top; }\n"
      "table.info td:first-child { font-weight: bold; }\n"
      "table.bom { border-collapse: collapse; }\n"
      "table.bom th, table.bom td { border: 1px solid #999; padding: 3px 8px; "
      "text-align: left; vertical-align: top; }\n"
      "table.bom th { background: #e8e8e8; }\n"
      "table.bom tbody tr:nth-child(even) td { background: #f6f6f6; }\n"
      "@media print { body { margin: 0; } table.bom thead { display: "
      "table-header-group; } }\n"
      "</style>\n</head>\n<body>\n");
  out += QStringLiteral("<h1>%1</h1>\n").arg(html(title));

  out += QStringLiteral("<table class=\"info\">\n");
  for (const QPair<QString, QString> &item : info)
    out += QStringLiteral("<tr><td>%1:</td><td>%2</td></tr>\n")
               .arg(html(item.first), html(item.second));
  out += QStringLiteral("</table>\n");

  out += QStringLiteral("<table class=\"bom\">\n<thead><tr>");
  for (const int col : cols)
    out += QStringLiteral("<th>%1</th>").arg(html(headerText(col)));
  out += QStringLiteral("</tr></thead>\n<tbody>\n");
  for (const int r : lines) {
    out += QStringLiteral("<tr>");
    for (const int col : cols)
      out += QStringLiteral("<td>%1</td>").arg(html(cellText(rows.at(r), col)));
    out += QStringLiteral("</tr>\n");
  }
  out += QStringLiteral("</tbody>\n</table>\n</body>\n</html>\n");
  return out;
}

QString BomWin::suggestedPath(const QString &extension) const {
  if (!viewAlive() || view->filePath().isEmpty()) {
    const QString name = tr("BOM") + extension;
    return hooks.untitledFolder ? QDir(hooks.untitledFolder()).filePath(name)
                                : name;
  }

  const QFileInfo info(view->filePath());
  return info.absoluteDir().filePath(info.completeBaseName() +
                                     QStringLiteral("_BOM") + extension);
}

void BomWin::copyTable() {
  if (!confirmOutput(tr("Copy Table"))) return;
  QApplication::clipboard()->setText(tableAsSeparated(QLatin1Char('\t')));
  statusLbl->setText(tr("The table is on the clipboard."));
}

void BomWin::saveAs() {
  if (!confirmOutput(tr("Save BOM As"))) return;

  const QString textType = tr("Text Files (*.txt)");
  const QString csvType  = tr("CSV Files (*.csv)");
  const QString htmlType = tr("HTML Files (*.html)");

  // The last file's folder, name and type; at first, beside the
  // schematic as text.
  QString chosenType = textType;
  if (savedFormat == SaveFormat::Csv) chosenType = csvType;
  if (savedFormat == SaveFormat::Html) chosenType = htmlType;
  QString path = QFileDialog::getSaveFileName(
      this, tr("Save BOM As"),
      lastSavePath.isEmpty() ? suggestedPath(QStringLiteral(".txt"))
                             : lastSavePath,
      textType + QStringLiteral(";;") + csvType + QStringLiteral(";;") +
          htmlType,
      &chosenType);
  if (path.isEmpty()) return;

  // The type chosen decides the format; a typed .txt, .csv, .htm or
  // .html wins.
  SaveFormat format = SaveFormat::Text;
  if (chosenType == csvType) format = SaveFormat::Csv;
  if (chosenType == htmlType) format = SaveFormat::Html;
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix == QStringLiteral("txt")) format = SaveFormat::Text;
  if (suffix == QStringLiteral("csv")) format = SaveFormat::Csv;
  if (suffix == QStringLiteral("htm") || suffix == QStringLiteral("html"))
    format = SaveFormat::Html;
  if (suffix.isEmpty()) {
    if (format == SaveFormat::Text) path += QStringLiteral(".txt");
    if (format == SaveFormat::Csv) path += QStringLiteral(".csv");
    if (format == SaveFormat::Html) path += QStringLiteral(".html");
  }

  // Text: the table as shown, aligned. CSV: every column, UTF-8 with a
  // byte-order mark, or Excel takes "µ" for two characters. HTML: the
  // table as shown, with a heading.
  QByteArray bytes = tableAsText().toUtf8();
  if (format == SaveFormat::Csv)
    bytes = QByteArray("\xEF\xBB\xBF") +
            tableAsSeparated(QLatin1Char(',')).toUtf8();
  if (format == SaveFormat::Html) bytes = tableAsHtml().toUtf8();

  QString error;
  if (!writeFile(path, bytes, error)) {
    qWarning().noquote() << "Save BOM As:" << error << "|"
                         << sch::app::logdetail::file(path);
    QMessageBox::critical(this, tr("Save BOM As"),
                          tr("Could not write %1:\n%2")
                              .arg(QDir::toNativeSeparators(path), error));
    return;
  }
  lastSavePath = path;
  savedFormat  = format;
  statusLbl->setText(tr("Saved to %1.").arg(QFileInfo(path).fileName()));
}

// ---------------------------------------------------------------------------
// Small things
// ---------------------------------------------------------------------------

void BomWin::updtStatus() {
  int shown = 0;
  for (int r = 0; r < model->rowCount(); ++r)
    if (!tree->isRowHidden(r, QModelIndex())) ++shown;

  QString text =
      grouped ? tr("%1 parts in %2 lines").arg(parts.size()).arg(rows.size())
              : tr("%1 parts").arg(parts.size());
  text += tr(" · %1 shown").arg(shown);

  const QRegularExpression re = filterRegex();
  if (!filterEdit->text().isEmpty() && !re.isValid())
    text += tr(" · the expression is not valid: %1").arg(re.errorString());
  statusLbl->setText(text);

  const int count = pendingCount();
  pendingLbl->setText(count == 0 ? QString()
                                 : tr("%n change(s) pending", nullptr, count));
  applyBtn->setEnabled(count > 0);
  discardBtn->setEnabled(count > 0);
}

void BomWin::updtSwitchKeys() {
  if (hooks.switchAct == nullptr) return;
  switchAct->setShortcuts(hooks.switchAct->shortcuts());
}

void BomWin::closeEvent(QCloseEvent *event) {
  // Edits pending: applied, discarded, or the close canceled.
  if (!settlePending()) {
    event->ignore();
    return;
  }

  // Only hidden: everything set here lasts as long as the window.
  QWidget::closeEvent(event);
  if (!event->isAccepted()) return;
  QTimer::singleShot(0, this, [this]() {
    if (hooks.hidden) hooks.hidden();
  });
}

void BomWin::showEvent(QShowEvent *event) {
  QWidget::showEvent(event);
  refresh();
}

void BomWin::changeEvent(QEvent *event) {
  QWidget::changeEvent(event);

  // Coming to the BOM ends what is live in the schematic, as a click
  // outside it does: text being edited is committed first.
  if (event->type() != QEvent::ActivationChange || !isActiveWindow()) return;
  if (viewAlive()) view->endLiveMode(true);
}
