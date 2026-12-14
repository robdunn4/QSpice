#include "PortTypeMenu.h"

#include <QMenu>
#include <QObject>
#include <QUndoStack>

#include <ArgUtils2.h>
#include <SchItemPin.h>

#include "SetPortTypeCmd.h"

// SchRender names used in this file.
using sch::render::SchItemPin;

namespace PortTypeMenu {

namespace {

// Every port to `direction` (and, but for DLL's GND, `dataType`), as one
// undo step.
void apply(const QList<SchItemPin *> &ports, int direction, int dataType,
           QUndoStack *undoStack) {
  if (undoStack == nullptr) return;

  QUndoCommand *group = new QUndoCommand(
      (ports.size() == 1)
          ? QObject::tr("Port Type")
          : QObject::tr("Port Type [%1 items]").arg(ports.size()));

  for (SchItemPin *port : ports) {
    const int oldInfo = port->pinInfoRaw();
    const int type    = (direction == ArgPinInfo::TYPE_DLLGND)
                            ? port->portDataType()
                            : dataType;
    const int newInfo = withPortType(oldInfo, direction, type);
    if (newInfo != oldInfo) new SetPortTypeCmd(port, oldInfo, newInfo, group);
  }

  if (group->childCount() == 0) {
    delete group;
    return;
  }
  undoStack->push(group);
}

} // namespace

int withPortType(int info, int direction, int dataType) {
  return (info & ~0xFF) | ((dataType & 0x0F) << 4) | (direction & 0x0F);
}

void add(QMenu &menu, const QList<SchItemPin *> &pins, QUndoStack *undoStack) {
  QList<SchItemPin *> ports;
  for (SchItemPin *pin : pins)
    if (pin != nullptr && pin->onDllBlock()) ports.append(pin);
  if (ports.isEmpty()) return;

  // The combination every port shares, if they do; else none is checked.
  int  direction = ports.first()->portDirection();
  int  dataType  = ports.first()->portDataType();
  bool same      = true;
  for (const SchItemPin *port : ports)
    if (port->portDirection() != direction || port->portDataType() != dataType)
      same = false;
  if (!same) direction = dataType = -1;

  const QString title =
      (ports.size() == 1)
          ? QObject::tr("Port &Type")
          : QObject::tr("Port &Type [%1 items]").arg(ports.size());
  QMenu *typeMenu = menu.addMenu(title);

  const QList<QPair<QString, int>> directions = {
      {QObject::tr("&Input"), ArgPinInfo::TYPE_INPORT},
      {QObject::tr("&OutPut"), ArgPinInfo::TYPE_OUTPORT},
  };

  for (const QPair<QString, int> &dir : directions) {
    QMenu *sub = typeMenu->addMenu(dir.first);

    // The direction a port already has shows even without its data type
    // -- QSpice lets a port be left that way.
    sub->menuAction()->setCheckable(true);
    sub->menuAction()->setChecked(direction == dir.second);

    for (int type = ArgPinInfo::DATA_BOOL; type <= ArgPinInfo::DATA_BITVECTOR;
         ++type) {
      QAction *act = sub->addAction(SchItemPin::dataTypeName(type));

      // Bit vectors serve Verilog, which is not supported yet.
      if (type == ArgPinInfo::DATA_BITVECTOR) {
        act->setEnabled(false);
        continue;
      }

      const bool current = (direction == dir.second && dataType == type);
      act->setCheckable(true);
      act->setChecked(current);
      act->setEnabled(!current);

      const int portDir = dir.second;
      QObject::connect(act, &QAction::triggered, act,
                       [ports, portDir, type, undoStack]() {
                         apply(ports, portDir, type, undoStack);
                       });
    }
  }

  // DLL's GND has no data type: current when every port is one, whatever
  // their records hold there.
  bool gndNow = true;
  for (const SchItemPin *port : ports)
    if (port->portDirection() != ArgPinInfo::TYPE_DLLGND) gndNow = false;

  QAction *gndAct = typeMenu->addAction(QObject::tr("DLL's &GND"));
  gndAct->setCheckable(true);
  gndAct->setChecked(gndNow);
  gndAct->setEnabled(!gndNow);
  QObject::connect(gndAct, &QAction::triggered, gndAct, [ports, undoStack]() {
    apply(ports, ArgPinInfo::TYPE_DLLGND, 0, undoStack);
  });
}

} // namespace PortTypeMenu
