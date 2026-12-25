#include "ShortcutsDlg.h"

#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QPushButton>
#include <QRadioButton>
#include <QSet>
#include <QTableWidget>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>

// Inside the block too: it brings in Qt headers of its own.
#include "DlgHelp.h"
#include "SchBuiltIns.h"

#include <algorithm>
#include <functional>

namespace {

enum Column { MenuCol, CommandCol, SchCol, SymCol, ColumnCount };

// A set's column, and a column's set.
int columnOf(ShortcutsDlg::Set set) {
  return set == ShortcutsDlg::Symbol ? SymCol : SchCol;
}

ShortcutsDlg::Set setOf(int column) {
  return column == SymCol ? ShortcutsDlg::Symbol : ShortcutsDlg::Schematic;
}

// For the editor's title and messages: "in schematics".
QString setName(ShortcutsDlg::Set set) {
  return set == ShortcutsDlg::Symbol ? QObject::tr("in symbols")
                                     : QObject::tr("in schematics");
}

constexpr Qt::KeyboardModifiers kUsedMods =
    Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier |
    Qt::MetaModifier;

// A menu's or command's text as read: no '&' marks, no "...", and
// nothing after a tab -- the key a menu shows for a command whose key is
// not a shortcut of its own (Add Ground's "G").
QString cleanText(QString text) {
  text = text.section(QLatin1Char('\t'), 0, 0);
  text.replace(QStringLiteral("&&"), QStringLiteral("\x01"));
  text.remove(QLatin1Char('&'));
  text.replace(QStringLiteral("\x01"), QStringLiteral("&"));
  if (text.endsWith(QStringLiteral("..."))) text.chop(3);
  return text.trimmed();
}

void collectMenu(QMenu *menu, const QString &path, QSet<QString> &seen,
                 QList<ShortcutsDlg::Command> &out) {
  for (QAction *act : menu->actions()) {
    if (act->isSeparator()) continue;

    if (QMenu *sub = QMenu::menuInAction(act); sub != nullptr) {
      collectMenu(sub, path + QStringLiteral(" > ") + cleanText(sub->title()),
                  seen, out);
      continue;
    }

    const QString id = act->objectName();
    if (id.isEmpty() || seen.contains(id)) continue;
    seen.insert(id);

    ShortcutsDlg::Command command;
    command.action = act;
    command.id     = id;
    command.menu   = path;
    command.text   = cleanText(act->text());
    out.append(command);
  }
}

// The keys offered in the key list, in order.
const QList<int> &baseKeys() {
  static const QList<int> keys = []() {
    QList<int> k;
    for (int key = Qt::Key_A; key <= Qt::Key_Z; ++key) k.append(key);
    for (int key = Qt::Key_0; key <= Qt::Key_9; ++key) k.append(key);
    for (int key = Qt::Key_F1; key <= Qt::Key_F24; ++key) k.append(key);
    k << Qt::Key_Insert << Qt::Key_Delete << Qt::Key_Home << Qt::Key_End
      << Qt::Key_PageUp << Qt::Key_PageDown << Qt::Key_Up << Qt::Key_Down
      << Qt::Key_Left << Qt::Key_Right << Qt::Key_Space << Qt::Key_Return
      << Qt::Key_Backspace << Qt::Key_Tab << Qt::Key_Minus << Qt::Key_Equal
      << Qt::Key_Plus << Qt::Key_BracketLeft << Qt::Key_BracketRight
      << Qt::Key_Backslash << Qt::Key_Semicolon << Qt::Key_Apostrophe
      << Qt::Key_Comma << Qt::Key_Period << Qt::Key_Slash << Qt::Key_QuoteLeft;
    return k;
  }();
  return keys;
}

QString keyName(int key) {
  return QKeySequence(key).toString(QKeySequence::NativeText);
}

QString keysText(const QKeySequence &keys) {
  return keys.toString(QKeySequence::NativeText);
}

// Several, as listed: "T, .".
QString keysText(const QList<QKeySequence> &keys) {
  QStringList names;
  for (const QKeySequence &one : keys) names << keysText(one);
  return names.join(QStringLiteral(", "));
}

} // namespace

namespace {

// One combination as key caps: "<kbd>Ctrl</kbd>+<kbd>S</kbd>".
QString keyCaps(const QKeySequence &keys) {
  if (keys.isEmpty()) return QString();

  const QKeyCombination       combination = keys[0];
  const Qt::KeyboardModifiers mods        = combination.keyboardModifiers();
  QStringList                 caps;
  const auto                  add = [&caps](const QString &name) {
    caps << QStringLiteral("<kbd>%1</kbd>").arg(name.toHtmlEscaped());
  };
  if (mods.testFlag(Qt::ControlModifier)) add(QObject::tr("Ctrl"));
  if (mods.testFlag(Qt::AltModifier)) add(QObject::tr("Alt"));
  if (mods.testFlag(Qt::ShiftModifier)) add(QObject::tr("Shift"));
  if (mods.testFlag(Qt::MetaModifier)) add(QObject::tr("Win"));
  add(QKeySequence(combination.key()).toString(QKeySequence::NativeText));
  return caps.join(QStringLiteral("+"));
}

// A cell's keys: Key caps, each shortcut apart; a dash for a command the
// kind of document lacks; a dot for keys changed from the default.
QString keysCell(const ShortcutsDlg::Command &command, ShortcutsDlg::Set set) {
  if (!command.available[set])
    return QStringLiteral("<td class=\"none\">&mdash;</td>");

  const bool    changed = command.keys[set] != command.defaultKeys[set];
  const QString mark =
      changed ? QStringLiteral(
                    " <span class=\"changed\" title=\"%1\">&bull;</span>")
                    .arg(QObject::tr("Default: %1")
                             .arg(command.defaultKeys[set].isEmpty()
                                      ? QObject::tr("none")
                                      : keysText(command.defaultKeys[set]))
                             .toHtmlEscaped())
              : QString();

  // Each shortcut kept on one line, the dot with the last of them.
  QStringList     shortcuts;
  const qsizetype count = command.keys[set].size();
  for (qsizetype i = 0; i < count; ++i)
    shortcuts << QStringLiteral("<span class=\"k\">%1%2</span>")
                     .arg(keyCaps(command.keys[set].at(i)),
                          i == count - 1 ? mark : QString());
  if (shortcuts.isEmpty()) shortcuts << mark; // cleared: Only the dot
  return QStringLiteral("<td>%1</td>")
      .arg(shortcuts.join(QStringLiteral(" <span class=\"or\">or</span> ")));
}

} // namespace

QString ShortcutsDlg::cheatsheetHtml(const QList<Command> &commands,
                                     const QString        &title) {
  const auto hasKeys = [](const Command &command) {
    return !command.keys[Schematic].isEmpty() ||
           !command.keys[Symbol].isEmpty();
  };

  // The menus in the order they first appear, as Print lists them.
  QStringList menus;
  for (const Command &command : commands)
    if (hasKeys(command) && !menus.contains(command.menu))
      menus.append(command.menu);

  QString cards;
  for (const QString &menu : menus) {
    QString rows;
    for (const Command &command : commands) {
      if (command.menu != menu || !hasKeys(command)) continue;
      rows += QStringLiteral("<tr><th>%1</th>%2%3</tr>\n")
                  .arg(command.text.toHtmlEscaped(),
                       keysCell(command, Schematic), keysCell(command, Symbol));
    }
    cards += QStringLiteral("<section><h2>%1</h2><table><thead><tr><th></th>"
                            "<td>%2</td><td>%3</td></tr></thead><tbody>\n%4"
                            "</tbody></table></section>\n")
                 .arg(menu.toHtmlEscaped(), tr("Schematic").toHtmlEscaped(),
                      tr("Symbol").toHtmlEscaped(), rows);
  }

  // Plain styles only, nothing fetched: The page is read from %TEMP%.
  static const char *const kStyle = R"(
body { font-family: "Segoe UI", sans-serif; font-size: 10pt; margin: 1.5em;
       color: #222; }
h1 { font-size: 15pt; margin: 0 0 0.2em; }
p.note { color: #666; margin: 0 0 1.2em; }
main { columns: 26em auto; column-gap: 1.5em; }
section { break-inside: avoid; border: 1px solid #ccc; border-radius: 6px;
          padding: 0.5em 0.8em 0.7em; margin: 0 0 1.2em; background: #fafafa; }
h2 { font-size: 11pt; margin: 0.2em 0 0.4em; color: #234; }
table { border-collapse: collapse; width: 100%; }
thead td { font-size: 8.5pt; color: #777; padding-bottom: 0.2em; }
th { text-align: left; font-weight: normal; padding: 0.15em 0.8em 0.15em 0;
     vertical-align: top; width: 100%; min-width: 7em; }
td { padding: 0.15em 0.6em 0.15em 0; vertical-align: top; }
span.k { white-space: nowrap; }
td.none { color: #bbb; }
kbd { font-family: Consolas, "Courier New", monospace; font-size: 9pt;
      border: 1px solid #aaa; border-bottom-width: 2px; border-radius: 3px;
      padding: 0 0.35em; background: #fff; }
span.or { color: #888; font-size: 8.5pt; }
span.changed { color: #c06000; font-weight: bold; cursor: help; }
@media print { body { margin: 0; } section { background: none; } }
)";

  return QStringLiteral(
             "<!DOCTYPE html>\n<html lang=\"en\"><head><meta "
             "charset=\"utf-8\"><title>%1</title><style>%2</style></head>\n"
             "<body><h1>%1</h1><p class=\"note\">%3</p><main>\n%4</main>"
             "</body></html>\n")
      .arg(title.toHtmlEscaped(), QString::fromLatin1(kStyle),
           tr("The shortcuts in effect on %1. A dot marks one changed from "
              "its default; rest the pointer on it to see the default. A dash "
              "marks a command that kind of document doesn't have.")
               .arg(QLocale().toString(QDate::currentDate(),
                                       QLocale::LongFormat))
               .toHtmlEscaped(),
           cards);
}

QList<ShortcutsDlg::Command> ShortcutsDlg::collect(QMenuBar *bar) {
  QList<Command> out;
  QSet<QString>  seen;
  for (QAction *top : bar->actions()) {
    QMenu *menu = QMenu::menuInAction(top);
    if (menu == nullptr) continue;
    collectMenu(menu, cleanText(menu->title()), seen, out);
  }
  return out;
}

ShortcutsDlg::ShortcutsDlg(const QList<Command> &commands,
                           const QString &menuMnemonics, Set startSet,
                           QWidget *parent)
    : QDialog(parent), list(commands), mnemonics(menuMnemonics),
      editSet(startSet) {
  setWindowTitle(tr("Keyboard Shortcuts[*]"));
  setAttribute(Qt::WA_DeleteOnClose);

  for (const Command &command : list) appliedKeys.append(command.keys);
  setWindowFlag(Qt::WindowContextHelpButtonHint, false);
  setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(this);

  // --- The list ---
  filterEdit = new QLineEdit(this);
  filterEdit->setPlaceholderText(
      tr("Filter: part of a command, menu or shortcut"));
  filterEdit->setClearButtonEnabled(true);
  layout->addWidget(filterEdit);

  table = new QTableWidget(0, ColumnCount, this);
  table->setHorizontalHeaderLabels(
      {tr("Menu"), tr("Command"), tr("Schematic"), tr("Symbol")});
  table->horizontalHeaderItem(SchCol)->setToolTip(
      tr("The shortcuts in a schematic"));
  table->horizontalHeaderItem(SymCol)->setToolTip(
      tr("The shortcuts in a symbol"));
  // One cell, so it is plain which shortcut the editor below changes.
  // With single selection, a click on a heading selects nothing: It
  // sorts (headerClicked()).
  table->setSelectionBehavior(QAbstractItemView::SelectItems);
  table->horizontalHeader()->setSectionsClickable(true);
  table->horizontalHeader()->setSortIndicatorShown(false);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->verticalHeader()->setVisible(false);
  // Every column can be resized (Robert, 2026-12-23).  They start at
  // their contents' widths, the command taking what is left -- see the
  // end of the constructor.  The two shortcut columns are never narrower
  // than a few keys.
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setStretchLastSection(false);
  table->horizontalHeader()->setMinimumSectionSize(
      table->fontMetrics().horizontalAdvance(QStringLiteral("Ctrl+Shift+M")));
  layout->addWidget(table, 1);

  // --- The selected command's shortcut ---
  QGroupBox   *editBox = new QGroupBox(tr("Shortcut"), this);
  QVBoxLayout *editLay = new QVBoxLayout(editBox);
  editTitle            = new QLabel(editBox);
  editLay->addWidget(editTitle);

  // Which of the command's two shortcuts is edited.
  QHBoxLayout *slotRow = new QHBoxLayout;
  for (int i = 0; i < 2; ++i) {
    slotButtons[i] = new QRadioButton(editBox);
    slotRow->addWidget(slotButtons[i]);
  }
  slotRow->addStretch(1);
  slotButtons[0]->setChecked(true);
  editLay->addLayout(slotRow);

  QFormLayout *form = new QFormLayout;
  capture           = new QKeySequenceEdit(editBox);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  capture->setMaximumSequenceLength(
      1); // one combination, not a sequence of them
#endif
  capture->setClearButtonEnabled(true);
  capture->setToolTip(tr("Click, then press the combination"));
  form->addRow(tr("Press keys:"), capture);

  QHBoxLayout *byHand = new QHBoxLayout;
  keyCombo            = new QComboBox(editBox);
  keyCombo->addItem(tr("(none)"), 0);
  for (const int key : baseKeys()) keyCombo->addItem(keyName(key), key);
  keyCombo->setMaxVisibleItems(20);
  ctrlBox  = new QCheckBox(tr("Ctrl"), editBox);
  altBox   = new QCheckBox(tr("Alt"), editBox);
  shiftBox = new QCheckBox(tr("Shift"), editBox);
  byHand->addWidget(keyCombo);
  byHand->addWidget(ctrlBox);
  byHand->addWidget(altBox);
  byHand->addWidget(shiftBox);
  byHand->addStretch(1);
  form->addRow(tr("Or key:"), byHand);
  editLay->addLayout(form);

  messageLabel = new QLabel(editBox);
  messageLabel->setWordWrap(true);
  editLay->addWidget(messageLabel);

  QHBoxLayout *editButtons = new QHBoxLayout;
  setButton                = new QPushButton(tr("Set"), editBox);
  clearButton              = new QPushButton(tr("Clear"), editBox);
  resetButton              = new QPushButton(tr("Reset"), editBox);
  setButton->setToolTip(tr("Give the chosen shortcut this combination"));
  clearButton->setToolTip(tr("Take the chosen shortcut away"));
  resetButton->setToolTip(tr("Both shortcuts back to their defaults"));
  editButtons->addWidget(setButton);
  editButtons->addWidget(clearButton);
  editButtons->addWidget(resetButton);
  editButtons->addStretch(1);
  editLay->addLayout(editButtons);
  layout->addWidget(editBox);

  // --- The dialog's own buttons ---
  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply,
      this);
  dlghelp::addHelp(this, buttons, QStringLiteral("shortcuts"));
  applyButton = buttons->button(QDialogButtonBox::Apply);
  applyButton->setToolTip(
      tr("Put the changes into effect, in every QSchEdit window, and keep "
         "this open"));
  QPushButton *resetAll =
      buttons->addButton(tr("Reset All"), QDialogButtonBox::ResetRole);
  QPushButton *printButton =
      buttons->addButton(tr("Print..."), QDialogButtonBox::ActionRole);
  QPushButton *copyButton =
      buttons->addButton(tr("Copy"), QDialogButtonBox::ActionRole);
  resetAll->setToolTip(
      tr("Give every command its default shortcuts again, in both columns"));
  printButton->setToolTip(
      tr("Print the commands that have shortcuts, by menu"));
  copyButton->setToolTip(tr("Copy the commands that have shortcuts, as text"));
  layout->addWidget(buttons);

  fillTable();

  // --- Behavior ---
  connect(filterEdit, &QLineEdit::textChanged, this,
          [this]() { applyFilter(); });
  connect(table->horizontalHeader(), &QHeaderView::sectionClicked, this,
          [this](int column) { headerClicked(column); });
  // The menu and command names are not edited.  Clicking one edits that
  // command in the column used last.
  connect(table, &QTableWidget::currentCellChanged, this,
          [this](int row, int column) {
            if (row >= 0 && column != SchCol && column != SymCol) {
              table->setCurrentCell(row, columnOf(editSet));
              return;
            }
            if (column == SchCol || column == SymCol) editSet = setOf(column);
            loadEditor();
          });
  connect(table, &QTableWidget::cellDoubleClicked, this,
          [this]() { capture->setFocus(); });

  connect(capture, &QKeySequenceEdit::keySequenceChanged, this, [this]() {
    if (syncing) return;
    QKeySequence keys = capture->keySequence();
    if (keys.count() > 1) keys = QKeySequence(keys[0]);
    setPending(keys, true);
  });

  const std::function<void()> fromHand = [this]() {
    if (syncing) return;
    const int key = keyCombo->currentData().toInt();
    if (key == 0) {
      setPending(QKeySequence(), false);
      return;
    }
    Qt::KeyboardModifiers mods;
    if (ctrlBox->isChecked()) mods |= Qt::ControlModifier;
    if (altBox->isChecked()) mods |= Qt::AltModifier;
    if (shiftBox->isChecked()) mods |= Qt::ShiftModifier;
    setPending(QKeySequence(QKeyCombination(mods, static_cast<Qt::Key>(key))),
               false);
  };
  connect(keyCombo, &QComboBox::currentIndexChanged, this, fromHand);
  connect(ctrlBox, &QCheckBox::toggled, this, fromHand);
  connect(altBox, &QCheckBox::toggled, this, fromHand);
  connect(shiftBox, &QCheckBox::toggled, this, fromHand);

  for (int i = 0; i < 2; ++i)
    connect(slotButtons[i], &QRadioButton::toggled, this, [this, i](bool on) {
      if (!on || current < 0) return;
      slot = i;
      setPending(list.at(current).keys[editSet].value(slot), false);
    });
  connect(setButton, &QPushButton::clicked, this,
          [this]() { setSlot(slot, pending); });
  connect(clearButton, &QPushButton::clicked, this,
          [this]() { setSlot(slot, QKeySequence()); });
  connect(resetButton, &QPushButton::clicked, this, [this]() {
    if (current < 0) return;
    setKeys(list.at(current).defaultKeys[editSet]);
  });

  connect(resetAll, &QPushButton::clicked, this, [this]() {
    for (int i = 0; i < list.size(); ++i) {
      list[i].keys = list.at(i).defaultKeys;
      showRow(i);
    }
    loadEditor();
    updtUnapplied();
  });
  connect(printButton, &QPushButton::clicked, this, [this]() { print(); });
  connect(copyButton, &QPushButton::clicked, this, [this]() {
    QGuiApplication::clipboard()->setText(listing(false));
    messageLabel->setText(
        tr("The commands that have shortcuts are on the clipboard."));
  });

  connect(applyButton, &QPushButton::clicked, this, [this]() { apply(); });
  connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
    apply();
    accept();
  });
  connect(buttons, &QDialogButtonBox::rejected, this, [this]() { reject(); });

  if (table->rowCount() > 0) table->setCurrentCell(0, columnOf(editSet));
  loadEditor();
  updtUnapplied();
  resize(860, 680);

  // The columns at their contents' widths, then the room left over --
  // once the window has its size -- to the command.
  table->resizeColumnsToContents();
  QTimer::singleShot(0, this, [this]() {
    int used = 0;
    for (int col = 0; col < ColumnCount; ++col)
      if (col != CommandCol) used += table->columnWidth(col);
    const int room = table->viewport()->width() - used;
    if (room > table->columnWidth(CommandCol))
      table->setColumnWidth(CommandCol, room);
  });
}

QList<ShortcutsDlg::Command> ShortcutsDlg::fixedCommands() {
  QList<Command> fixed;

  // One row per built-in file with a hotkey: "G.qsch: GND, ...".
  constexpr int kShownSymbols = 4;
  for (const SchBuiltIns::Group *group : SchBuiltIns::groups()) {
    if (group == nullptr || group->hotkey.isNull() || group->entries.isEmpty())
      continue;

    QStringList names;
    for (const SchBuiltIns::Entry &entry : group->entries) {
      if (names.size() == kShownSymbols) {
        names << QStringLiteral("...");
        break;
      }
      if (!entry.symbolName.isEmpty() && !names.contains(entry.symbolName))
        names << entry.symbolName;
    }

    const QString file = QFileInfo(group->path).fileName();

    Command command;
    command.menu = tr("Component Hotkeys");
    command.text = names.isEmpty() ? file
                                   : file + QStringLiteral(": ") +
                                         names.join(QStringLiteral(", "));
    // A symbol holds no components.
    command.available = {true, false};
    command.keys[Schematic] =
        command.defaultKeys[Schematic] = {QKeySequence(QString(group->hotkey))};
    command.note = tr("Places the components in %1; pressed again, the next of "
                      "them. Set by the "
                      "file's name: rename the file in the built-ins folder to "
                      "change the key.")
                       .arg(file);
    fixed.append(command);
  }

  // The keys the document view handles itself.
  struct Fixed {
    const char *keys;
    QString     text;
    bool        inSymbols = true;
  };
  const QList<Fixed> keys = {
      {"Del", tr("Delete the selection, or what is under the cursor")},
      {"Esc", tr("Cancel the tool, placement or drag in progress")},
      {"Backspace", tr("Step back through a placement in progress")},
      {";", tr("Make the selected text a comment, or a directive again")},
      {"Ins",
       tr("Switch between insert and overwrite (INS/OVR on the status bar)")},
      {"Ctrl+J", tr("Stuff with Jumper, on a component's right-click menu"),
       false},
  };
  for (const Fixed &key : keys) {
    Command command;
    command.menu = tr("Fixed Keys");
    command.text = key.text;
    command.available = {true, key.inSymbols};
    for (const Set set : {Schematic, Symbol}) {
      if (!command.available[set]) continue;
      command.keys[set] = command.defaultKeys[set] = {
          QKeySequence(QString::fromLatin1(key.keys))};
    }
    command.note = tr("Built into QSchEdit: not changeable.");
    fixed.append(command);
  }

  return fixed;
}

void ShortcutsDlg::fillTable() {
  table->setRowCount(static_cast<int>(list.size()));
  rowOrder.clear();
  for (int row = 0; row < list.size(); ++row) {
    rowOrder.append(row);
    for (int col = 0; col < ColumnCount; ++col)
      table->setItem(row, col, new QTableWidgetItem);
    showRow(row);
  }
}

void ShortcutsDlg::headerClicked(int column) {
  // Ascending, then descending, then menu order again.
  if (column != sortColumn) {
    sortColumn = column;
    sortOrder  = Qt::AscendingOrder;
  } else if (sortOrder == Qt::AscendingOrder) {
    sortOrder = Qt::DescendingOrder;
  } else {
    sortColumn = -1;
  }

  QHeaderView *header = table->horizontalHeader();
  header->setSortIndicatorShown(sortColumn >= 0);
  if (sortColumn >= 0) header->setSortIndicator(sortColumn, sortOrder);
  sortRows();
}

void ShortcutsDlg::sortRows() {
  // What each command shows in the sorted column.  A dash sorts as empty.
  const std::function<QString(int)> sortText = [this](int index) {
    const Command &command = list.at(index);
    switch (sortColumn) {
    case MenuCol:
      return command.menu;
    case CommandCol:
      return command.text;
    default:
      break;
    }
    const Set set = setOf(sortColumn);
    return command.available[set] ? keysText(command.keys[set]) : QString();
  };

  // Menu order first, so a stable sort leaves ties in it.
  QList<int> order;
  for (int index = 0; index < list.size(); ++index) order.append(index);

  if (sortColumn >= 0) {
    QStringList texts;
    for (int index = 0; index < list.size(); ++index)
      texts.append(sortText(index));

    const bool descending = (sortOrder == Qt::DescendingOrder);
    std::stable_sort(order.begin(), order.end(),
                     [&texts, descending](int left, int right) {
                       const QString &a = texts.at(left);
                       const QString &b = texts.at(right);
                       // Empty cells go last, in either order.
                       if (a.isEmpty() != b.isEmpty()) return b.isEmpty();
                       const int compared = a.compare(b, Qt::CaseInsensitive);
                       return descending ? compared > 0 : compared < 0;
                     });
  }

  // The rows' items stay; their text changes, and the selection follows
  // its command.
  const int selected = current;
  rowOrder           = order;
  for (int index = 0; index < list.size(); ++index) showRow(index);
  applyFilter();

  if (selected >= 0) {
    table->setCurrentCell(rowOf(selected), columnOf(editSet));
    table->scrollToItem(table->currentItem());
  }
}

void ShortcutsDlg::showRow(int index) {
  const Command &command = list.at(index);
  const int      row     = rowOf(index);

  table->item(row, MenuCol)->setText(command.menu);
  table->item(row, CommandCol)->setText(command.text);

  const QBrush gray =
      table->palette().brush(QPalette::Disabled, QPalette::Text);

  // A changed shortcut is in bold, with its default in the tooltip.  A
  // command the kind of document does not have shows a dash.
  for (const Set set : {Schematic, Symbol}) {
    QTableWidgetItem *item = table->item(row, columnOf(set));
    if (!command.available[set]) {
      item->setText(QStringLiteral("\u2014"));
      item->setTextAlignment(Qt::AlignCenter);
      item->setForeground(gray);
      item->setToolTip(set == Symbol ? tr("Not in symbols")
                                     : tr("Not in schematics"));
      continue;
    }

    const bool changed = command.keys[set] != command.defaultKeys[set];
    item->setText(keysText(command.keys[set]));
    item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    item->setForeground(table->palette().brush(QPalette::Text));
    QFont font = table->font();
    font.setBold(changed);
    item->setFont(font);
    item->setToolTip(changed
                         ? tr("Default: %1")
                               .arg(command.defaultKeys[set].isEmpty()
                                        ? tr("none")
                                        : keysText(command.defaultKeys[set]))
                         : QString());
  }

  // A read-only row is grayed.  The menu and command cells are reset
  // too: Sorting moves commands between rows.
  for (const int col :
       {static_cast<int>(MenuCol), static_cast<int>(CommandCol)})
    table->item(row, col)->setForeground(
        command.action == nullptr ? gray
                                  : table->palette().brush(QPalette::Text));
  if (command.action == nullptr)
    for (const Set set : {Schematic, Symbol})
      if (command.available[set])
        table->item(row, columnOf(set))->setForeground(gray);
}

void ShortcutsDlg::applyFilter() {
  const QString wanted = filterEdit->text().trimmed();
  for (int row = 0; row < rowOrder.size(); ++row) {
    const Command &command = list.at(rowOrder.at(row));
    const bool     shown =
        wanted.isEmpty() ||
        command.menu.contains(wanted, Qt::CaseInsensitive) ||
        command.text.contains(wanted, Qt::CaseInsensitive) ||
        keysText(command.keys[Schematic])
            .contains(wanted, Qt::CaseInsensitive) ||
        keysText(command.keys[Symbol]).contains(wanted, Qt::CaseInsensitive);
    table->setRowHidden(row, !shown);
  }
}

bool ShortcutsDlg::editable() const {
  return current >= 0 && list.at(current).action != nullptr &&
         list.at(current).available[editSet];
}

void ShortcutsDlg::loadEditor() {
  current          = rowOrder.value(table->currentRow(), -1);
  const bool valid = current >= 0 && current < list.size();
  if (!valid) current = -1;

  // A read-only row or a dash: Shown, not editable.
  const bool canEdit = editable();
  capture->setEnabled(canEdit);
  keyCombo->setEnabled(canEdit);
  ctrlBox->setEnabled(canEdit);
  altBox->setEnabled(canEdit);
  shiftBox->setEnabled(canEdit);

  if (!valid) {
    editTitle->setText(tr("Select a shortcut above."));
    setPending(QKeySequence(), false);
    return;
  }

  // The default under the title, for a command that can be changed.
  const Command &command = list.at(current);
  QString        title =
      tr("For %1 > %2 %3").arg(command.menu, command.text, setName(editSet));
  if (canEdit)
    title += QStringLiteral("\n") +
             tr("Default: %1")
                 .arg(command.defaultKeys[editSet].isEmpty()
                          ? tr("none")
                          : keysText(command.defaultKeys[editSet]));
  editTitle->setText(title);

  showSlots();
  setPending(command.keys[editSet].value(slot), false);
}

void ShortcutsDlg::showSlots() {
  const bool          valid = current >= 0;
  QList<QKeySequence> keys;
  if (valid) keys = list.at(current).keys[editSet];

  for (int i = 0; i < 2; ++i) {
    const QKeySequence key = keys.value(i);
    slotButtons[i]->setText(
        tr("Shortcut %1: %2")
            .arg(i + 1)
            .arg(key.isEmpty() ? tr("none")
                               : key.toString(QKeySequence::NativeText)));
    slotButtons[i]->setEnabled(editable());
  }
}

void ShortcutsDlg::setSlot(int which, const QKeySequence &keys) {
  if (!editable()) return;

  // The two, then the chosen one replaced.  Any beyond two stay until
  // now, then go.
  QList<QKeySequence> now = list.at(current).keys[editSet].mid(0, 2);
  while (now.size() < 2) now.append(QKeySequence());

  const QKeySequence other = now.at(1 - which);
  if (!keys.isEmpty() && keys == other) {
    messageLabel->setText(tr("%1 is already this command's other shortcut.")
                              .arg(keysText({keys})));
    return;
  }
  now[which] = keys;
  now.removeAll(QKeySequence()); // a Shortcut 2 alone moves up

  // Shortcut 1 cleared: The choice follows its key up.
  if (keys.isEmpty() && which == 0 && !now.isEmpty()) {
    slot = 0;
    slotButtons[0]->setChecked(true);
  }
  setKeys(now);
  showSlots();
  setPending(list.at(current).keys[editSet].value(slot), false);
}

void ShortcutsDlg::setPending(const QKeySequence &keys, bool fromCapture) {
  pending = keys;

  // The capture field and the by-hand controls, in step.
  syncing = true;
  if (!fromCapture) capture->setKeySequence(keys);

  int                   key  = 0;
  Qt::KeyboardModifiers mods = Qt::NoModifier;
  if (!keys.isEmpty()) {
    key  = keys[0].key();
    mods = keys[0].keyboardModifiers();
  }

  int index = keyCombo->findData(key);
  if (index < 0) {
    keyCombo->addItem(keyName(key), key);
    index = keyCombo->count() - 1;
  }
  keyCombo->setCurrentIndex(index);
  ctrlBox->setChecked(mods.testFlag(Qt::ControlModifier));
  altBox->setChecked(mods.testFlag(Qt::AltModifier));
  shiftBox->setChecked(mods.testFlag(Qt::ShiftModifier));
  syncing = false;

  const bool valid   = editable();
  bool       refused = false;
  QString    message = valid ? assess(pending, refused) : QString();
  if (current >= 0 && !valid)
    message = list.at(current).available[editSet]
                  ? list.at(current).note
                  : tr("%1 is not a command %2.")
                        .arg(list.at(current).text, setName(editSet));

  messageLabel->setText(message);
  // Red, lighter on a dark palette so it still reads.
  const bool dark =
      messageLabel->palette().color(QPalette::Window).lightness() < 128;
  messageLabel->setStyleSheet(!refused
                                  ? QString()
                                  : (dark ? QStringLiteral("color: #ff7070;")
                                          : QStringLiteral("color: #c00000;")));

  const bool usable = valid && !refused && !pending.isEmpty();
  const QList<QKeySequence>  none;
  const QList<QKeySequence> &keysNow =
      valid ? list.at(current).keys[editSet] : none;
  const QList<QKeySequence> &defaults =
      valid ? list.at(current).defaultKeys[editSet] : none;
  setButton->setEnabled(usable && keysNow.value(slot) != pending);
  clearButton->setEnabled(valid && !keysNow.value(slot).isEmpty());
  resetButton->setEnabled(valid && keysNow != defaults);
}

int ShortcutsDlg::holderOf(const QKeySequence &keys, int except,
                           Set set) const {
  if (keys.isEmpty()) return -1;
  for (int i = 0; i < list.size(); ++i)
    if (i != except && list.at(i).action != nullptr &&
        list.at(i).available[set] && list.at(i).keys[set].contains(keys))
      return i;
  return -1;
}

QString ShortcutsDlg::assess(const QKeySequence &keys, bool &refused) const {
  refused = false;
  if (keys.isEmpty()) return tr("No shortcut.");

  const int                   key  = keys[0].key();
  const Qt::KeyboardModifiers mods = keys[0].keyboardModifiers() & kUsedMods;
  const QString               name = keysText(keys);

  if (key == Qt::Key_unknown || key == Qt::Key_Control || key == Qt::Key_Alt ||
      key == Qt::Key_Shift || key == Qt::Key_Meta) {
    refused = true;
    return tr("Choose a key as well as Ctrl, Alt or Shift.");
  }

  // Without Ctrl or Alt: Shift alone still makes a plain key.
  const bool plain =
      !(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));

  if (plain &&
      (key == Qt::Key_Delete || key == Qt::Key_Escape ||
       key == Qt::Key_Backspace || key == Qt::Key_Semicolon ||
       key == Qt::Key_Insert || key == Qt::Key_Tab || key == Qt::Key_Backtab)) {
    refused = true;
    return key == Qt::Key_Tab || key == Qt::Key_Backtab
               ? tr("%1 moves the keyboard focus.").arg(name)
               : tr("%1 is handled by the document view itself.").arg(name);
  }

  static const QStringList windowsOwn = {
      QStringLiteral("Alt+F4"),        QStringLiteral("Alt+Tab"),
      QStringLiteral("Alt+Shift+Tab"), QStringLiteral("Alt+Esc"),
      QStringLiteral("Ctrl+Esc"),      QStringLiteral("Alt+Space"),
      QStringLiteral("F10"),           QStringLiteral("Shift+F10"),
      QStringLiteral("Ctrl+Alt+Del"),  QStringLiteral("Ctrl+Shift+Esc")};
  for (const QString &own : windowsOwn) {
    if (keys != QKeySequence(own)) continue;
    refused = true;
    return tr("%1 belongs to Windows.").arg(name);
  }

  QStringList notes;

  const int holder = holderOf(keys, current, editSet);
  if (holder >= 0)
    notes << tr("Now a shortcut of %1 > %2 %3. Set asks before "
                "taking it from that command.")
                 .arg(list.at(holder).menu, list.at(holder).text,
                      setName(editSet));

  const bool isLetter = key >= Qt::Key_A && key <= Qt::Key_Z;
  if (plain && key < Qt::Key_Escape) { // the printable keys
    QString note = tr("A plain key: It acts whenever the document has the "
                      "focus and no text is being edited.");
    // As the view checks component hotkeys, which are a schematic's only.
    if (isLetter && mods == Qt::NoModifier && editSet == Schematic) {
      const SchBuiltIns::Group *group = SchBuiltIns::groupForHotkey(QChar(key));
      if (group != nullptr)
        note += QLatin1Char(' ') +
                tr("%1 is also a built-in component hotkey (%2), which this "
                   "command would "
                   "take over.")
                    .arg(QChar(key), QFileInfo(group->path).fileName());
    }
    notes << note;
  }

  if (mods == Qt::AltModifier && isLetter && mnemonics.contains(QChar(key)))
    notes << tr("%1 opens a menu now; that would stop working.").arg(name);

  if (notes.isEmpty()) return tr("%1 is free.").arg(name);
  return notes.join(QLatin1Char(' '));
}

void ShortcutsDlg::setKeys(const QList<QKeySequence> &keys) {
  if (!editable()) return;

  for (const QKeySequence &one : keys) {
    if (list.at(current).keys[editSet].contains(one))
      continue; // already its own

    bool refused = false;
    assess(one, refused);
    if (refused) return;

    const int holder = holderOf(one, current, editSet);
    if (holder < 0) continue;

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, windowTitle(),
        tr("%1 is a shortcut of %2 > %3 %4.\n\nTake it from that command?")
            .arg(keysText(one), list.at(holder).menu, list.at(holder).text,
                 setName(editSet)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    list[holder].keys[editSet].removeAll(one);
    showRow(holder);
  }

  list[current].keys[editSet] = keys;
  showRow(current);
  setPending(keys.value(0), false);
  updtUnapplied();
}

void ShortcutsDlg::setApplyHandler(
    const std::function<void(const QList<Command> &)> &handler) {
  applyHandler = handler;
}

bool ShortcutsDlg::unapplied() const {
  for (int i = 0; i < list.size(); ++i)
    if (list.at(i).keys != appliedKeys.value(i)) return true;
  return false;
}

void ShortcutsDlg::updtUnapplied() {
  const bool pendingChanges = unapplied();
  applyButton->setEnabled(pendingChanges);
  setWindowModified(pendingChanges);
}

void ShortcutsDlg::apply() {
  if (!unapplied()) return;

  if (applyHandler) applyHandler(list);

  appliedKeys.clear();
  for (const Command &command : list) appliedKeys.append(command.keys);
  updtUnapplied();
  messageLabel->setText(tr("Applied."));
}

void ShortcutsDlg::reject() {
  if (unapplied() && !dlghelp::confirmDiscard(this, tr("Keyboard Shortcuts")))
    return;
  QDialog::reject();
}

QString ShortcutsDlg::listing(bool html) const {
  // A command is listed when it has a shortcut in either set.
  const std::function<bool(const Command &)> hasKeys =
      [](const Command &command) {
        return !command.keys[Schematic].isEmpty() ||
               !command.keys[Symbol].isEmpty();
      };

  QString text;
  if (html)
    text += QStringLiteral("<h2>%1</h2>")
                .arg(tr("%1 Keyboard Shortcuts")
                         .arg(QCoreApplication::applicationName())
                         .toHtmlEscaped());
  else
    text += tr("Menu") + QLatin1Char('\t') + tr("Command") + QLatin1Char('\t') +
            tr("Schematic") + QLatin1Char('\t') + tr("Symbol") +
            QLatin1Char('\n');

  // By menu, each menu once, in the order the menus first appear: A
  // menu's commands either side of a submenu stay together.
  QStringList menus;
  for (const Command &command : list)
    if (hasKeys(command) && !menus.contains(command.menu))
      menus.append(command.menu);

  for (const QString &menu : menus) {
    if (html)
      text += QStringLiteral(
                  "<h3>%1</h3><table cellspacing=\"0\" cellpadding=\"3\">"
                  "<tr><th width=\"320\" align=\"left\">%2</th>"
                  "<th width=\"140\" align=\"left\">%3</th>"
                  "<th align=\"left\">%4</th></tr>")
                  .arg(menu.toHtmlEscaped(), tr("Command").toHtmlEscaped(),
                       tr("Schematic").toHtmlEscaped(),
                       tr("Symbol").toHtmlEscaped());

    for (const Command &command : list) {
      if (command.menu != menu || !hasKeys(command)) continue;

      const QString sch = keysText(command.keys[Schematic]);
      const QString sym = keysText(command.keys[Symbol]);
      if (html)
        text += QStringLiteral("<tr><td>%1</td><td><b>%2</b></td>"
                               "<td><b>%3</b></td></tr>")
                    .arg(command.text.toHtmlEscaped(), sch.toHtmlEscaped(),
                         sym.toHtmlEscaped());
      else
        text += command.menu + QLatin1Char('\t') + command.text +
                QLatin1Char('\t') + sch + QLatin1Char('\t') + sym +
                QLatin1Char('\n');
    }

    if (html) text += QStringLiteral("</table>");
  }
  return text;
}

void ShortcutsDlg::print() {
  QPrinter            printer(QPrinter::HighResolution);
  QPrintPreviewDialog preview(&printer, this);
  preview.setWindowTitle(tr("Print Keyboard Shortcuts"));
  dlghelp::setHelpId(&preview, QStringLiteral("shortcuts")); // F1 only

  const QString html = listing(true);
  connect(&preview, &QPrintPreviewDialog::paintRequested, this,
          [html](QPrinter *target) {
            QTextDocument document;
            document.setHtml(html);
            document.print(target);
          });

  preview.exec();
}
