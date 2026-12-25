#pragma once

#include <QWidget>

#include <ItemTree.h>

#include "SymFolders.h"

class QAction;
class QLineEdit;
class QSplitter;
class QTreeWidget;
class QTreeWidgetItem;
class SymPreview;

// The Symbols & IP browser.
//
// Upper half: a tree of everything insertable, grouped by source.
// Lower half: the selected symbol on its own, zoomable and pannable.
//
// The tree's shape follows QSpice's:
//
//   Symbols & IP
//     Built-Ins
//       C
//         C - Capacitor
//         C2 - Polarized Capacitor
//       R
//         ...
//
// Then the installation's folders ([SymbolBrowser] in QSchEdit.ini) and
// the user's (QSpice's UserSymbolDirectories), each a further child of
// the root, its tree mirroring the folders on disk.
class SymIpPnl : public QWidget {
  Q_OBJECT

public:
  explicit SymIpPnl(QWidget *parent = nullptr);

  // Rebuilds the tree from the loaded library. Safe to call again.
  void reload();

  // Every element of the preview re-measures and repaints -- after a
  // theme changed.
  void refreshPreview();

  // The preview, if the mouse is over it right now -- the View menu's
  // zoom commands act on it then instead of on the schematic. Null
  // otherwise.
  SymPreview *hoveredPreview() const;

  // The window's zoom commands, for the preview's right-click menu
  // (SymPreview::setZoomActions()).
  void setZoomActions(QAction *fit, QAction *in, QAction *out);

protected:
  // The filter box's keys: Esc clears it, Enter places the current
  // symbol, and Down moves into the tree.
  bool eventFilter(QObject *watched, QEvent *event) override;

  // The first time the panel is shown in this window, the preview is
  // sized square -- as tall as the panel is wide. See sizePreviewSquare().
  void showEvent(QShowEvent *event) override;

signals:
  // The user symbol folders changed here: `text` as the registry would
  // write them, for the window to save and pass on.
  void userSymbolDirsChanged(const QString &text);

  // A leaf was activated (double-clicked or Enter). Carries the
  // component subtree to insert -- the receiver must CLONE it.
  void insertRequested(const NodePtr &component);

  // "Open Copy & Edit" (`asText` false) or "Open Copy as Text"
  // (true) on a leaf: the component whose symbol to open, and the name of
  // the file it came from (no extension) -- empty for a built-in.
  void openCopyRequested(const NodePtr &component, const QString &fileName,
                         bool asText);

  // Reload Built-ins: The window reads the built-ins folder again
  // (MainWin::reloadBuiltIns()), which reloads this pane too.
  void reloadBuiltInsRequested();

private:
  // One branch per library source, under the root.
  void addBuiltIns(QTreeWidgetItem *root);
  void addInstalled(QTreeWidgetItem *root);
  void addUser(QTreeWidgetItem *root);

  // A folder's subfolders (as branches) and entries (as leaves), under
  // `parent`, all the way down.
  void addFolderItems(QTreeWidgetItem          *parent,
                      const SymFolders::Folder &folder);

  // The user's own symbol folders: add one, remove one, or edit the
  // whole list.  Each reloads the folders, rebuilds the tree and emits
  // userSymbolDirsChanged() for the window to save the list.  QSpice's
  // registry is not touched: QSchEdit's folders are its own (Robert,
  // 2026-12-24).
  void addSymbolDir();
  void removeSymbolDir(const QString &path);
  void editSymbolDirs();
  void applyUserDirs(const QStringList &dirs);

  // Gives the preview a height equal to its width, the tree the rest --
  // within both panes' minimums. Once per window: after that the split
  // is the user's.
  void sizePreviewSquare();

  void copyToClpbrd(const NodePtr &component);

  // The filter box (Robert, 2026-12-16): Only symbols whose name holds
  // `text`, ignoring case, with the folders above them expanded; the
  // first selected.  Empty: Every symbol, the tree collapsed as reload()
  // leaves it.
  void applyFilter(const QString &text);

  // Shows `item` and those of its children that match `text`; true if
  // any did.  Leaves match by name; a folder shows when anything in it
  // matches, expanded.
  bool filterItem(QTreeWidgetItem *item, const QString &text);

private slots:
  void onSelectionChanged();
  void onItemActivated(QTreeWidgetItem *item, int column);
  void onContextMenu(const QPoint &pos);

private:
  QLineEdit   *filter_       = nullptr;
  QSplitter   *splitter_     = nullptr;
  QTreeWidget *tree_         = nullptr;
  SymPreview  *preview_      = nullptr;
  bool         previewSized_ = false;
};
