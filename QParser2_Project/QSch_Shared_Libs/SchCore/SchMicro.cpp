#include "SchMicro.h"

#include <ItemTypes.h>

namespace sch::core {

namespace {

// Whether `pos` is inside double quotes, counting from the start of its
// line.
bool inQuotes(const QString &text, qsizetype pos) {
  const qsizetype lineStart =
      (pos > 0) ? text.lastIndexOf(QLatin1Char('\n'), pos - 1) + 1 : 0;

  bool quoted = false;
  for (qsizetype i = lineStart; i < pos; ++i)
    if (text.at(i) == QLatin1Char('"')) quoted = !quoted;
  return quoted;
}

} // namespace

bool isMicroU(const QString &text, qsizetype pos) {
  if (pos <= 0 || pos >= text.size()) return false;

  const QChar ch = text.at(pos);
  if (ch != QLatin1Char('u') && ch != QLatin1Char('U')) return false;

  // Back over the number: digits and a decimal point, at least one digit.
  qsizetype start  = pos;
  bool      digits = false;
  while (start > 0) {
    const QChar prev = text.at(start - 1);
    if (prev.isDigit()) digits = true;
    else if (prev != QLatin1Char('.')) break;
    --start;
  }
  if (!digits) return false;

  // The number begins a word: R1u and x_1u are names, not numbers.
  if (start > 0) {
    const QChar before = text.at(start - 1);
    if (before.isLetterOrNumber() || before == QLatin1Char('_')) return false;
  }

  return !inQuotes(text, pos);
}

QString withMicroSigns(const QString &text) {
  QString out = text;
  for (qsizetype i = 1; i < out.size(); ++i)
    if (isMicroU(out, i)) out[i] = QChar(kMicroSign);
  return out;
}

bool convertsMicroOnCommit(const NodePtr &textNode) {
  if (textNode == nullptr || textNode->getEnumID() != QPI::TEXT) return false;

  const NodePtr parent = textNode->parent();
  if (parent == nullptr || parent->getEnumID() != QPI::SYM) return false;

  // The symbol's first text record is its name.
  for (const NodePtr &child : parent->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;
    return child != textNode;
  }
  return false;
}

} // namespace sch::core
