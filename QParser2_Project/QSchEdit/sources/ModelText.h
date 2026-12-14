#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

// SPICE model text -- .model and .subckt -- read as QSpice's Autogenerate
// Symbol reads it, for a paste or a dropped file (Robert's tests,
// ModelPasteTests 1 to 5 and EmbedTests, 2026-12-12).
//
// Only reading here: AutoSymbol builds the symbol.  AutoSymbolDlg asks
// the user.
//
// AS QSPICE READS IT:
//   - Comment lines (a '*' as the first character that is not a space)
//     and blank lines are dropped.
//   - ';' and '//' end a line: What follows them is dropped, with the
//     spaces before them.  '$' does NOT.
//   - A line starting with '+' continues the one before: Joined with
//     one space.
//   - The first .model, or the first .subckt, is the one used.
//
// QSpice embeds the text that way, without its comments.  QSchEdit keeps
// them unless told not to (Exclude Comments): They can be read in the
// library file dialog.  A subcircuit's often say what its pins do.
// QSpice reads embedded comments, continuation lines, and blank lines
// without trouble (EmbedTests E1 and E2).
namespace ModelText {

// The text of a file or of the clipboard: UTF-8 if the bytes are valid
// UTF-8, otherwise Windows-1252.  A leading byte order mark is removed.
QString decode(const QByteArray &bytes);

// Whether bytes, the start of a file, look like something other than
// text: A NUL byte among them.
bool looksBinary(const QByteArray &head);

// Whether `text` starts, after blank lines and comment lines, with a
// .model or .subckt line (any case).  Cheap: Only the start is looked
// at.
bool isModelText(const QString &text);

// Whether the file at `path` is model text, by its start: Not binary
// and isModelText().  Reads at most kFileHeadBytes, enough for a long
// vendor header of comments.
inline constexpr qint64 kFileHeadBytes = 65536;
bool                    isModelFile(const QString &path);

// A .model line.
struct Model {
  QString     name;             // As written
  QString     type;             // Upper case:  "NPN", "VDMOS", ...
  bool        pChannel = false; // VDMOS's "pchan"
  QStringList lines;            // As embedded
};

// A .subckt and its lines.
struct Subckt {
  QString     name;   // As written
  QStringList pins;   // In order, as written
  QString     params; // The parameter text, as QSpice shows it; may be empty
  QStringList lines;  // As embedded: To .ends, its header without the
                      // parameters
};

// What the text holds.
struct Contents {
  bool        hasModel  = false;
  bool        hasSubckt = false;
  Model       model;  // The first .model
  Subckt      subckt; // The first .subckt
  QStringList lines;  // All of it, as embedded; the first .subckt's header
                      // without its parameters
};

// `keepComments`:
//   false  As QSpice embeds the text: Statements only, continuation
//          lines joined.
//   true   As written:  The comments before the .model or .subckt (back
//          to the statement before it), those among its lines, and
//          continuation lines as they are.  Runs of blank lines become
//          one.  The .subckt line still loses its parameters but keeps
//          its comment.
Contents read(const QString &text, bool keepComments);

// The logical lines of `text`: Comments and blank lines dropped,
// continuation lines joined.  What Exclude Comments embeds.
QStringList logicalLines(const QString &text);

// Whether `text` has comments:  Comment lines, or ';' or '//' comments.
bool hasComments(const QString &text);

// QSpice reads every backslash followed by 'n' in embedded text as a
// line break, even in a path (EmbedTests E3 to E5).  It has no escape
// for one.  Such a backslash is changed to '/', which QSpice and Windows
// take in paths too.  Returns how many lines changed.
int fixLineBreakEscapes(QStringList &lines);

} // namespace ModelText
