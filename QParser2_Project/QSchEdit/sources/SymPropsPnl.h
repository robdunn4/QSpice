#pragma once

#include <QModelIndex>
#include <QStringList>

class QFrame;
class QGraphicsItem;
#include <QWidget>

#include <ItemTree.h>

namespace sch::progattr {
struct ProgAttr;
}

class QLabel;
class QTreeWidget;
class QTreeWidgetItem;

// Symbol Properties: the selected component's properties as a grid,
// modeled on QSpice's own -- which is an MFC property grid, with
// collapsible categories and a description pane below explaining
// whichever row is selected. QSpice's categorized/alphabetical toolbar is
// left out: the categorized order is the only one (Robert, 2026-11-16).
//
// Three columns: the property, a narrow "Invis." column, and the value.
// Categories:
//
//   Basics             symbol type, description, shorted pins, library
//   String Attributes  the symbol's text records, IN RECORD ORDER --
//                      record 0 is the instance name. A Programmable
//                      Attribute (sch::progattr) shows by its NAME, with
//                      only its VALUE in the cell and its DESCRIPTION
//                      (and an Integer's range) in the pane below --
//                      unless View > Raw Attributes is on, when it shows
//                      as stored. An edited value is taken by its kind's
//                      rules, with a beep when that changes it; a
//                      Multiple Choice is a closed drop-down
//   Pin Nets           the pins, in record order, with any net each is
//                      tied to inside the symbol
//
// The cells are edited in place: the type, description, shorted pins,
// and library file; each text's content and its Invis. and comment
// bits; and each pin's net. Every edit is one undo step
// (SetSymFieldCmd), reported by fieldEdited().
class SymPropsPnl : public QWidget {
  Q_OBJECT

public:
  explicit SymPropsPnl(QWidget *parent = nullptr);

  // Shows a component's properties, or clears the grid for a null node
  // or anything that is not a component.
  // `compItem` is the component's scene item, when there is one: a
  // pin's net often comes from what is WIRED to it rather than from the
  // record, and only the scene knows that.
  void showComponent(const NodePtr &component,
                     QGraphicsItem *compItem = nullptr);

  // A SYMBOL document's own properties: `symNode` is its «symbol» root.
  // Records it lacks -- type, description, shorted pins, library file --
  // can still be set: each is added as it is.
  void showSymbol(const NodePtr &symNode);

  // The symbol types QSpice accepts, in its own order -- blank first (a
  // hierarchical schematic), "Ø(.DLL)" among them. What the Type row
  // offers, and Add Hierarchical Entry's Other list.
  static QStringList symbolTypes();

  // Selects the row of the pin's or attribute's record `partNode`, if the
  // grid shows it -- a part selected or edited on the canvas. Selecting
  // it lights the part up there, as selecting the row by hand does.
  void selectPart(const NodePtr &partNode);

  // Where the Library File editor's file dialogs open first, and whether
  // it may link a file RELATIVE to it -- a schematic's folder, which
  // QSpice resolves a relative library against; never a symbol's.
  void setSchematicDir(const QString &dir, bool relativeLinks) {
    schematicDir_  = dir;
    relativeLinks_ = relativeLinks;
  }

signals:
  // The pin or attribute whose row is selected, or null when the
  // selection is anything else. Carries the record's NODE rather than its
  // index, so the match is exact -- scene order and record order need not
  // agree.
  void partHighlightRequested(const NodePtr &partNode);

  // A pin's or attribute's NAME double-clicked: select that part in the
  // schematic, by `mods` -- none replaces the selection, the add/remove
  // modifiers add or remove it.
  void partChosen(const NodePtr &partNode, Qt::KeyboardModifiers mods);

  // A field the user edited: the record node, the SetSymFieldCmd::Field
  // it belongs to (as an int, so the header stays independent of the
  // command), and the values either side of the change.
  void fieldEdited(const NodePtr &node, int field, const QString &oldValue,
                   const QString &newValue);

  // The pointer left the pane: a brief mark on a selected part ends at
  // once (MainWin::highlightPart()).
  void pointerLeft();

protected:
  void leaveEvent(QEvent *event) override;

  // A palette change -- Windows switched between light and dark apps,
  // say -- re-shades the headings and the description pane.
  void changeEvent(QEvent *event) override;

  // The category headings' background, the sub-headers' text, and the
  // description pane's background, from the palette: Tints between its
  // background and its text, so they read on a light palette and a dark
  // one alike (Robert, 2026-12-24).  Fixed light grays before.
  void applyShades();

private:
  void clearGrid();
  void onCurrentRowChanged(QTreeWidgetItem *current);
  void onRowDoubleClicked(QTreeWidgetItem *row, int column);

  // The pin or attribute record a row stands for; null for any other
  // row.
  static NodePtr partOf(const QTreeWidgetItem *row);

  // A symbol DOCUMENT's text row, right-clicked on its name or Invis.
  // cell: QSpice's menu -- Comment and Visible, each a flag of the text
  // record, sent as a fieldEdited() of its own.
  void onGridMenu(const QPoint &pos);

  // Turns a committed cell edit into a fieldEdited() signal.
  void onValueEdited(QTreeWidgetItem *row, int column);

  // The document button in a cell -- opens the Library File editor.
  void onCellButton(const QModelIndex &index);

  // The current schematic's folder, where the editor's file dialogs
  // start.
  QString schematicDir_;
  bool    relativeLinks_ = true;

  // Showing a symbol document's own symbol (showSymbol()).
  bool inDocument_ = false;

  // The grid for a symbol: `symNode` is the «symbol» record (a
  // component's, or a symbol document's root), `inDocument` true for
  // the latter -- missing records then become editable. `dllBlock`: its
  // pins are DLL ports. `compItem` as for showComponent().
  void showSymbolGrid(const NodePtr &symNode, bool inDocument, bool dllBlock,
                      QGraphicsItem *compItem);

  // True while the grid is being filled, when cell writes are ours
  // rather than the user's.
  bool loading_ = false;

  QTreeWidgetItem *addCategory(const QString &name, const QString &help);
  QTreeWidgetItem *addSubHeader(QTreeWidgetItem *category,
                                const QString &nameCol, const QString &invisCol,
                                const QString &valueCol);
  // Marks a row editable and records WHAT it writes to -- the record
  // node and which field of it. `choices` makes it a closed drop-down.
  void makeEditable(QTreeWidgetItem *row, const NodePtr &node, int field,
                    const QStringList &choices = QStringList(),
                    bool               isName  = false);

  // What a Programmable Attribute's value cell shows for `value`: the
  // value itself, or "(select one)" for a Choice with nothing selected,
  // as QSpice shows it.
  static QString cellValue(const sch::progattr::ProgAttr &attr,
                           const QString                 &value);

  QTreeWidgetItem *addRow(QTreeWidgetItem *category, const QString &name,
                          bool invisible, const QString &value,
                          const QString &help, bool showInvis);

  QTreeWidget *grid_      = nullptr;
  QFrame      *helpFrame_ = nullptr;
  QLabel      *helpName_  = nullptr;
  QLabel      *helpText_  = nullptr;
};
