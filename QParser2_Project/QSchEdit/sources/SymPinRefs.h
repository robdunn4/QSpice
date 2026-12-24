#pragma once

#include <QList>

#include <ItemTree.h>

class ArgPinNdx;

// A symbol's PIN REFERENCES kept pointing at the same pins while its pins
// are deleted, restored or reordered.
//
// A graphic or text record may name a pin by its position among the
// symbol's pin records (ArgPinNdx -- QSpice's "Associated Pin"): when that
// pin is disabled on a schematic, the record is hidden with it. A
// position goes stale as soon as the pins change, so every command that
// changes them (AddRemElemsCmd, RemovePinCmd, ReorderPinsCmd) does this:
//
//   capture()   before the change: which pin each reference names
//   retarget()  after it: each reference set to that pin's new position,
//               -1 for a pin no longer there
//   restore()   on undo, after the pins are back: the values replaced
//
// A reference to a position with no pin is left as it is.
class SymPinRefs {
public:
  // Notes, for every record under `symNode` naming a pin, which pin.
  // Nothing for a null node or one that is not a symbol.
  void capture(const NodePtr &symNode);

  void retarget();
  void restore();

  bool isEmpty() const { return refs.isEmpty(); }

  // The pin reference field of `node`'s record; null for a record that
  // has none.
  static ArgPinNdx *pinNdxOf(const NodePtr &node);

protected:
  struct Ref {
    NodePtr record;
    NodePtr pin;
    int     oldIndex = -1;
  };

  NodePtr    sym;
  QList<Ref> refs;
};
