#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <ItemTree.h>
#include <SchRecordRules.h>

// Symbol libraries read from FOLDERS of .qsym files -- QSpice's own
// installation folders (Behavioral, Qorvo, Skyworks, ...) and the user's
// symbol folders (QSpice's UserSymbolDirectories, EPC among them).
//
// Distinct from SchBuiltIns, which reads schematics and assigns
// hotkeys: these are plain symbol files, they claim no keys, and each
// one is a single symbol rather than a list of components.
//
// EVERY folder is read the same way: recursively, the browser's tree
// mirroring the folders on disk -- a subfolder is a branch, files sit at
// whatever level they are found. That one rule covers Behavioral (one
// level of groups), Qorvo and Skyworks (files at the top) and EPC
// (GaNFETs\100V\..., three levels) alike.
//
// Two kinds of file are offered:
//   .qsym -- a symbol, placed as one component
//   .sch  -- a whole SCHEMATIC (a QSpice "snippet": EPC's examples),
//            placed as everything in it, as a paste is
// Nothing else is read: .qsch, .dll, .lib and the rest are ignored.
namespace SymFolders {

// One file.
struct Entry {
  QString fileName;    // base name, no extension
  QString description; // «description: ...», may be absent

  // What is placed:
  //   a .qsym -- a COMPONENT wrapping a copy of the file's symbol, ready
  //   to place. A .qsym holds just a «symbol»; a schematic holds
  //   «component» records with the symbol inside. Wrapping once at load
  //   time means everything downstream -- preview, drag, insertion --
  //   handles these exactly as it handles a built-in.
  //   a .sch  -- the file's whole «schematic» ROOT, whose children are
  //   placed together. Preview, drag and insertion recognize the root
  //   (QPI::SCH) and take its children.
  NodePtr element;

  bool schematic = false; // a .sch, not a .qsym

  // What the browser shows: "Name - Description", or the bare name
  // when the file has no description; a schematic as "Name (.sch)".
  QString displayName() const;
};

// One folder: a collapsible branch in the browser.
struct Folder {
  QString       name;
  QString       path;            // on disk
  bool          missing = false; // a user folder that does not exist
  QList<Folder> subfolders;      // sorted by name, natural order
  QList<Entry>  entries;         // sorted by what the browser shows

  bool isEmpty() const { return subfolders.isEmpty() && entries.isEmpty(); }
};

// A folder to read, with the name the browser gives it.
struct Source {
  QString label;
  QString path;
};

// The symbol in the .qsym file at `path`, wrapped in a COMPONENT at the
// origin and ready to place -- exactly what the browser offers for that
// file (Entry::element). The file header is optional. Records a symbol
// may not hold are left out and listed in `omitted` (SchRecordRules).
//
// Null, with `error` set, for a file that cannot be read, does not
// parse, or holds no symbol.
//
// Shared by the folder loads and by a .qsym dropped from Explorer onto
// a schematic.
NodePtr componentFromFile(const QString &path, QString &error,
                          QList<sch::core::recordrules::Omitted> &omitted);

// Reads the installation folders -- [SymbolBrowser] in QSchEdit.ini, see
// Prefs::browserFolders() -- in the order given, each recursively. A
// folder that does not exist, or holds nothing to show, is skipped
// quietly: not every installation has every folder.
//
// Returns the problems worth logging: unreadable or unparseable files.
QStringList loadInstalled(const QList<Source> &sources);

// The folders from the last load, in the order given.
const QList<Folder> &installed();

// Reads the user's own symbol folders -- QSpice's UserSymbolDirectories,
// see sch::link::prefs -- each recursively, like the installation's.
//
// One Folder per path, in the order given, named after the folder
// itself (no path). A path given twice is loaded once. A folder that
// does not exist is KEPT, flagged missing and reported, and so is one
// that holds no symbols: either way the browser still shows it as the
// user added it, where it can be removed.
QStringList loadUser(const QStringList &folderPaths);

// The folders from the last load, in registry order.
const QList<Folder> &user();

} // namespace SymFolders
