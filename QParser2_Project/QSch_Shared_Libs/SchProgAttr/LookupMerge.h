#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <vector>

#include <ItemBase.h>
#include <ItemTree.h>

class ArgLookupNdx;
class ItemPin;

// LOOKUP Programmable Attributes: how a placed symbol takes in the
// second-level symbols its LOOKUP attributes select, as QSpice does it.
// Everything here was established by testing QSpice (see CHECKPOINT.md,
// "LOOKUP Programmable Attributes"):
//
//   LOOKUP<KEY1,KEY2;FILE1,FILE2,...>
//
//   - The KEYS are multiple-choice attributes, found by name (case aside)
//     among the symbol's texts -- the FIRST text with that name wins. A
//     key may carry a C data type ("bool EnablePin"); it is ignored here.
//     A key that is not a multiple-choice attribute, or names nothing,
//     makes the LOOKUP unresolvable.
//   - The FILE is chosen by index: each key's selected item counted from
//     0, the first key the most significant -- ((k1 * n2) + k2) * n3 + k3
//     ... A key with nothing selected counts as 0. An index past the end
//     of the file list is unresolvable.
//   - The files are read from <Repository>\<symbol name>\<FILE>.qsym,
//     the symbol name being the one recorded in the TOP-LEVEL symbol's
//     «symbol» record -- for nested LOOKUPs too.
//
// MERGING. Every record a LOOKUP brings in carries, in its lookup-index
// field, the position of that LOOKUP's text among the symbol's texts
// (counting from 0); everything else carries -1. A rebuild:
//   1. takes out every record with a lookup index other than -1
//   2. works through the texts in order -- including those added on the
//      way, so a LOOKUP brought in by a merge (nested) is merged in turn,
//      up to 15 levels deep, as QSpice stops
//   3. for each LOOKUP, copies the chosen file's lines, rectangles,
//      ellipses, arcs, triangles, coils, zigzags, texts and pins -- not
//      its type, description, library file or shorted-pins records --
//      after the records already there, each with the LOOKUP's position
//   4. except PINS whose name matches a pin already there (case aside):
//      those REPLACE that pin's fields -- name included -- and keep its
//      lookup index
// A LOOKUP that cannot be resolved (bad key, missing folder or file)
// keeps the records it brought in before, as QSpice does, and is reported.
//
// Pins as QSpice does them: a replaced pin stays replaced, so a pin moved
// by one selection stays moved when another is chosen. A placed symbol
// must not depend on its .qsym (Robert, 2026-12-03), so nothing is put
// back from it. A symbol whose LOOKUP files all list the same pins never
// shows the difference.

namespace sch::progattr {

// A LOOKUP text, taken apart.
struct LookupAttr {
  bool        valid = false;
  QStringList keys;     // names, without data types
  QStringList keyTypes; // the data type before each key, or empty
  QStringList files;    // second-level symbol names, without ".qsym"
};

// Takes a decoded text apart: "LOOKUP<" (any case), the keys, a ';', the
// files, a '>', and nothing but white space after it. Keys and files are
// separated by commas, white space round each ignored; neither list may be
// empty or hold an empty item.
LookupAttr parseLookup(const QString &text);

// What became of one LOOKUP in a rebuild.
enum class LookupStatus {
  Merged,        // its file was merged
  MissingFolder, // <Repository>\<symbol name> does not exist
  MissingFile,   // the folder does, the file does not
  ReadError,     // the file is there but could not be read as a symbol
  BadKey,        // a key is not a multiple-choice attribute, or not there
  NoFile,        // the index is past the end of the file list
  TooDeep,       // nested more than 15 levels: not merged
};

struct LookupOutcome {
  int          textIndex = -1; // the LOOKUP text's position
  int          depth     = 0;  // 0 for the symbol's own LOOKUPs
  QString      lookupText;
  QString      file; // the file chosen, if one was
  LookupStatus status = LookupStatus::Merged;
  QString      detail; // the key, path or reason, for the message

  bool ok() const { return status == LookupStatus::Merged; }
};

// Where second-level symbols come from. `load` gets the TOP-LEVEL
// symbol's name and a file name from a LOOKUP list, and returns the file's
// «symbol» node, or nullptr with `status` and `detail` set.
struct LookupSource {
  std::function<NodePtr(const QString &symbolName, const QString &file,
                        LookupStatus &status, QString &detail)>
      load;
};

// A rebuild worked out but not yet done: the symbol's children before and
// after, and what changes between them.
struct LookupPlan {
  bool hasLookup = false; // the symbol has at least one LOOKUP text
  bool changed   = false; // the records after differ from those before

  std::vector<NodePtr> before;  // the symbol's children, in order
  std::vector<NodePtr> after;   // ... and as they will be
  std::vector<NodePtr> removed; // in `before`, not in `after`
  std::vector<NodePtr> added;   // in `after`, not in `before`

  // Pins kept but replaced by a merge. `was` and `now` are copies of the
  // pin record.
  struct PinEdit {
    NodePtr     node;
    ItemBasePtr was;
    ItemBasePtr now;
  };
  std::vector<PinEdit> pinEdits;

  QList<LookupOutcome> outcomes;

  // The symbol's pins before and after: a merge that adds pins adds ports
  // (QUX then reports "Too many ports" for a subcircuit).
  int pinsBefore = 0;
  int pinsAfter  = 0;

  bool broken() const;

  // One line per LOOKUP that could not be resolved, naming `instance`.
  QStringList problems(const QString &instance) const;

  // A line naming `instance` when the pin count changes; empty otherwise.
  QString pinCountNote(const QString &instance) const;
};

// Whether `symNode` has a LOOKUP text.
bool hasLookup(const NodePtr &symNode);

// Works out the rebuild of `symNode`'s LOOKUPs. Nothing is changed.
LookupPlan planLookups(const NodePtr &symNode, const LookupSource &source);

// Carries a plan out on the tree -- `forward` true -- or takes it back.
// Records only: graphics are the caller's.
void applyPlan(const NodePtr &symNode, const LookupPlan &plan, bool forward);

// The lookup-index field of a record that has one; nullptr otherwise.
ArgLookupNdx *lookupNdxOf(const ItemBasePtr &item);

// Copies every field of `src` into `dst` except its net name.
void copyPinFields(ItemPin &dst, const ItemPin &src);

// A text record's string, decoded as sch::core::decodeQSpiceString() does
// it: UTF-8 if valid, else Windows-1252; byte-order mark and enclosing
// quotes removed.
QString decodeRecordString(const std::string &raw);

} // namespace sch::progattr
