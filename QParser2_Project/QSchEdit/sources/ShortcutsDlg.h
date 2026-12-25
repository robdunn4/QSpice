#pragma once

#include <QDialog>
#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QString>

#include <array>
#include <functional>

class QAction;
class QCheckBox;
class QComboBox;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QMenuBar;
class QPushButton;
class QRadioButton;
class QTableWidget;

// Preferences > Keyboard Shortcuts: every menu command with its shortcuts
// in schematics and in symbols side by side, each one changeable, then
// the component hotkeys (one per file in the built-ins folder; MainWin).
// After them, read-only, is what else the keyboard does: The keys the
// document view handles itself and the text editor's.
//
// The two sets are kept apart because QSpice's symbol editor gives some
// keys other meanings (E is Ellipse there).  A command that only one kind
// of document has shows a dash in the other's column.  Clicking a cell
// chooses what is edited: That command, in that column.  Clicking the
// menu or command name edits the column used last.
//
// Clicking a heading sorts by that column, again reverses it, and a
// third time goes back to menu order.  Rows that sort the same stay in
// menu order, and empty cells and dashes go last either way.
//
// The defaults are not shown in columns of their own.  A changed
// shortcut is in bold, and its cell's tooltip and the line under the
// editor's title give the default.
//
// Each command has two shortcuts in each column, set independently
// (Robert, 2026-12-23): Shortcut 1 and Shortcut 2, aliases of one
// another ("T" and "." for a SPICE directive).  Choose one, then press
// the combination in the capture field, or choose the key and tick Ctrl,
// Alt, and Shift; the two stay in step.  Set gives the chosen shortcut
// the combination, Clear takes it away, and Reset gives the command its
// defaults again.  A Shortcut 2 left alone moves up when Shortcut 1 is
// cleared.  A command that has more than two (from an older version)
// keeps the rest until one of its two is changed.
//
// As a combination is set, a line under it says what it would do:
//   - refused: keys the schematic view handles itself (Delete, Escape,
//     Backspace, ";", Insert, Tab) and Windows' own (Alt+F4, Alt+Tab,
//     Ctrl+Esc, F10, ...)
//   - warned: a plain key, a key the text editor keeps for itself, and
//     Alt+<letter> that opens a menu
//   - taken: a shortcut another command has -- Set asks whether to take
//     it from that command
//
// The columns can be resized; they start at their contents' widths,
// the Command column taking what is left.
//
// Print shows a preview of the commands that have shortcuts, by menu;
// Copy puts the same list on the clipboard as text.
//
// Reset All gives every command its defaults again, in both columns.
//
// Changes stay in the dialog until Apply -- which hands them to the
// apply handler (the caller puts them into effect and stores them) and
// leaves the dialog open -- or OK, which applies and closes.  Cancel,
// Escape, or closing the window with changes not yet applied asks
// whether to discard them, as Preferences does.  The title shows "*"
// while there are some.
//
// Modeless: the caller shows it, and it deletes itself when closed.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class ShortcutsDlg : public QDialog {
public:
  // The two shortcut sets, which are the table's last two columns.
  enum Set { Schematic, Symbol, SetCount };

  using KeySets = std::array<QList<QKeySequence>, SetCount>;

  // A row.  With no action it is read-only: A fixed key, `note` saying
  // why it cannot be changed here.  The note is the command cell's
  // tooltip.
  struct Command {
    QAction *action = nullptr;
    QString  note;
    QString  id;   // the action's objectName: the .ini's key
    QString  menu; // "File", "Tools > Model Generator"
    QString  text; // "Save As", without '&' or "..."

    // Whether the command exists in each kind of document.  A dash is
    // shown in the other column.
    std::array<bool, SetCount> available = {true, true};

    KeySets defaultKeys; // as built in
    KeySets keys;        // as now
  };

  // The commands of `bar`'s menus in menu order, each once: Actions
  // with an objectName, submenus followed.  Their keys are left for the
  // caller to fill in.
  static QList<Command> collect(QMenuBar *bar);

  // The read-only rows: The keys the document view handles itself,
  // then the text editor's.
  static QList<Command> fixedCommands();

  // Help > Keyboard Cheatsheet (Robert, 2026-12-23): `commands` as one
  // self-contained HTML page headed `title`.  A card per menu, in the
  // order the menus first appear, holding the commands that have a
  // shortcut in either set: The command, then its Schematic and Symbol
  // keys as key caps, a dash where the kind of document lacks it, and a
  // dot where it differs from the default.  The cards flow in columns to
  // the browser's width and are not split when printed.
  static QString cheatsheetHtml(const QList<Command> &commands,
                                const QString        &title);

  // `mnemonics`: the letters that open a menu with Alt, upper case.
  // `startSet`: The column edited first, which is the one the calling
  // window's document uses.
  ShortcutsDlg(const QList<Command> &commands, const QString &mnemonics,
               Set startSet, QWidget *parent = nullptr);

  // The commands as left -- keys changed or not.
  const QList<Command> &commands() const { return list; }

  // Called by Apply and OK with every command, changed or not, and
  // whether Reset All was used since the last Apply.
  void setApplyHandler(const std::function<void(const QList<Command> &,
                                                bool allReset)> &handler);

  // Cancel, Escape and the window's close button: asks first when there
  // are changes not yet applied.
  void reject() override;

protected:
  // What the combination would do, for the message line. `refused`:
  // it cannot be used.
  QString assess(const QKeySequence &keys, bool &refused) const;

  // The row that has `keys` among its shortcuts in `set`, other than
  // `except`; -1 if none.  Only commands available in `set` count.
  int holderOf(const QKeySequence &keys, int except, Set set) const;

  void fillTable();
  void showRow(int index); // the cells of `list`'s `index`, wherever it is

  // The table's rows in the order `sortColumn` and `sortOrder` give,
  // keeping the selected cell.
  void sortRows();
  void headerClicked(int column);

  // The table row showing `list`'s `index`.
  int rowOf(int index) const {
    return static_cast<int>(rowOrder.indexOf(index));
  }
  void loadEditor();     // the editor, from the selected cell

  // The two shortcut choices' labels, from the selected command.
  void showSlots();

  // The selected command's shortcuts with `slot` (0 or 1) made `keys`,
  // empty to clear it -- then given as by setKeys().
  void setSlot(int slot, const QKeySequence &keys);

  // Whether the selected cell can be edited: A command, not a read-only
  // row, and available in the column's set.
  bool editable() const;
  void setPending(const QKeySequence &keys, bool fromCapture);
  // Gives the selected command `keys`: any it does not have yet is
  // checked, and taken from another command only if the user agrees.
  void setKeys(const QList<QKeySequence> &keys);
  void applyFilter();

  // Whether any command's shortcuts differ from those last applied.
  bool    unapplied() const;
  void    updtUnapplied(); // the Apply button and the title's "*"
  void    apply();
  QString listing(bool html) const;
  void    print();

  QList<Command>                              list;
  QList<KeySets>                              appliedKeys; // parallel to `list`
  QList<int>    rowOrder;        // `list`'s index in each table row
  int           sortColumn = -1; // -1: Menu order
  Qt::SortOrder sortOrder  = Qt::AscendingOrder;
  std::function<void(const QList<Command> &, bool)> applyHandler;
  bool allReset = false; // Reset All since the last Apply
  QPushButton                                *applyButton = nullptr;
  QString                                     mnemonics;
  int          current = -1;        // the selected command's index
  Set          editSet = Schematic; // the selected cell's column
  QKeySequence pending;      // the combination in the editor
  int          slot    = 0;  // Shortcut 1 (0) or Shortcut 2 (1)
  bool         syncing = false;

  QLineEdit        *filterEdit   = nullptr;
  QTableWidget     *table        = nullptr;
  QLabel           *editTitle    = nullptr;
  QKeySequenceEdit *capture      = nullptr;
  QComboBox        *keyCombo     = nullptr;
  QCheckBox        *ctrlBox      = nullptr;
  QCheckBox        *altBox       = nullptr;
  QCheckBox        *shiftBox     = nullptr;
  QRadioButton     *slotButtons[2] = {nullptr, nullptr};
  QPushButton      *setButton      = nullptr;
  QPushButton      *clearButton  = nullptr;
  QPushButton      *resetButton  = nullptr;
  QLabel           *messageLabel = nullptr;
};
