#include "SymPinNdxCmd.h"

#include <QGraphicsItem>
#include <QObject>

#include <ArgUtils2.h>

#include "SymPinRefs.h"

SymPinNdxCmd::SymPinNdxCmd(const NodePtr &record, QGraphicsItem *item,
                           int index, QUndoCommand *parent)
    : QUndoCommand(QObject::tr("Associated Pin"), parent), node(record),
      drawn(item), newIndex(index) {
  if (const ArgPinNdx *field = SymPinRefs::pinNdxOf(node))
    oldIndex = field->getValue();
}

void SymPinNdxCmd::undo() { apply(oldIndex); }
void SymPinNdxCmd::redo() { apply(newIndex); }

void SymPinNdxCmd::apply(int index) {
  ArgPinNdx *field = SymPinRefs::pinNdxOf(node);
  if (field == nullptr) return;

  field->setValue(index);
  if (drawn != nullptr) drawn->update();
}
