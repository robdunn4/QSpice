#pragma once

#include <QWidget>

#include <ItemTree.h>

#include "SymFolders.h"

class QAction;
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
  // drawing setting changed (QSpiceShadow).
  void refreshPreview();

  // The preview, if the mouse is over it right now -- the View menu's
  // zoom commands act on it then instead of on the schematic. Null
  // otherwise.
  SymPreview *hoveredPreview() const;

  // The window's zoom commands, for the preview's right-click menu
  // (SymPreview::setZoomActions()).
  void setZoomActions(QAction *fit, QAction *in, QAction *out);

protected:
  // The first time the panel is shown in this window, the preview is
  // sized square -- as tall as the panel is wide. See sizePreviewSquare().
  void showEvent(QShowEvent *event) override;

signals:
  // A leaf was activated (double-clicked or Enter). Carries the
  // component subtree to insert -- the receiver must CLONE it.
  void insertRequested(const NodePtr &component);

  // "Open a Copy & Edit" (`asText` false) or "Open a Copy as ASCII text"
  // (true) on a leaf: the component whose symbol to open, and the name of
  // the file it came from (no extension) -- empty for a built-in.
  void openCopyRequested(const NodePtr &component, const QString &fileName,
                         bool asText);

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
  // whole list. Each saves the list as QSchEdit's own copy
  // (QSpiceShadow -- QSpice's registry is not touched), reloads the
  // folders, rebuilds the tree and tells the other windows.
  void addSymbolDir();
  void removeSymbolDir(const QString &path);
  void editSymbolDirs();
  void applyUserDirs(const QStringList &dirs);

  // Gives the preview a height equal to its width, the tree the rest --
  // within both panes' minimums. Once per window: after that the split
  // is the user's.
  void sizePreviewSquare();

  void copyToClpbrd(const NodePtr &component);

private slots:
  void onSelectionChanged();
  void onItemActivated(QTreeWidgetItem *item, int column);
  void onContextMenu(const QPoint &pos);

private:
  QSplitter   *splitter_     = nullptr;
  QTreeWidget *tree_         = nullptr;
  SymPreview  *preview_      = nullptr;
  bool         previewSized_ = false;
};
