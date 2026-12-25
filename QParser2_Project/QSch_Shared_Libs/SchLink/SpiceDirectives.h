#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

// The few SPICE directives the GUI itself must act on, read from the
// netlist QSpice makes (QUX -Netlist) rather than from the schematic's
// text (Robert, 2026-12-23).  The netlist is QSpice's own answer to which
// text is a directive: Comments are gone and continuation lines are
// resolved.
//
// Only TOP-LEVEL statements count: Lines inside a .subckt ... .ends block
// are skipped, and .include and .lib files are not opened.  QSpice's
// help does not say which statements its GUI reads, so this is the
// cautious reading.
//
// One directive so far: .option (also .options, .opt, or .opts, which
// QSpice accepts alike).  QSpice's help says the GUI reads FASTMATH from
// it to choose the simulator.  More are added here as functions of their
// own.
//
// The keyword handling is shared: keyword() and the keyword table also
// serve SchApp's NetlistHighlighter, so the parser and the colors never
// disagree.
namespace sch::link::directives {

// The netlist's top-level statements, in order: Continuation lines ("+")
// joined to the line they continue, comment lines ("*") and blank lines
// dropped, and a trailing ";" comment cut off.  The first line, SPICE's
// title line, is skipped.
QStringList topLevelStatements(const QString &netlist);

// A statement's first word, upper case: ".SUBCKT", ".OPTION", "R1".
QString keyword(const QString &statement);

// What a dot keyword is, for the parser.  Other keywords are added to
// the table in SpiceDirectives.cpp as the GUI comes to need them.
enum class KeywordKind { Other, Option, Subckt, Ends };

// `word` as keyword() gives it.
KeywordKind keywordKind(const QString &word);

// The color QSpice's netlist window gives a line by its first word
// (Robert's screenshot, 2026-12-23) -- see SchApp's NetlistHighlighter.  Plain
// for element lines and for keywords QSpice leaves black, .tf and .plot among
// them.
enum class LineColor { Plain, Analysis, Directive, Model };

// `word` as keyword() gives it.
LineColor lineColor(const QString &word);

// One NAME=VALUE (or bare NAME) of an .option statement.
struct Option {
  QString name;  // upper case: "FASTMATH"
  QString value; // as written, quotes kept; empty for a bare NAME
};

// Every option of every .option statement in `statements`, in order.
// Spaces around "=" are allowed.
QList<Option> options(const QStringList &statements);

// The value of option `name` (upper case) where it is given LAST -- the
// last one wins, as in QSpice's GUI (Robert's tests, 2026-12-23).  None
// if it is not given.  The simulator itself checks only the FIRST
// FASTMATH, and "first" is the order of the schematic file's records,
// which may not be the order on screen: See conflicts().
std::optional<QString> lastValue(const QList<Option> &options,
                                 const QString       &name);

// An option set more than once with different values, its values in
// netlist order (repeats included).
struct Conflict {
  QString     name; // upper case
  QStringList values;
};

// Every option `options` sets more than once with values that differ
// (ignoring case), in the order the options first appear.  A value
// merely repeated is no conflict.
QList<Conflict> conflicts(const QList<Option> &options);

// What a run and the netlist window say about them (Robert, 2026-12-23):
// One summary line, for the Simulation tab or the netlist window, and
// one line per option, for the Messages tab.
QString conflictSummary();
QString conflictLine(const Conflict &conflict); // "FASTMATH: false, then true."

// "true", "false", "1", or "0", in any case.  None for anything else.
std::optional<bool> boolValue(const QString &text);

// The option QSpice's GUI reads to choose the simulator: True for
// QSPICE64.exe, false for QSPICE80.exe.
inline constexpr const char *kFastMath = "FASTMATH";

} // namespace sch::link::directives
