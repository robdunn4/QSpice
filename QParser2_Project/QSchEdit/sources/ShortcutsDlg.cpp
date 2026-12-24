#include "ShortcutsDlg.h"

#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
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
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QTextDocument>
#include <QVBoxLayout>

// Inside the block too: it brings in Qt headers of its own.
#include "DlgHelp.h"
#include "SchBuiltIns.h"

#include <functional>

namespace {

enum Column { MenuCol, CommandCol, KeysCol, DefaultCol, ColumnCount };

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

void collectMenu(QMenu *menu, const QString &path,
                 const QHash<QString, QList<QKeySequence>> &defaults,
                 QSet<QString> &seen, QList<ShortcutsDlg::Command> &out) {
  for (QAction *act : menu->actions()) {
    if (act->isSeparator()) continue;

    if (QMenu *sub = QMenu::menuInAction(act); sub != nullptr) {
      collectMenu(sub, path + QStringLiteral(" > ") + cleanText(sub->title()),
                  defaults, seen, out);
      continue;
    }

    const QString id = act->objectName();
    if (id.isEmpty() || seen.contains(id)) continue;
    seen.insert(id);

    ShortcutsDlg::Command command;
    command.action      = act;
    command.id          = id;
    command.menu        = path;
    command.text        = cleanText(act->text());
    command.defaultKeys = defaults.value(id, act->shortcuts());
    command.keys        = act->shortcuts();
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

QList<ShortcutsDlg::Command>
ShortcutsDlg::collect(QMenuBar                                  *bar,
                      const QHash<QString, QList<QKeySequence>> &defaults) {
  QList<Command> out;
  QSet<QString>  seen;
  for (QAction *top : bar->actions()) {
    QMenu *menu = QMenu::menuInAction(top);
    if (menu == nullptr) continue;
    collectMenu(menu, cleanText(menu->title()), defaults, seen, out);
  }
  return out;
}

ShortcutsDlg::ShortcutsDlg(const QList<Command> &commands,
                           const QString &menuMnemonics, QWidget *parent)
    : QDialog(parent), list(commands), mnemonics(menuMnemonics) {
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
      {tr("Menu"), tr("Command"), tr("Shortcut"), tr("Default")});
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->verticalHeader()->setVisible(false);
  // The command takes what is left; the rest fit their contents.
  table->horizontalHeader()->setSectionResizeMode(
      QHeaderView::ResizeToContents);
  table->horizontalHeader()->setSectionResizeMode(CommandCol,
                                                  QHeaderView::Stretch);
  layout->addWidget(table, 1);

  // --- The selected command's shortcut ---
  QGroupBox   *editBox = new QGroupBox(tr("Shortcut"), this);
  QVBoxLayout *editLay = new QVBoxLayout(editBox);
  editTitle            = new QLabel(editBox);
  editLay->addWidget(editTitle);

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
  assignButton             = new QPushButton(tr("Assign"), editBox);
  addButton                = new QPushButton(tr("Add"), editBox);
  clearButton              = new QPushButton(tr("Clear"), editBox);
  resetButton              = new QPushButton(tr("Reset"), editBox);
  assignButton->setToolTip(
      tr("Make the combination above this command's only shortcut"));
  addButton->setToolTip(
      tr("Add the combination above to this command's shortcuts"));
  clearButton->setToolTip(tr("Take this command's shortcut away"));
  resetButton->setToolTip(tr("Give this command its default shortcut again"));
  editButtons->addWidget(assignButton);
  editButtons->addWidget(addButton);
  editButtons->addWidget(clearButton);
  editButtons->addWidget(resetButton);
  editButtons->addStretch(1);
  editLay->addLayout(editButtons);
  layout->addWidget(editBox);

  // --- The dialog's own buttons ---
  QDialogButtonBox *buttons =
      new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Apply |
                               QDialogButtonBox::Cancel,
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
  resetAll->setToolTip(tr("Give every command its default shortcut again"));
  printButton->setToolTip(
      tr("Print the commands that have shortcuts, by menu"));
  copyButton->setToolTip(tr("Copy the commands that have shortcuts, as text"));
  layout->addWidget(buttons);

  fillTable();

  // --- Behavior ---
  connect(filterEdit, &QLineEdit::textChanged, this,
          [this]() { applyFilter(); });
  connect(table, &QTableWidget::currentCellChanged, this,
          [this]() { loadEditor(); });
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

  connect(assignButton, &QPushButton::clicked, this,
          [this]() { setKeys({pending}); });
  connect(addButton, &QPushButton::clicked, this, [this]() {
    if (current < 0) return;
    QList<QKeySequence> keys = list.at(current).keys;
    keys.append(pending);
    setKeys(keys);
  });
  connect(clearButton, &QPushButton::clicked, this, [this]() { setKeys({}); });
  connect(resetButton, &QPushButton::clicked, this, [this]() {
    if (current < 0) return;
    setKeys(list.at(current).defaultKeys);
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

  if (table->rowCount() > 0) table->setCurrentCell(0, CommandCol);
  loadEditor();
  updtUnapplied();
  resize(760, 640);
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
    command.keys = command.defaultKeys = {QKeySequence(QString(group->hotkey))};
    command.note = tr("Places the components in %1; pressed again, the next of "
                      "them. Set by the "
                      "file's name: rename the file in the built-ins folder to "
                      "change the key.")
                       .arg(file);
    fixed.append(command);
  }

  // The keys the schematic view handles itself.
  struct Fixed {
    const char *keys;
    QString     text;
  };
  const QList<Fixed> keys = {
      {"Del", tr("Delete the selection, or what is under the cursor")},
      {"Esc", tr("Cancel the tool, placement or drag in progress")},
      {"Backspace", tr("Step back through a placement in progress")},
      {";", tr("Make the selected text a comment, or a directive again")},
      {"Ins",
       tr("Switch between insert and overwrite (INS/OVR on the status bar)")},
      {"Ctrl+J", tr("Stuff with Jumper, on a component's right-click menu")},
  };
  for (const Fixed &key : keys) {
    Command command;
    command.menu = tr("Fixed Keys");
    command.text = key.text;
    command.keys =
        command.defaultKeys = {QKeySequence(QString::fromLatin1(key.keys))};
    command.note            = tr("Built into QSchEdit: not changeable.");
    fixed.append(command);
  }

  return fixed;
}

void ShortcutsDlg::fillTable() {
  table->setRowCount(static_cast<int>(list.size()));
  for (int row = 0; row < list.size(); ++row) {
    for (int col = 0; col < ColumnCount; ++col)
      table->setItem(row, col, new QTableWidgetItem);
    showRow(row);
  }
}

void ShortcutsDlg::showRow(int row) {
  const Command &command = list.at(row);

  table->item(row, MenuCol)->setText(command.menu);
  table->item(row, CommandCol)->setText(command.text);
  table->item(row, KeysCol)->setText(keysText(command.keys));
  table->item(row, DefaultCol)->setText(keysText(command.defaultKeys));

  // A changed shortcut in bold; a read-only row grayed.
  QFont font = table->font();
  font.setBold(command.keys != command.defaultKeys);
  table->item(row, KeysCol)->setFont(font);

  if (command.action == nullptr) {
    const QBrush gray =
        table->palette().brush(QPalette::Disabled, QPalette::Text);
    for (int col = 0; col < ColumnCount; ++col)
      table->item(row, col)->setForeground(gray);
  }
}

void ShortcutsDlg::applyFilter() {
  const QString wanted = filterEdit->text().trimmed();
  for (int row = 0; row < list.size(); ++row) {
    const Command &command = list.at(row);
    const bool     shown =
        wanted.isEmpty() ||
        command.menu.contains(wanted, Qt::CaseInsensitive) ||
        command.text.contains(wanted, Qt::CaseInsensitive) ||
        keysText(command.keys).contains(wanted, Qt::CaseInsensitive);
    table->setRowHidden(row, !shown);
  }
}

void ShortcutsDlg::loadEditor() {
  current          = table->currentRow();
  const bool valid = current >= 0 && current < list.size();
  if (!valid) current = -1;

  // A read-only row: shown, not editable.
  const bool editable = valid && list.at(current).action != nullptr;
  capture->setEnabled(editable);
  keyCombo->setEnabled(editable);
  ctrlBox->setEnabled(editable);
  altBox->setEnabled(editable);
  shiftBox->setEnabled(editable);

  editTitle->setText(
      valid
          ? tr("For %1 > %2").arg(list.at(current).menu, list.at(current).text)
          : tr("Select a command above."));

  setPending(valid ? list.at(current).keys.value(0) : QKeySequence(), false);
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

  const bool valid   = current >= 0 && list.at(current).action != nullptr;
  bool       refused = false;
  QString    message = valid ? assess(pending, refused) : QString();
  if (current >= 0 && !valid) message = list.at(current).note;

  messageLabel->setText(message);
  messageLabel->setStyleSheet(refused ? QStringLiteral("color: #c00000;")
                                      : QString());

  const bool usable = valid && !refused && !pending.isEmpty();
  assignButton->setEnabled(usable && list.at(current).keys !=
                                         QList<QKeySequence>{pending});
  addButton->setEnabled(usable && !list.at(current).keys.isEmpty() &&
                        !list.at(current).keys.contains(pending));
  clearButton->setEnabled(valid && !list.at(current).keys.isEmpty());
  resetButton->setEnabled(valid && list.at(current).keys !=
                                       list.at(current).defaultKeys);
}

int ShortcutsDlg::holderOf(const QKeySequence &keys, int except) const {
  if (keys.isEmpty()) return -1;
  for (int i = 0; i < list.size(); ++i)
    if (i != except && list.at(i).action != nullptr &&
        list.at(i).keys.contains(keys))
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
               : tr("%1 is handled by the schematic view itself.").arg(name);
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

  const int holder = holderOf(keys, current);
  if (holder >= 0)
    notes << tr("Now a shortcut of %1 > %2: Assign or Add asks before taking "
                "it from that "
                "command.")
                 .arg(list.at(holder).menu, list.at(holder).text);

  const bool isLetter = key >= Qt::Key_A && key <= Qt::Key_Z;
  if (plain && key < Qt::Key_Escape) { // the printable keys
    QString note = tr(
        "A plain key: it acts whenever the schematic has the focus and no text "
        "is being edited.");
    if (isLetter &&
        mods == Qt::NoModifier) { // as the view checks component hotkeys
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
  if (current < 0 || list.at(current).action == nullptr) return;

  for (const QKeySequence &one : keys) {
    if (list.at(current).keys.contains(one)) continue; // already its own

    bool refused = false;
    assess(one, refused);
    if (refused) return;

    const int holder = holderOf(one, current);
    if (holder < 0) continue;

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, windowTitle(),
        tr("%1 is a shortcut of %2 > %3.\n\nTake it from that command?")
            .arg(keysText(one), list.at(holder).menu, list.at(holder).text),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    list[holder].keys.removeAll(one);
    showRow(holder);
  }

  list[current].keys = keys;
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
  if (unapplied()) {
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("Keyboard Shortcuts"),
        tr("Some changes have not been applied.\n\nApply them?"),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
        QMessageBox::Yes);
    if (answer == QMessageBox::Cancel) return;
    if (answer == QMessageBox::Yes) apply();
  }
  QDialog::reject();
}

QString ShortcutsDlg::listing(bool html) const {
  QString text;
  if (html)
    text += QStringLiteral("<h2>%1</h2>")
                .arg(tr("%1 Keyboard Shortcuts")
                         .arg(QCoreApplication::applicationName())
                         .toHtmlEscaped());

  // By menu, each menu once, in the order the menus first appear: a
  // menu's commands either side of a submenu stay together.
  QStringList menus;
  for (const Command &command : list)
    if (!command.keys.isEmpty() && !menus.contains(command.menu))
      menus.append(command.menu);

  for (const QString &menu : menus) {
    if (html)
      text += QStringLiteral(
                  "<h3>%1</h3><table cellspacing=\"0\" cellpadding=\"3\">")
                  .arg(menu.toHtmlEscaped());

    for (const Command &command : list) {
      if (command.menu != menu || command.keys.isEmpty()) continue;

      if (html)
        text += QStringLiteral(
                    "<tr><td width=\"320\">%1</td><td><b>%2</b></td></tr>")
                    .arg(command.text.toHtmlEscaped(),
                         keysText(command.keys).toHtmlEscaped());
      else
        text += command.menu + QLatin1Char('\t') + command.text +
                QLatin1Char('\t') + keysText(command.keys) + QLatin1Char('\n');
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
