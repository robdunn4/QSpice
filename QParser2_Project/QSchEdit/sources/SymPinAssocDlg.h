#pragma once

#include <QStringList>

#include <ItemTree.h>

class QWidget;

// Associated Pin, from a symbol graphic's menu: the pin the graphic goes
// with -- its record's pin index (ArgPinNdx), the pin's position among
// the symbol's pin records. On a schematic, a graphic whose pin is
// disabled is hidden with it. QSpice calls this dialog "Change Pin Order".
//
// The choices are "(none)" (-1) and each pin, as "index - name". An index
// with no pin (a damaged or hand-edited file) shows as current, but is
// not offered.
namespace SymPinAssocDlg {

// `current`: the graphic's index now. `pinNames`: the symbol's pins, in
// record order. On OK, `chosen` is the index picked. False if canceled.
bool choose(QWidget *parent, int current, const QStringList &pinNames,
            int &chosen);

// The same for `record` -- a graphic's or text's node in a symbol -- its
// pins and current index taken from the tree. False if canceled, if
// nothing changed, or if the record has no pin index.
bool chooseFor(QWidget *parent, const NodePtr &record, int &chosen);

} // namespace SymPinAssocDlg
