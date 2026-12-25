#pragma once

#include <QSyntaxHighlighter>

class QTextDocument;

namespace sch::app {

// A netlist's colors as QSpice's netlist window shows them (Robert's
// screenshot, 2026-12-23), line by line:
//
// - The title line (the first) and "*" comment lines: Green.
// - A statement: By its first word (SchLink's directives::lineColor()):
//   Red for analyses and options, blue for other directives, navy for
//   .model, and plain for element lines and for the keywords QSpice
//   leaves black (.tf, .plot).  Case does not matter.
// - A "+" continuation line: The "+" gray, the rest the color of the
//   statement it continues.  A comment or blank line between them does
//   not interrupt it.
// - A ";" comment after a statement, outside double quotes: Green from
//   the ";" on.
//
// In SchApp, not SchLink, because it needs Qt GUI and SchLink is Qt
// Core only.  Owned by the document it colors.  No Q_OBJECT: Nothing of
// its own to signal, so no moc.
class NetlistHighlighter : public QSyntaxHighlighter {
public:
  explicit NetlistHighlighter(QTextDocument *document);

protected:
  void highlightBlock(const QString &text) override;
};

} // namespace sch::app
