#pragma once

#include <QList>

class QMenu;
class QUndoStack;

namespace sch::render {
class SchItemPin;
}

// "Port Type": a DLL block port's DIRECTION and DATA TYPE in one choice,
// for one port or many.
//
//   Port Type [3 items]
//     Input   > boolean .. float(64 bit double), Bit Vector
//     OutPut  > (the same)
//     DLL's GND
//
// QSpice sets the two in separate menus, one port at a time. The current
// combination is checked and disabled when every port shares it. Bit
// Vector is disabled until Verilog is supported. DLL's GND takes no
// data type, so it keeps whatever the record holds. One undo step.
namespace PortTypeMenu {

// Adds the entry to `menu` for the DLL block ports among `pins`; nothing
// if there are none. Choosing pushes the change onto `undoStack`.
void add(QMenu &menu, const QList<sch::render::SchItemPin *> &pins,
         QUndoStack *undoStack);

// `info` with its direction and data type replaced; the bit-vector
// bounds above them are kept.
int withPortType(int info, int direction, int dataType);

} // namespace PortTypeMenu
