#pragma once

#include <QDialog>
#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QString>

#include <functional>

class QAction;
class QCheckBox;
class QComboBox;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QMenuBar;
class QPushButton;
class QTableWidget;

// Preferences > Keyboard Shortcuts: every menu command with its shortcut and
// its default, each one changeable -- and, read-only after them, what
// else the keyboard does: the component hotkeys (one per file in the
// built-ins folder, the file name being the key) and the keys the
// schematic view handles itself.
//
// A shortcut is set for the selected command either by pressing it in
// the capture field, or by choosing the key and ticking Ctrl, Alt and
// Shift; the two stay in step. A command may have several shortcuts,
// aliases of one another ("T" and "." for a SPICE directive): Assign
// makes the combination its only one, Add adds it to those it has,
// Clear takes them all away, Reset restores its defaults.
//
// As a combination is set, a line under it says what it would do:
//   - refused: keys the schematic view handles itself (Delete, Escape,
//     Backspace, ";", Insert, Tab) and Windows' own (Alt+F4, Alt+Tab,
//     Ctrl+Esc, F10, ...)
//   - warned: a plain key (the built-in component hotkeys are plain
//     letters), and Alt+<letter> that opens a menu
//   - taken: a shortcut another command has -- Assign or Add asks whether to
//     take it from that command
//
// Print shows a preview of the commands that have shortcuts, by menu;
// Copy puts the same list on the clipboard as text.
//
// Changes stay in the dialog until Apply -- which hands them to the
// apply handler (the caller puts them into effect and stores them) and
// leaves the dialog open -- or Save, which applies and closes. Cancel,
// Escape or closing the window with changes not yet applied asks
// whether to apply them. The title shows "*" while there are some.
//
// Modeless: the caller shows it, and it deletes itself when closed.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class ShortcutsDlg : public QDialog {
public:
  // A row. With no action, a read-only one: a component hotkey or a
  // fixed key, `note` saying why it cannot be changed here.
  struct Command {
    QAction            *action = nullptr;
    QString             note;
    QString             id;          // the action's objectName: the .ini's key
    QString             menu;        // "File", "Tools > Model Generator"
    QString             text;        // "Save As", without '&' or "..."
    QList<QKeySequence> defaultKeys; // as built in
    QList<QKeySequence> keys;        // as now
  };

  // The commands of `bar`'s menus, in menu order, each once: actions
  // with an objectName, submenus followed. `defaults` by objectName.
  static QList<Command>
  collect(QMenuBar *bar, const QHash<QString, QList<QKeySequence>> &defaults);

  // The read-only rows: the component hotkeys (SchBuiltIns), then the
  // fixed keys.
  static QList<Command> fixedCommands();

  // `mnemonics`: the letters that open a menu with Alt, upper case.
  ShortcutsDlg(const QList<Command> &commands, const QString &mnemonics,
               QWidget *parent = nullptr);

  // The commands as left -- keys changed or not.
  const QList<Command> &commands() const { return list; }

  // Called by Apply and Save with every command, changed or not.
  void
  setApplyHandler(const std::function<void(const QList<Command> &)> &handler);

  // Cancel, Escape and the window's close button: asks first when there
  // are changes not yet applied.
  void reject() override;

protected:
  // What the combination would do, for the message line. `refused`:
  // it cannot be used.
  QString assess(const QKeySequence &keys, bool &refused) const;

  // The row that has `keys` among its shortcuts, other than `except`;
  // -1 if none.
  int holderOf(const QKeySequence &keys, int except) const;

  void fillTable();
  void showRow(int row); // one row's cells, from `list`
  void loadEditor();     // the editor, from the selected command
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
  QList<QList<QKeySequence>>                  appliedKeys; // parallel to `list`
  std::function<void(const QList<Command> &)> applyHandler;
  QPushButton                                *applyButton = nullptr;
  QString                                     mnemonics;
  int          current = -1; // the selected command's index
  QKeySequence pending;      // the combination in the editor
  bool         syncing = false;

  QLineEdit        *filterEdit   = nullptr;
  QTableWidget     *table        = nullptr;
  QLabel           *editTitle    = nullptr;
  QKeySequenceEdit *capture      = nullptr;
  QComboBox        *keyCombo     = nullptr;
  QCheckBox        *ctrlBox      = nullptr;
  QCheckBox        *altBox       = nullptr;
  QCheckBox        *shiftBox     = nullptr;
  QPushButton      *assignButton = nullptr;
  QPushButton      *addButton    = nullptr;
  QPushButton      *clearButton  = nullptr;
  QPushButton      *resetButton  = nullptr;
  QLabel           *messageLabel = nullptr;
};
