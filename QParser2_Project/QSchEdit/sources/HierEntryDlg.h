#pragma once

#include <QString>

class QWidget;

// Add Hierarchical Entry: the kind of block to add, chosen BEFORE it is
// placed, so it arrives with its type set -- QSpice always makes a
// hierarchical one and leaves the type to Symbol Properties.
//
//   Hierarchical Schematic   type blank
//   DLL Block                type "Ø(.DLL)"
//   Other: [X v]             any other symbol type, X preselected
//
// The kind chosen last (this session) is preselected, so Ctrl+H then
// Enter repeats it.
namespace HierEntryDlg {

// The symbol type of the block to add: empty for a hierarchical
// schematic. False if canceled.
bool choose(QWidget *parent, QString &type);

// The new block's records as schematic text: an 800 x 400 box at the
// origin in the hierarchical block's look (gray fill, block flag), with
// `refdes` (text record 0) and `name` (record 1) centered ABOVE it --
// the designator on top, the name just over the box. A type record only
// for a type that is not blank.
QString blockText(const QString &type, const QString &refdes,
                  const QString &name);

} // namespace HierEntryDlg
