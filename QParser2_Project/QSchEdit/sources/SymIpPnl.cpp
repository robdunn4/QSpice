#include "SymIpPnl.h"

#include <QApplication>
#include <QClipboard>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QShowEvent>
#include <QSplitter>
#include <QStyle>
#include <QStyleFactory>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>

#include <QSpicePrefs.h>
#include <SchItemBase.h>
#include <SchRecordRules.h>

#include "SchBuiltIns.h"
#include "SchClpbrd.h"
#include "SchOmittedDlg.h"
#include "SymFolders.h"
#include "SymPreview.h"
#include "UserSymDirsDlg.h"

// NodePtr travels through QVariant to tag each leaf with the component
// it stands for.
Q_DECLARE_METATYPE(NodePtr)

using sch::render::SchItemBase;

namespace {

// The component subtree a leaf stands for, smuggled through the item's
// user data.
//
// Held as a raw node pointer wrapped in a QVariant: the library owns
// the nodes and outlives the panel, and the alternative -- an index
// pair into the library -- would go stale the moment the library is
// reloaded, which is precisely when the tree is rebuilt anyway.
constexpr int kNodeRole = Qt::UserRole + 1;

// On a user folder's branch: the folder's path as listed, which is how
// Remove finds it in the list. Absent on every other item.
constexpr int kDirPathRole = Qt::UserRole + 2;

// On a folder's leaf: the file's name, without its extension.
constexpr int kFileNameRole = Qt::UserRole + 3;

NodePtr nodeOf(const QTreeWidgetItem *item) {
  if (item == nullptr) return nullptr;

  const QVariant data = item->data(0, kNodeRole);
  if (!data.isValid()) return nullptr;

  return data.value<NodePtr>();
}

// A tree that can start a symbol DRAG.
//
// Subclassed rather than configured, because the payload has to be the
// .qsch text of the component -- the same format the clipboard uses --
// and that means overriding mimeData(). No meta-object needed: no
// signals, no slots.
class SymTree : public QTreeWidget {
public:
  explicit SymTree(QWidget *parent = nullptr) : QTreeWidget(parent) {
    setDragEnabled(true);
    setDragDropMode(QAbstractItemView::DragOnly);
  }

protected:
  QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override {
    // Only LEAVES carry a component; dragging a group would mean
    // nothing, so it produces no payload and no drag starts.
    if (items.isEmpty()) return nullptr;

    const NodePtr node = nodeOf(items.first());
    if (node == nullptr) return nullptr;

    const QByteArray payload = SchClpbrd::payloadFor(node);
    if (payload.isEmpty()) return nullptr;

    QMimeData *mime = new QMimeData();
    mime->setData(QString::fromLatin1(SchClpbrd::mimeType()), payload);
    mime->setText(QString::fromLatin1(payload));

    // A .sch: its designators are kept where free, not renumbered.
    if (node->getEnumID() == QPI::SCH)
      mime->setData(QString::fromLatin1(SchClpbrd::snippetMimeType()),
                    QByteArray("1"));

    return mime;
  }
};

} // namespace

SymIpPnl::SymIpPnl(QWidget *parent) : QWidget(parent) {
  qRegisterMetaType<NodePtr>("NodePtr");

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(2);

  // The filter box, above the tree (Robert, 2026-12-16).
  filter_ = new QLineEdit(this);
  filter_->setPlaceholderText(tr("Filter symbols"));
  filter_->setClearButtonEnabled(true);
  filter_->setToolTip(
      tr("Shows only the symbols whose name holds this text. Enter places "
         "the selected one; Esc clears the box."));
  filter_->installEventFilter(this);
  // No leading spaces (Robert, 2026-12-16): Typed or pasted, they are
  // dropped as they arrive.
  connect(filter_, &QLineEdit::textEdited, this, [this](const QString &text) {
    qsizetype lead = 0;
    while (lead < text.size() && text.at(lead).isSpace()) ++lead;
    if (lead == 0) return;

    const int cursor = filter_->cursorPosition();
    filter_->setText(text.mid(lead));
    filter_->setCursorPosition(qMax(0, cursor - static_cast<int>(lead)));
  });
  connect(filter_, &QLineEdit::textChanged, this, &SymIpPnl::applyFilter);
  layout->addWidget(filter_);

  // A SPLITTER, as in QSpice: how much room the preview deserves
  // depends on the symbol and on what the user is doing, so it is
  // theirs to decide.
  QSplitter *splitter = new QSplitter(Qt::Vertical, this);
  splitter_           = splitter;

  tree_ = new SymTree(splitter);
  tree_->setHeaderHidden(true);

  // A horizontal scrollbar when a row is wider than the pane, as in
  // QSpice. By default the one column stretches to the pane's width, so
  // long rows were elided and there was never anything to scroll.
  // Sized to its contents instead -- the rows on show, so collapsed
  // folders cost nothing -- and scrolled by pixel, not by column.
  tree_->header()->setStretchLastSection(false);
  tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  tree_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);

  // +/- boxes with connecting lines, as QSpice's browser has, rather
  // than the arrows of the application's own style.
  //
  // Applied to the TREE only: the classic Windows style draws its
  // branches that way, but it would look dated across the rest of the
  // application. The style is parented to the tree because setStyle()
  // does not take ownership.
  if (QStyle *classic = QStyleFactory::create(QStringLiteral("Windows"))) {
    classic->setParent(tree_);
    tree_->setStyle(classic);
  }

  tree_->setRootIsDecorated(true);
  tree_->setSelectionMode(QAbstractItemView::SingleSelection);

  preview_ = new SymPreview(splitter);

  splitter->addWidget(tree_);
  splitter->addWidget(preview_);
  // The preview starts SQUARE (sizePreviewSquare(), on first show); the
  // split is not saved between runs. Afterwards the tree takes any change
  // in the panel's height, so the preview keeps the size it was given.
  splitter->setStretchFactor(0, 1);
  splitter->setStretchFactor(1, 0);

  layout->addWidget(splitter);

  // Enough preview to recognize a symbol by, so the splitter cannot be
  // dragged until it vanishes -- a zero-height preview looks exactly like
  // a missing one.
  constexpr int kMinPreviewHeight = 80;
  preview_->setMinimumHeight(kMinPreviewHeight);

  connect(tree_, &QTreeWidget::itemSelectionChanged, this,
          &SymIpPnl::onSelectionChanged);
  connect(tree_, &QTreeWidget::itemActivated, this, &SymIpPnl::onItemActivated);

  tree_->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(tree_, &QWidget::customContextMenuRequested, this,
          &SymIpPnl::onContextMenu);

  reload();
}

void SymIpPnl::setZoomActions(QAction *fit, QAction *in, QAction *out) {
  if (preview_ != nullptr) preview_->setZoomActions(fit, in, out);
}

SymPreview *SymIpPnl::hoveredPreview() const {
  if (preview_ == nullptr || !preview_->isVisible()) return nullptr;
  return preview_->underMouse() ? preview_ : nullptr;
}

void SymIpPnl::showEvent(QShowEvent *event) {
  QWidget::showEvent(event);

  if (previewSized_) return;
  previewSized_ = true;

  // Deferred: on the first show the dock may not have its final size yet
  // -- a restored layout is applied around this point.
  QTimer::singleShot(0, this, [this]() { sizePreviewSquare(); });
}

void SymIpPnl::sizePreviewSquare() {
  if (splitter_ == nullptr || tree_ == nullptr || preview_ == nullptr) return;

  const int total = splitter_->height() - splitter_->handleWidth();
  const int width = preview_->width();
  if (total <= 0 || width <= 0) return;

  // As tall as it is wide, but the tree keeps at least its minimum, and
  // the preview never goes below its own.
  const int treeMin = std::max(tree_->minimumSizeHint().height(), 0);
  int       preview = std::min(width, total - treeMin);
  preview           = std::max(preview, preview_->minimumHeight());
  preview           = std::min(preview, total);

  splitter_->setSizes({total - preview, preview});
}

void SymIpPnl::reload() {
  tree_->clear();
  preview_->clearPreview();

  QTreeWidgetItem *root = new QTreeWidgetItem(tree_);
  root->setText(0, tr("Symbols & IP"));
  root->setExpanded(true);

  addBuiltIns(root);
  addInstalled(root);
  addUser(root);

  if (filter_ != nullptr && !filter_->text().isEmpty())
    applyFilter(filter_->text());
}

void SymIpPnl::applyFilter(const QString &text) {
  QTreeWidgetItem *root = tree_->topLevelItem(0);
  if (root == nullptr) return;

  const QString needle = text.trimmed();
  tree_->setUpdatesEnabled(false);

  if (needle.isEmpty()) {
    // Everything shown again, collapsed below the root as reload()
    // builds it, the selection kept in view.
    QList<QTreeWidgetItem *> pending = {root};
    while (!pending.isEmpty()) {
      QTreeWidgetItem *item = pending.takeLast();
      item->setHidden(false);
      if (item != root) item->setExpanded(false);
      for (int i = 0; i < item->childCount(); ++i)
        pending.append(item->child(i));
    }
    root->setExpanded(true);
    tree_->setUpdatesEnabled(true);
    if (QTreeWidgetItem *current = tree_->currentItem())
      tree_->scrollToItem(current);
    return;
  }

  filterItem(root, needle);
  root->setHidden(false);
  root->setExpanded(true);
  tree_->setUpdatesEnabled(true);

  // The first match selected, so the preview shows it.
  for (QTreeWidgetItemIterator it(tree_); *it != nullptr; ++it) {
    QTreeWidgetItem *item = *it;
    if (item->isHidden() || nodeOf(item) == nullptr) continue;
    tree_->setCurrentItem(item);
    tree_->scrollToItem(item);
    return;
  }
  tree_->setCurrentItem(nullptr);
  preview_->clearPreview();
}

bool SymIpPnl::filterItem(QTreeWidgetItem *item, const QString &text) {
  if (nodeOf(item) != nullptr) {
    const bool match = item->text(0).contains(text, Qt::CaseInsensitive);
    item->setHidden(!match);
    return match;
  }

  bool any = false;
  for (int i = 0; i < item->childCount(); ++i)
    if (filterItem(item->child(i), text)) any = true;
  item->setHidden(!any);
  item->setExpanded(any);
  return any;
}

bool SymIpPnl::eventFilter(QObject *watched, QEvent *event) {
  if (watched != filter_ || event->type() != QEvent::KeyPress)
    return QWidget::eventFilter(watched, event);

  const QKeyEvent *key = static_cast<const QKeyEvent *>(event);
  switch (key->key()) {
  case Qt::Key_Escape:
    if (filter_->text().isEmpty()) break;
    filter_->clear();
    return true;
  case Qt::Key_Return:
  case Qt::Key_Enter:
    onItemActivated(tree_->currentItem(), 0);
    return true;
  case Qt::Key_Down:
    tree_->setFocus();
    return true;
  default:
    break;
  }
  return QWidget::eventFilter(watched, event);
}

void SymIpPnl::addBuiltIns(QTreeWidgetItem *root) {
  QTreeWidgetItem *builtIns = new QTreeWidgetItem(root);
  builtIns->setText(0, tr("Builtin Symbols (Native Devices)"));
  // Collapsed, as every branch below the root starts (Robert,
  // 2026-10-24): open/closed state is not saved between runs.

  // Sorted by the text each child will SHOW, containers and flattened
  // leaves together -- so "I - Current Source" files under I, among the
  // lettered groups, rather than all leaves trailing after them.
  //
  // Done here rather than with sortChildren(), which sorts every
  // descendant too and would reorder the symbols inside each group.
  // Those are in LAYOUT order on purpose -- see SchBuiltIns::load().
  const auto shownText = [](const SchBuiltIns::Group *group) {
    return (group->entries.size() == 1)
               ? QStringLiteral("%1 - %2").arg(
                     group->name, group->entries.first().displayName())
               : group->name;
  };

  QList<const SchBuiltIns::Group *> ordered;
  for (const SchBuiltIns::Group *group : SchBuiltIns::groups())
    if (group != nullptr && !group->entries.isEmpty()) ordered.append(group);

  std::stable_sort(
      ordered.begin(), ordered.end(),
      [&shownText](const SchBuiltIns::Group *a, const SchBuiltIns::Group *b) {
        return QString::compare(shownText(a), shownText(b),
                                Qt::CaseInsensitive) < 0;
      });

  for (const SchBuiltIns::Group *group : ordered) {

    // A group with ONE symbol is flattened into a single leaf, named
    // "Group - Symbol". Expanding a node to find exactly one thing inside
    // is a click that tells the user nothing.
    if (group->entries.size() == 1) {
      const SchBuiltIns::Entry &entry = group->entries.first();

      QTreeWidgetItem *leaf = new QTreeWidgetItem(builtIns);
      leaf->setText(0, shownText(group));
      leaf->setData(0, kNodeRole, QVariant::fromValue(entry.element));
      continue;
    }

    QTreeWidgetItem *groupItem = new QTreeWidgetItem(builtIns);

    // Just the name: R for R.qsch, whatever its key.
    groupItem->setText(0, group->name);

    for (const SchBuiltIns::Entry &entry : group->entries) {
      QTreeWidgetItem *entryItem = new QTreeWidgetItem(groupItem);
      entryItem->setText(0, entry.displayName());
      entryItem->setData(0, kNodeRole, QVariant::fromValue(entry.element));
    }
  }
}

void SymIpPnl::addFolderItems(QTreeWidgetItem          *parent,
                              const SymFolders::Folder &folder) {
  // The tree mirrors the folders on disk: the files at this level first,
  // then the subfolders, as branches. Collapsed throughout -- these sets
  // are large, and opening one would push everything below it off the
  // pane.
  for (const SymFolders::Entry &entry : folder.entries) {
    QTreeWidgetItem *leaf = new QTreeWidgetItem(parent);
    leaf->setText(0, entry.displayName());

    // The same role as a built-in leaf, so preview, drag and activation
    // all work without knowing where the entry came from -- a .sch
    // included: its element is the schematic's root, which they place
    // whole.
    leaf->setData(0, kNodeRole, QVariant::fromValue(entry.element));
    leaf->setData(0, kFileNameRole, entry.fileName);
  }

  for (const SymFolders::Folder &sub : folder.subfolders) {
    QTreeWidgetItem *subItem = new QTreeWidgetItem(parent);
    subItem->setText(0, sub.name);
    addFolderItems(subItem, sub);
  }
}

void SymIpPnl::addInstalled(QTreeWidgetItem *root) {
  // The installation's folders, in [SymbolBrowser] order, each a branch
  // under the root.
  for (const SymFolders::Folder &folder : SymFolders::installed()) {
    QTreeWidgetItem *folderItem = new QTreeWidgetItem(root);
    folderItem->setText(0, folder.name);
    folderItem->setToolTip(0, QDir::toNativeSeparators(folder.path));
    addFolderItems(folderItem, folder);
  }
}

void SymIpPnl::addUser(QTreeWidgetItem *root) {
  // Each user folder is a branch of its own, AFTER everything that does
  // not come from UserSymbolDirectories, in registry order -- as QSpice
  // lists them. Read like every other folder: the tree below mirrors
  // its subfolders. An empty folder still gets its branch: the user added it,
  // and it should be visible to be removed again.
  //
  // A folder that does not exist is shown DISABLED -- grayed and italic
  // -- but stays selectable, since selecting its branch is how it is
  // removed.
  for (const SymFolders::Folder &folder : SymFolders::user()) {
    QTreeWidgetItem *folderItem = new QTreeWidgetItem(root);
    folderItem->setText(0, folder.name);
    folderItem->setData(0, kDirPathRole, folder.path);
    folderItem->setToolTip(0, QDir::toNativeSeparators(folder.path));

    if (folder.missing) {
      folderItem->setForeground(
          0, palette().brush(QPalette::Disabled, QPalette::Text));

      QFont font = folderItem->font(0);
      font.setItalic(true);
      folderItem->setFont(0, font);

      folderItem->setToolTip(
          0, tr("%1 (not found)").arg(QDir::toNativeSeparators(folder.path)));
    }

    addFolderItems(folderItem, folder);
  }
}

void SymIpPnl::onSelectionChanged() {
  const QList<QTreeWidgetItem *> selected = tree_->selectedItems();

  // Only LEAVES have a symbol to show. Selecting a group clears the
  // preview rather than leaving the previous symbol on screen, which
  // would misrepresent what is selected.
  if (selected.isEmpty()) {
    preview_->clearPreview();
    return;
  }

  preview_->showComponent(nodeOf(selected.first()));
}

void SymIpPnl::onItemActivated(QTreeWidgetItem *item, int) {
  const NodePtr node = nodeOf(item);
  if (node == nullptr) return;

  emit insertRequested(node);
}

void SymIpPnl::onContextMenu(const QPoint &pos) {
  // A right-click selects what it lands on first, so the menu always
  // acts on what the user can see is selected.
  QTreeWidgetItem *item = tree_->itemAt(pos);
  if (item != nullptr) tree_->setCurrentItem(item);

  const NodePtr node = nodeOf(item);
  const QString dirPath =
      (item != nullptr) ? item->data(0, kDirPathRole).toString() : QString();

  QMenu menu(this);

  // On a SYMBOL.
  QAction *actPlace = menu.addAction(tr("&Place on Schematic"));
  QAction *actCopy  = menu.addAction(tr("&Copy to Clipboard"));
  menu.addSeparator();
  QAction *actOpenEdit  = menu.addAction(tr("&Open Copy && Edit"));
  QAction *actOpenAscii = menu.addAction(tr("Open Copy as &Text"));
  menu.addSeparator();

  // On the user's folders.
  QAction *actAddDir = menu.addAction(style()->standardIcon(QStyle::SP_DirIcon),
                                      tr("A&dd Symbol Directory"));
  QAction *actRemoveDir =
      menu.addAction(style()->standardIcon(QStyle::SP_TrashIcon),
                     tr("&Remove Symbol Directory"));
  QAction *actEditDirs = menu.addAction(tr("&Edit User Directories"));
  menu.addSeparator();

  // After a file in the built-ins folder is added, changed, or removed.
  QAction *actReloadBuiltIns = menu.addAction(tr("Reload &Built-ins"));

  const bool isSymbol = (node != nullptr);
  actPlace->setEnabled(isSymbol);
  actCopy->setEnabled(isSymbol);
  // A symbol's, not a whole schematic's (a .sch from a symbol folder).
  const bool hasSymbol = isSymbol && node->getEnumID() == QPI::COMP &&
                         node->findFirstOf(QPI::SYM) != nullptr;
  actOpenEdit->setEnabled(hasSymbol);
  actOpenAscii->setEnabled(hasSymbol);

  // Only with a user folder's own branch selected.
  actRemoveDir->setEnabled(!dirPath.isEmpty());

  connect(actPlace, &QAction::triggered, this,
          [this, node]() { emit insertRequested(node); });
  connect(actCopy, &QAction::triggered, this,
          [this, node]() { copyToClpbrd(node); });
  const QString fileName =
      (item != nullptr) ? item->data(0, kFileNameRole).toString() : QString();
  connect(actOpenEdit, &QAction::triggered, this, [this, node, fileName]() {
    emit openCopyRequested(node, fileName, false);
  });
  connect(actOpenAscii, &QAction::triggered, this, [this, node, fileName]() {
    emit openCopyRequested(node, fileName, true);
  });
  connect(actAddDir, &QAction::triggered, this, [this]() { addSymbolDir(); });
  connect(actRemoveDir, &QAction::triggered, this,
          [this, dirPath]() { removeSymbolDir(dirPath); });
  connect(actEditDirs, &QAction::triggered, this,
          [this]() { editSymbolDirs(); });
  connect(actReloadBuiltIns, &QAction::triggered, this,
          [this]() { emit reloadBuiltInsRequested(); });

  menu.exec(tree_->viewport()->mapToGlobal(pos));
}

void SymIpPnl::copyToClpbrd(const NodePtr &component) {
  // The same payload a drag carries, so pasting it into a schematic --
  // ours or QSpice's -- behaves exactly like dropping it there.
  const QByteArray payload = SchClpbrd::payloadFor(component);
  if (payload.isEmpty()) return;

  QMimeData *mime = new QMimeData();
  mime->setData(QString::fromLatin1(SchClpbrd::mimeType()), payload);
  mime->setText(QString::fromLatin1(payload));

  QApplication::clipboard()->setMimeData(mime);
}

void SymIpPnl::addSymbolDir() {
  const QString dir = QFileDialog::getExistingDirectory(
      this, tr("Add Symbol Directory"), QString());
  if (dir.isEmpty()) return; // canceled

  QStringList dirs = sch::link::prefs::userSymbolDirectories();

  // No duplicates: a folder already listed is refused, not added twice.
  for (const QString &existing : dirs) {
    if (!sch::link::prefs::sameDirectory(existing, dir)) continue;

    QMessageBox::information(this, tr("Add Symbol Directory"),
                             tr("That folder is already listed:\n%1")
                                 .arg(QDir::toNativeSeparators(dir)));
    return;
  }

  dirs.append(QDir::toNativeSeparators(dir));
  applyUserDirs(dirs);
}

void SymIpPnl::removeSymbolDir(const QString &path) {
  if (path.isEmpty()) return;

  QStringList dirs = sch::link::prefs::userSymbolDirectories();
  dirs.removeIf([&path](const QString &dir) {
    return sch::link::prefs::sameDirectory(dir, path);
  });

  applyUserDirs(dirs);
}

void SymIpPnl::editSymbolDirs() {
  UserSymDirsDlg dlg(sch::link::prefs::userSymbolDirectories(), this);
  if (dlg.exec() != QDialog::Accepted) return;

  applyUserDirs(dlg.dirs());
}

void SymIpPnl::applyUserDirs(const QStringList &dirs) {
  // In use at once; saved by the window (userSymbolDirsChanged()).
  const QString text = sch::link::prefs::userSymbolDirectoriesText(dirs);
  sch::link::prefs::useValue(QStringLiteral("UserSymbolDirectories"), text);

  const QStringList problems =
      SymFolders::loadUser(sch::link::prefs::userSymbolDirectories());
  for (const QString &problem : problems) qWarning().noquote() << problem;

  reload();

  // Records left out of the newly loaded symbols (SchRecordRules).
  SchOmittedDlg::warnLibraryNotes(this);

  // Saved, and the other windows load the same list.
  emit userSymbolDirsChanged(text);
}

void SymIpPnl::refreshPreview() {
  if (preview_ == nullptr || preview_->scene() == nullptr) return;

  for (QGraphicsItem *item : preview_->scene()->items())
    if (SchItemBase *schItem = dynamic_cast<SchItemBase *>(item))
      schItem->displayChanged();

  preview_->viewport()->update();
}
