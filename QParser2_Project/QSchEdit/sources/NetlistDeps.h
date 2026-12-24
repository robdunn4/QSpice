#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

#include <ItemTree.h>
#include <NetlistRun.h>

class QWidget;

// The schematics a netlist of this one depends on -- the sheets its
// hierarchical blocks name, and theirs, all the way down -- and which of
// them are open in another QSchEdit window with UNSAVED changes.
//
// QUX reads every child sheet from its FILE, so a child's unsaved
// changes would silently be left out of the netlist. Before a netlist
// (View > Netlist, Run Simulation) MainWin asks the user whether to
// save those sheets first or to netlist from temporary copies of them.
//
// Temporary copies: each changed child is written beside its original,
// hidden, under a temporary name; every sheet above it, up to the one
// being netlisted, is written the same way with its block pointed at the
// copy. QUX reads the top copy, NetlistRun deletes all of them and swaps
// the temporary names back -- see sch::link::NetlistDependents.
//
// Records and files only; no dialogs. No moc.
namespace NetlistDeps {

// One sheet of the hierarchy.
struct Sheet {
  QString  path;             // absolute; empty for an unsaved top sheet
  ItemTree tree;             // as QUX should see it: the open window's
                             // content when modified, else the file
  bool     modified = false; // open elsewhere with unsaved changes
  quintptr window   = 0;     // that window

  // Each hierarchical block on this sheet whose schematic was found:
  // the «component» node, and the index of its sheet in Graph::sheets.
  QList<QPair<NodePtr, int>> blocks;
};

struct Graph {
  QList<Sheet> sheets; // [0] is the sheet being netlisted
  QStringList  unread; // child sheets that could not be read

  bool        anyModified() const;
  QStringList modifiedPaths() const; // native separators, for a message
};

// Walks the hierarchy below `topTree` (the document being netlisted --
// copied, never changed) whose file is `topPath` (empty if never saved).
// A sheet that names itself, directly or further down, is visited once.
// Blocks whose schematic cannot be found are left to QUX to report.
// `tempPrefix` names the scratch files a modified sheet's content passes
// through ("~<Program>_").
Graph scan(const QWidget *self, const ItemTree &topTree, const QString &topPath,
           const QString &tempPrefix);

// Asks the window holding each modified sheet to save it. False if any
// did not, their paths (native separators) in `failed`.
bool saveModified(const QWidget *self, const Graph &graph, QStringList &failed);

// Writes the temporary copies -- see the namespace comment -- and
// returns the top sheet's content, its blocks pointed at them, in
// `topContent`. `deps` receives the copies to delete and the names to
// swap back; NetlistRun takes them over. Nothing is written when no
// sheet is modified. False, with nothing left behind and the reason in
// `error`, if a copy could not be written.
bool prepareTemps(Graph &graph, const QString &tempPrefix,
                  QByteArray &topContent, sch::link::NetlistDependents &deps,
                  QString &error);

} // namespace NetlistDeps
