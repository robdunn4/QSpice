#pragma once

#include <QDialog>
#include <QString>

class QPlainTextEdit;
class QLabel;
class QToolButton;
class QPushButton;

// Editing a symbol's LIBRARY FILE string in something better than a
// one-line cell.
//
// The field holds ONE line of text with no CR or LF, and means one of
// two things, decided by a leading vertical bar:
//
//   no bar   a FILE NAME, taken literally
//   bar      the subcircuit TEXT itself, with newlines encoded "\n"
//
// The distinction is not cosmetic: a file name can contain a backslash
// followed by n -- C:\new\test.lib -- so decoding unconditionally would
// break the very paths this field usually holds. Decoding applies ONLY
// to bar-prefixed text.
//
// In embedded text, QSpice reads every "\n" as a line break and has no
// escape for a backslash (EmbedTests, 2026-12-12).  A backslash before
// 'n' therefore cannot be stored: OK changes it to '/' and says so.  An
// earlier "\\" escape here was QSchEdit's own.  QSpice never undid
// it.
//
// The bar is NOT shown (Robert, 2026-11-15): stored embedded text opens
// without it, and OK adds it. Which of the two the text is follows from
// the text itself -- see looksEmbedded() -- and the status line always
// says which OK will store.
class SchLibFileDlg : public QDialog {
  Q_OBJECT

public:
  // `raw` is the field exactly as stored. Returns it the same way.
  // `relativeLinks`: whether Link Relative is offered -- not for a SYMBOL,
  // which has no schematic folder for QSpice to resolve one against.
  SchLibFileDlg(const QString &raw, const QString &schematicDir,
                QWidget *parent = nullptr, bool relativeLinks = true);

  ~SchLibFileDlg() override;

  QString rawText() const;

  // Runs the dialog; false if canceled.
  static bool edit(QWidget *parent, const QString &raw,
                   const QString &schematicDir, QString &chosen,
                   bool relativeLinks = true);

  // --- The encoding, shared with whoever else needs it ---

  // Decodes a stored string for display: "\n" becomes a newline.  Only
  // meaningful for bar-prefixed text.
  static QString decodeLines(const QString &stored);

  // The reverse, for storing.  A backslash before 'n' must be gone
  // already (ModelText::fixLineBreakEscapes()).
  static QString encodeLines(const QString &text);

  // How Link to File writes the path it picks: the NAME alone, RELATIVE
  // to the schematic's folder, or the FULL path. QSpice resolves a
  // relative one against the schematic's folder (Robert).
  enum LinkKind { LinkName = 0, LinkRelative = 1, LinkFull = 2 };

  // The kind the Link button repeats: the last one used, in any running
  // instance (AppInstances::broadcastLibLinkKind) -- never saved.
  static void setLinkKind(int kind);

  static bool isEmbedded(const QString &raw) {
    return raw.startsWith(QLatin1Char('|'));
  }

  // Whether text typed or loaded into the editor (no bar) is a LIBRARY to
  // embed rather than a file name: several lines, or a first line that
  // is a SPICE statement or comment (".model ...", "* ..."). Leading and
  // trailing blank lines do not count.
  static bool looksEmbedded(const QString &text);

  // `text` without its leading and trailing BLANK lines (empty, or only
  // spaces and tabs). The lines kept are left exactly as written.
  static QString withoutBlankEnds(const QString &text);

protected:
  void onLoadFile();
  void onLinkFile(int kind);
  void onSaveAs();
  void onClear();

  // Remove Comments: The text as QSpice would embed it (ModelText::
  // logicalLines()), as one edit the editor's undo takes back.  Enabled
  // while embedded text has comments.
  void         onRemoveComments();
  QPushButton *removeCommentsBtn = nullptr;

  // OK: A backslash before 'n' changed to '/' first and the user told.
  void accept() override;

  void updtStatus();

  // Where file dialogs open. Starts at the schematic's own folder and
  // follows the last file loaded or saved -- for this SESSION only,
  // deliberately: with several instances running, a directory written
  // to the settings file would be fought over.
  static QString lastDir;

  static int linkKind; // see setLinkKind()

  // The Link button: a click repeats `linkKind`, its arrow offers all
  // three. Its label names the kind a click will use.
  QToolButton *linkBtn = nullptr;
  void         updtLinkBtn();

  // What Link stores for the picked file `path`, written as `kind` says;
  // `note` gets what the status line should add (or is cleared).
  QString linkText(const QString &path, int kind, QString &note) const;

  // Said after a link, for as long as the text is still that link: a
  // name QSpice may not find, a relative path that had to be full.
  QString linkedText;
  QString linkNote;

  QPlainTextEdit *editor = nullptr;
  QLabel         *status = nullptr;

  QString schematicDir;

  // Link Relative may be used: allowed, and a folder to be relative to.
  bool relativeOk = true;
};
