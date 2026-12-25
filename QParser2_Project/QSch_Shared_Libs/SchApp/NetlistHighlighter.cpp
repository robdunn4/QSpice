#include "NetlistHighlighter.h"

#include <SpiceDirectives.h>

#include <QColor>
#include <QTextCharFormat>

namespace sch::app {

namespace {

namespace directives = sch::link::directives;

// QSpice's colors, sampled from its netlist window.
const QColor kCommentColor(0, 127, 0);
const QColor kAnalysisColor(255, 0, 0);
const QColor kDirectiveColor(0, 0, 255);
const QColor kModelColor(0, 0, 127);
const QColor kPlusColor(128, 128, 128);

// A block's state: The color of the statement a "+" line on the next
// block continues, as an int.  -1, Qt's own "none", for plain.
int stateOf(directives::LineColor color) {
  return color == directives::LineColor::Plain ? -1 : static_cast<int>(color);
}

// A statement color; an invalid color for plain.
QColor colorOf(int state) {
  using C = directives::LineColor;
  switch (static_cast<C>(state)) {
  case C::Analysis:
    return kAnalysisColor;
  case C::Directive:
    return kDirectiveColor;
  case C::Model:
    return kModelColor;
  case C::Plain:
    break;
  }
  return QColor();
}

// Where a ";" comment starts, outside double quotes; -1 if none.
qsizetype commentStart(const QString &text) {
  bool quoted = false;
  for (qsizetype i = 0; i < text.size(); ++i) {
    if (text.at(i) == QLatin1Char('"')) quoted = !quoted;
    if (text.at(i) == QLatin1Char(';') && !quoted) return i;
  }
  return -1;
}

QTextCharFormat formatOf(const QColor &color) {
  QTextCharFormat format;
  format.setForeground(color);
  return format;
}

} // namespace

NetlistHighlighter::NetlistHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document) {}

void NetlistHighlighter::highlightBlock(const QString &text) {
  const int     before  = previousBlockState();
  const QString trimmed = text.trimmed();

  // The title line, and comment lines: Green.  Like blank lines, they
  // pass the statement's color on to a "+" line after them.
  if (currentBlock().blockNumber() == 0 ||
      trimmed.startsWith(QLatin1Char('*'))) {
    setFormat(0, static_cast<int>(text.size()), formatOf(kCommentColor));
    setCurrentBlockState(currentBlock().blockNumber() == 0 ? -1 : before);
    return;
  }
  if (trimmed.isEmpty()) {
    setCurrentBlockState(before);
    return;
  }

  // A continuation: The "+" gray, the rest as the statement it continues.
  qsizetype indent = 0;
  while (text.at(indent).isSpace()) ++indent;

  int state = before;
  if (trimmed.startsWith(QLatin1Char('+'))) {
    const QColor color = colorOf(before);
    if (color.isValid())
      setFormat(static_cast<int>(indent),
                static_cast<int>(text.size() - indent), formatOf(color));
    setFormat(static_cast<int>(indent), 1, formatOf(kPlusColor));
  } else {
    state = stateOf(directives::lineColor(directives::keyword(trimmed)));
    const QColor color = colorOf(state);
    if (color.isValid())
      setFormat(0, static_cast<int>(text.size()), formatOf(color));
  }

  // A ";" comment: Green to the end.
  const qsizetype comment = commentStart(text);
  if (comment >= 0)
    setFormat(static_cast<int>(comment),
              static_cast<int>(text.size() - comment), formatOf(kCommentColor));

  setCurrentBlockState(state);
}

} // namespace sch::app
