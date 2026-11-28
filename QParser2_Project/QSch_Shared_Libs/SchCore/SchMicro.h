#pragma once
#include <QString>

#include <ItemTree.h>

namespace sch::core {

// The letter u as the SPICE scale factor micro, written as QSpice writes
// it: the micro sign, U+00B5 ("µ"). What QSpice does, as tested (Robert,
// 2026-11-23) -- not necessarily what it should do:
//
//   - A u or U that follows a NUMBER: digits, perhaps with a decimal
//     point (10, 1.5, .5, 1.), the run beginning a word -- not after a
//     letter, a digit or "_". So 10u, 1u5, 1.U and .5u, but not R1u,
//     x_1u or a1u5.
//   - Not inside quotes: .include "C:\lib1u.txt" is left alone.
//   - In a SPICE directive -- a line starting with "." -- as each
//     character is TYPED: the u typed, or a digit typed in front of a u.
//     Pasted text is left as it is.
//   - In a symbol's attributes other than its name (the value, and the
//     rest), when the edit is COMMITTED: every such u in the text.

// The micro sign.
inline constexpr char16_t kMicroSign = u'\u00B5';

// Whether the u or U at `pos` in `text` stands for micro, by the rules
// above (directive or not is the caller's to know).
bool isMicroU(const QString &text, qsizetype pos);

// `text` with every u or U that stands for micro made the micro sign.
QString withMicroSigns(const QString &text);

// Whether committing an edit of this record converts: a text record of a
// symbol other than its first, the name.
bool convertsMicroOnCommit(const NodePtr &textNode);

} // namespace sch::core
