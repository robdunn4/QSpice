#pragma once

#include <QList>
#include <QUndoCommand>

namespace sch::render {
class SchItemRect;
}

// A symbol's boxes made hierarchical blocks, or plain boxes again, as one
// undo step -- the shape menu's Hierarchical Block.
//
// The flag is a «rect» record's P9 (ItemRect::isHierarchicalBlock): 1 for
// a hierarchical block, 0 otherwise. A block is drawn in QSpice's
// Hierarchical Box and Fill colors, not the record's own.
class SymHierBlockCmd : public QUndoCommand {
public:
  SymHierBlockCmd(const QList<sch::render::SchItemRect *> &boxes, bool block,
                  QUndoCommand *parent = nullptr);

  void undo() override;
  void redo() override;

protected:
  static void apply(sch::render::SchItemRect *rect, int value);

  QList<sch::render::SchItemRect *> rects;
  QList<int>                        oldValues;
  int                               newValue;
};
