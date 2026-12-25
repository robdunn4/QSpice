#pragma once

#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPair>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QWidget>
#include <functional>

#include <ItemTree.h>

class QAction;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QRegularExpression;
class QStandardItem;
class QStandardItemModel;
class QUndoStack;
class SchView;
namespace sch::render {
class SchItemComp;
}

class BomTree;
class BomPendingCmd;

// The Interactive BOM: a schematic's components in a spreadsheet-like
// table (Tools > Interactive BOM), modeled on KiCad's Symbol Fields Table.
//
// One per QSchEdit window, made the first time it is asked for and then
// kept -- Close only hides it -- so its size, column order and widths,
// sort, grouping and filter last as long as the window, and are never
// written to the .ini. A top-level window of its own, NOT owned by the
// schematic's: an owned window would always stay in front of it.
//
// ROWS are the document's top-level components, blocks included; nothing
// else in a schematic is a part. COLUMNS:
//
//   (arrow)  grouped only: a group's expand/collapse triangle
//   RefID    the designator, text record 0 -- a group's, as R1, R3-R5
//   Qty      grouped only
//   Value    text record 1 -- the only column that can be edited
//   Type, Symbol, DNS (do not stuff; a disabled block), Jumper (stuff
//   with jumper), Other Attributes (records 2 on, visible ones only,
//   joined by "; "), Library (the file's name, or "[Embedded]")
//
// GROUP BY puts parts that are the same -- Type, Symbol, Value, Other
// Attributes, Library, DNS and Jumper all alike -- on one line, with the
// parts below it, shown by clicking its triangle.
//
// SELECTION is of cells, in one column at a time: a cell, or a run of
// them. It is not the schematic's. Double-clicking a RefID selects that
// line's parts in the schematic -- in place of its selection -- pans and
// zooms to them, and brings the schematic forward.
//
// EDITING (Value only): double-click, F2, or typing. Ctrl+C copies the
// one cell selected; Ctrl+V pastes it into every Value cell selected. A
// group line's edit is for all of its parts, shown or not -- and is not
// allowed while the filter hides some of them; a part's line, for that
// part. Edits are PENDING -- shown in bold, undone and redone with Ctrl+Z
// and Ctrl+Y -- until Apply sends them to the schematic as one undo step,
// or Discard drops them. Groups are made again only after an Apply.
//
// FILTER: wildcards (* and ?) matching anywhere in a cell, or a regular
// expression, in one column or all shown ones; Show only pending. A group line
// shows if any of its parts pass, and under it only those parts.
//
// SORTING is static and stable: a header click sorts the lines by that
// column, keeping their present order where it ties, so successive
// clicks build up a sort on several keys. A group's parts stay in RefID
// order.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class BomWin : public QWidget {
public:
  // What the BOM needs of its schematic's window.
  struct Hooks {
    std::function<void()> showOwner;           // bring the schematic forward
    std::function<void()> hidden;              // the BOM was closed (hidden)
    QAction              *switchAct = nullptr; // Interactive BOM: its keys

    // Where Save As starts for a schematic never saved: The window's
    // working folder (Robert, 2026-12-21).  Unset: No folder.
    std::function<QString()> untitledFolder;
  };

  explicit BomWin(const Hooks &hooks);

  // The document shown, or null. The BOM follows its undo stack from then
  // on. A new document drops the edits pending.
  void setView(SchView *view);

  // The schematic's name for the title, and whether it has unsaved
  // changes: "BOM — Amp.qsch*".
  void setDocTitle(const QString &name, bool modified);

  // Shown -- up to date -- and brought to the front.
  void showAndRaise();

  // Edits pending: asks Apply, Discard or Cancel. False if canceled.
  // True at once when nothing is pending.
  bool settlePending();

protected:
  friend class BomPendingCmd;

  // Column numbers: the model's (logical) order. The header may show
  // them in another, except for the arrow column, kept first.
  enum Col {
    ColArrow,
    ColRef,
    ColQty,
    ColValue,
    ColType,
    ColSymbol,
    ColDns,
    ColJumper,
    ColOther,
    ColLib,
    ColCount,
  };

  // One component, its cells as text, and the record Value edits (null
  // where the symbol has none).
  struct Part {
    sch::render::SchItemComp *comp = nullptr;
    NodePtr                   node;
    NodePtr                   valueNode;
    QString                   name;
    QString                   value;
    QString                   type;
    QString                   symbol;
    bool                      dns    = false;
    bool                      jumper = false;
    QString                   other;
    QString                   lib;
  };

  // One line: its parts, as indexes into `parts` -- one part, or a
  // group's, in RefID order.
  struct Row {
    QList<int> parts;
  };

  void closeEvent(QCloseEvent *event) override;
  void showEvent(QShowEvent *event) override;
  void changeEvent(QEvent *event) override;

  // --- Building ---

  void    buildUi();
  void    buildFilterBar(QGridLayout *grid);
  void    buildButtons(QHBoxLayout *row);
  void    buildHeaderMenu();
  void    buildTreeMenu();
  QString headerText(int col) const;
  void    applyColumnVisibility();

  // --- The document ---

  bool                             viewAlive() const;
  QSet<sch::render::SchItemComp *> liveComps() const;

  // A refresh soon -- once per burst of changes, and only while the BOM
  // is shown (showing it refreshes it).
  void queueRefresh();

  // The parts read again from the document and the table rebuilt.
  // Pending edits of parts gone are dropped.
  void        refresh();
  QList<Part> readParts() const;

  // `rows` for `fresh`. One line per part: lines already shown keep their
  // order, new parts go at the end, and when none carried over (the first
  // time, a Revert) the sort is applied afresh. Grouped: one line per
  // kind of part, sorted afresh.
  void rebuildRows(const QList<Part> &fresh);

  // The model filled from `rows`, keeping the current cell, the groups
  // open and the scroll position; then the filter.
  void fillModel();

  // The cells' text and look again, from `parts` and the pending edits,
  // without rebuilding the lines.
  void updtCells();
  void setRowCells(const QList<QStandardItem *> &items, const Row &row,
                   bool groupLine);

  // --- Cell text ---

  // A part's Value as shown: its pending edit, or the schematic's.
  QString shownValue(int part) const;
  bool    isPending(int part) const;

  // A line's cell: one part's, or a group line's.
  QString cellText(const Row &row, int col) const;
  QString partCell(int part, int col) const;

  // RefIDs in order, runs of three or more shortened: R1, R3-R5, R7.
  QString refList(const QList<int> &partIdx) const;

  // --- Lines and parts ---

  // The model index's line and part: the line's, or -- a part's line
  // under a group -- that part alone.
  QList<int> partsAt(const QModelIndex &index) const;
  bool       isGroupLine(const QModelIndex &index) const;

  // --- Sorting ---

  void sortBy(int col);
  void applySortKeys();
  void stableSort(int col, Qt::SortOrder order);
  bool lessThan(const Row &a, const Row &b, int col) const;

  // --- Filter ---

  QRegularExpression filterRegex() const;
  bool               filterActive() const;
  QList<int>         searchCols() const;

  // Whether a part passes the filter (text and Show only pending).
  bool partPasses(int part) const;
  void applyFilter();

  // A group line's Value is locked while the filter hides some of its
  // parts: an edit would change them unseen.
  bool groupLocked(const Row &row) const;

  // --- Editing ---

  // A Value cell edited in place: pending for its part, or its group's.
  void onCellEdited(QStandardItem *item);

  // Pending edits, as one BOM undo step: every part of `targets` to
  // `value`.
  void pushPending(const QList<int> &targets, const QString &value,
                   const QString &stepText);

  // The parts the selected Value cells stand for; locked group lines and
  // parts with no value record are left out.
  QList<int> selectedValueTargets() const;

  void copyCell();
  void pasteCells();

  // Apply: the pending edits to the schematic, as one undo step. Discard:
  // dropped.
  void applyPending();
  void discardPending();
  int  pendingCount() const;

  // Before output with edits pending: Continue, Apply and Continue, or
  // Cancel. False if canceled.
  bool confirmOutput(const QString &title);

  // --- The schematic ---

  // Double-click on a RefID: its line's parts selected in the schematic,
  // in place of its selection, panned and zoomed to, and brought forward.
  void crossProbe(const QModelIndex &index);

  // --- Output ---

  void copyTable();
  // Save As: text, CSV, or HTML, by the type chosen in the file dialog.
  void saveAs();

  // The formats Save As writes.
  enum class SaveFormat { Text, Csv, Html };

  // The columns written, in the header's order: the shown ones, or all.
  QList<int> outputCols(bool shownOnly) const;

  // The lines written: the shown ones, as the table shows them -- a group
  // line, without its parts.
  QList<int> outputRows() const;

  // Text: the table as shown, aligned. Copy and CSV: every column.
  QString tableAsText() const;
  QString tableAsSeparated(QChar separator) const;

  // HTML: The table as shown, as text has it, under a heading that says
  // what it is -- the schematic with its path, when, by what, how many
  // parts, the filter, and changes not saved or not applied (Robert,
  // 2026-12-20).  One self-contained page: It opens and prints in any
  // browser.
  QString tableAsHtml() const;

  // Beside the schematic: Amp_BOM.txt.
  QString suggestedPath(const QString &extension) const;

  // --- Small things ---

  void updtStatus();
  void updtSwitchKeys();

  Hooks hooks;

  QPointer<SchView>              view;
  QList<QMetaObject::Connection> viewConns;

  QList<Part> parts;
  QList<Row>  rows;

  // Pending Values by part record; and the BOM's own undo stack for them.
  QHash<const TreeNode *, QString> pending;
  QUndoStack                      *pendingUndo = nullptr;

  bool grouped = false;

  // Sort keys, oldest first: replayed in order, each a stable sort, they
  // rebuild the order the clicks made. A column clicked again moves to
  // the end -- its earlier sort no longer matters.
  QList<QPair<int, Qt::SortOrder>> sortKeys;

  QSet<int> hiddenCols; // hidden from the header's menu

  QString docName;
  QString    lastSavePath;                   // Save As starts there next time
  SaveFormat savedFormat = SaveFormat::Text; // and with that type

  bool refreshQueued = false;
  bool filling       = false; // the model being filled
  bool firstFill     = true;

  BomTree            *tree  = nullptr;
  QStandardItemModel *model = nullptr;

  QLineEdit   *filterEdit     = nullptr;
  QCheckBox   *regexBox       = nullptr;
  QComboBox   *scopeCombo     = nullptr;
  QCheckBox   *caseBox        = nullptr;
  QCheckBox   *onlyPendingBox = nullptr;
  QCheckBox   *groupBox       = nullptr;
  QLabel      *statusLbl      = nullptr;
  QLabel      *pendingLbl     = nullptr;
  QPushButton *applyBtn       = nullptr;
  QPushButton *discardBtn     = nullptr;
  QAction     *switchAct      = nullptr;
};
