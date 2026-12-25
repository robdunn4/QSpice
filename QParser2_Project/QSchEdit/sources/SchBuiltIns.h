#pragma once

#include <QChar>
#include <QKeySequence>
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
// Each FILE is a group with a hotkey: R.qsch supplies the symbols that
// "R" inserts, C.qsch those that "C" inserts. Pressing the key
// repeatedly cycles through that file's components in file order.
//
// A one-character file name is the group's DEFAULT key; any group can
// be given keys in Keyboard Shortcuts (Robert, 2026-12-25).  MainWin
// decides the keys in effect, with a command per group, and records
// them here (setKeys()) for those that show them.  The symbol folders
// (SymFolders) claim no keys.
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

// All the entries one library file offers, in file order.
struct Group {
  QString      name; // the file's base name: Its identity
  QString      path;
  QList<Entry> entries;

  // The letter of a one-character name, upper case; null otherwise.
  // What the key would be by default -- see MainWin for whether it is.
  QChar defaultLetter;

  // The keys in effect, as MainWin set them; empty for none.
  QList<QKeySequence> keys;

  // "R.qsch": The name the settings know the group by.
  QString fileName() const;
};

// Reads every .qsch in the folder. Safe to call again; replaces
// whatever was loaded before.
//
// Returns the warnings worth showing the user: files that parsed to
// nothing, and so on. A silently ignored file is worse than a message,
// because the key simply does nothing and there is no way to find out
// why.
QStringList load(const QString &folderPath);

// The folder load() read last, as given.
QString folder();

// The group from the file named `name` (base name, any case), or
// nullptr.
const Group *groupNamed(const QString &name);

// Records the keys in effect for the group named `name`.
void setKeys(const QString &name, const QList<QKeySequence> &keys);

// Every group: The one-letter names in letter order, then the rest by
// name.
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
