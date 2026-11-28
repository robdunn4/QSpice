#pragma once

#include <QSet>
#include <QString>

#include <ItemTree.h>
#include <SchNetModel.h>

// Highlight Net: which records a highlighted net or bus lights up on one
// sheet. Worked out from the connectivity model alone, so the editor
// only has to mark the scene items built from the records returned.
namespace nethighlight {

using NodeSet = QSet<const TreeNode *>;

// The net or bus a wire or net label belongs to: the name its wire group
// carries -- a wire's own, else a label's -- or a lone label's own name.
// Empty for an unnamed group, or a record that is neither.
QString netNameOf(const sch::core::NetModel &model, const TreeNode *anchor);

// The records lit when NAME is highlighted (names compare without case):
//
// - A NET: every wire group carrying the name, with its labels and the
//   junctions on its wires; each bus a VALID tap joins it to, with that
//   tap -- but none of the bus's other member nets.
// - A BUS (Name[n1:n2]): every bus group carrying the name, with its
//   labels; every member net (Name[k]) on the sheet, tapped or not, with
//   its labels and junctions; and the valid taps between them.
//
// With no name, the anchor's own wire group alone. Invalid taps are
// never lit and never a path; component pins are never lit.
NodeSet members(const sch::core::NetModel &model, const QString &name,
                const TreeNode *anchor);

} // namespace nethighlight
