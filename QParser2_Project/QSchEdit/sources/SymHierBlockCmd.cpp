#include "SymHierBlockCmd.h"

#include <QObject>

#include <memory>

#include <ItemRect.h>
#include <SchItemRect.h>

// SchRender names used in this file.
using sch::render::SchItemRect;

namespace {

// The record behind `rect`: the one its tree node holds, which is the one
// it draws from and the one saved.
ItemRectPtr recordOf(const SchItemRect *rect) {
  if (rect == nullptr || rect->node() == nullptr) return nullptr;
  return std::static_pointer_cast<ItemRect>(rect->node()->item());
}

} // namespace

SymHierBlockCmd::SymHierBlockCmd(const QList<SchItemRect *> &boxes, bool block,
                                 QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Hierarchical Block"), parent), rects(boxes),
      newValue(block ? 1 : 0) {
  for (const SchItemRect *rect : boxes) {
    const ItemRectPtr rec = recordOf(rect);
    oldValues.append((rec != nullptr) ? rec->isHierarchicalBlock.getValue()
                                      : 0);
  }
}

void SymHierBlockCmd::undo() {
  for (qsizetype i = 0; i < rects.size(); ++i)
    apply(rects.at(i), oldValues.at(i));
}

void SymHierBlockCmd::redo() {
  for (SchItemRect *rect : rects) apply(rect, newValue);
}

void SymHierBlockCmd::apply(SchItemRect *rect, int value) {
  const ItemRectPtr rec = recordOf(rect);
  if (rec == nullptr) return;

  rec->isHierarchicalBlock.setValue(value);
  rect->update();
}
