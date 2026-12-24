#pragma once

#include <QList>
#include <QString>
#include <QUndoCommand>

#include <ItemTree.h>

class QGraphicsScene;

namespace sch::render {
class SchItemBase;
}

// One field of a symbol, edited from the Symbol Properties pane.
//
// The pane writes RECORDS rather than scene items -- a symbol's type,
// description, library file, attribute text and pin nets all live in the
// tree -- so this takes the node and which field of it to set, and asks
// the component's scene item to repaint afterwards.
class SetSymFieldCmd : public QUndoCommand {
public:
  enum class Field {
    Type,        // «type:»
    Description, // «description:»
    ShortedPins, // «shorted pins:»
    LibraryFile, // «library file:» -- node is the SYMBOL; see below
    TextContent, // a «text» record -- refdes, value, any attribute
    PinNet,      // a «pin» record's net name
    TextComment, // a «text» record's comment bit: "true" / "false"
    TextHidden,  // a «text» record's hidden bit: "true" / "false"
  };

  SetSymFieldCmd(const NodePtr &node, Field field, const QString &oldValue,
                 const QString &newValue, sch::render::SchItemBase *comp,
                 QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

  // Every top-level element of `scene` told before and repainted after,
  // rather than one component's: a symbol DOCUMENT's records belong to
  // the whole drawing.
  void setRefreshScene(QGraphicsScene *scene) { refreshScene = scene; }

protected:
  void apply(const QString &value);

  // The elements told and repainted: the component's children, or the
  // refresh scene's top-level elements.
  QList<sch::render::SchItemBase *> refreshed() const;

  // Type, Description and Shorted Pins may take the SYMBOL node too -- a
  // symbol document's record that is missing: the record is added the
  // first time, and taken out again on undo. The record to write.
  NodePtr record(QPI kind);

  // LibraryFile takes the «symbol» node, not the record, because the
  // record is OPTIONAL -- most symbols (every stock R, C, L) have none.
  // A non-empty value creates the record where it is missing; the tree
  // keeps children in record order, so it lands where QSpice puts it.
  // Setting it back to empty removes only a record THIS command
  // created: one that was in the file stays, emptied, so an untouched
  // file still round-trips.
  void applyLibFile(const QString &value, const std::string &encoded);

  NodePtr                   node;
  Field                     field;
  QString                   oldValue;
  QString                   newValue;
  sch::render::SchItemBase *comp = nullptr;

  bool    libExisted = false; // LibraryFile: the record was there at the start
  NodePtr createdLib;         // LibraryFile: the record this command added

  NodePtr created; // Type, Description, Shorted Pins: the record added

  QGraphicsScene *refreshScene = nullptr;
};
