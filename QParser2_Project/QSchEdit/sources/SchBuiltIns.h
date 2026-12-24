#pragma once

#include <QChar>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <ArgUtils.h>
#include <ItemTree.h>

// The built-in symbol library.
//
// QSpice hard-codes its stock symbols. This loads them from FILES
// instead -- ordinary .qsch schematics in a folder, each holding one or
// more components -- so the set can be extended without touching code.
//
// The FILE NAME is the hotkey: R.qsch supplies the symbols that "R"
// inserts, C.qsch those that "C" inserts. Pressing the key repeatedly
// cycles through that file's components in file order.
//
// Later folders will add symbols to the browser WITHOUT claiming
// hotkeys; only single-character file names in the built-ins folder do
// that.
namespace SchBuiltIns {

// One insertable ELEMENT from a library file.
//
// Usually a component with a symbol inside it, but NOT always: grounds
// are plain «net» records, with no symbol and no description. Anything
// the tree builder can turn into a scene item qualifies, which is why
// this holds a node rather than a component specifically.
struct Entry {
  QString symbolName;  // «symbol X», or a net's own name
  QString description; // «description: ...», may repeat, may be absent
  NodePtr element;     // the subtree, to be CLONED on use

  // Where it sits in the library file. This is what orders the group --
  // see the comment in load().
  Point anchor;

  // ROTATION VARIANTS, keyed by the component rotation code they are
  // drawn for: 2 (+90), 4 (180), 6 (-90).
  //
  // QSpice places a rotated symbol's labels from knowledge of its own
  // built-ins -- proved by rotating a symbol it had never seen, where
  // every record came back byte-identical. There is no rule to recover,
  // so the rotated forms are AUTHORED: laid out in columns beside the
  // normal one, saved from QSpice, and looked up here.
  //
  // Empty for a library file with no variant columns, which is every
  // file until one is given them; rotation then behaves as it always
  // did.
  QMap<int, NodePtr> variants;

  // Cell in the variant grid. Column 0 is the normal orientation and
  // the only one offered for insertion.
  int row    = 0;
  int column = 0;

  // What the browser shows: the description, or the name when there is
  // none. Duplicates are accepted -- the preview distinguishes them.
  QString displayName() const;
};

// All the entries a single hotkey offers, in file order.
struct Group {
  QChar        hotkey; // uppercase; null for a group with no hotkey
  QString      name;   // the file's base name
  QString      path;
  QList<Entry> entries;
};

// Reads every .qsch in the folder. Safe to call again; replaces
// whatever was loaded before.
//
// Returns the warnings worth showing the user: files that parsed to
// nothing, and hotkeys that collide with the editor's own single-key
// commands. A silently ignored file is worse than a message, because
// the key simply does nothing and there is no way to find out why.
QStringList load(const QString &folderPath, const QStringList &reservedHotkeys);

// The group a key press should insert from, or nullptr.
const Group *groupForHotkey(QChar key);

// Every group, ordered by hotkey, for the browser pane.
QList<const Group *> groups();

// True once load() has run, whether or not it found anything.
bool loaded();

// The rotated form of a symbol, by SYMBOL NAME and rotation code, or
// null when there is none.
//
// Symbol name is the key because it is the one identifier a user cannot
// change on a placed instance -- refdes, value and description are all
// editable -- and because it is unique across the whole library: 53
// components in 21 files, no collisions at all.
NodePtr variantFor(const QString &symbolName, int rotCode);

} // namespace SchBuiltIns
