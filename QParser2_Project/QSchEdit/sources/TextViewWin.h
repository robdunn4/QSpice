#pragma once

#include <QColor>
#include <QMainWindow>
#include <QString>
#include <QStringList>

#include <functional>

class QAction;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QFont;
class QTextDocument;

// A general-purpose text window: shows a block of text and saves it.
//
// Built for View > Netlist, but knows nothing about netlists -- the
// caller supplies the title, the Save As file types and a suggested
// file name, and fills the text in when it has it. That keeps it usable
// for anything else that produces text (simulation logs, .op output)
// and leaves room for the Open / New that QSpice's own viewer has.
//
// A separate top-level window, owned by the main window, deleted when
// closed. Read-only for now. No menu: Save As... and Close at the bottom
// right (Robert, 2026-11-16); Ctrl+S and Ctrl+Shift+S both Save As.
// Refresh, left of them, only where the owner can make the text again
// (setRefreshHandler()).  A button at the left -- Show Schematic for a
// netlist -- only where the owner gives one (setShowSourceHandler()).
//
// Saved text uses Windows line endings, in the encoding the text
// arrived in (see setText), so a saved netlist matches what QUX itself
// would have written.
class TextViewWin : public QMainWindow {
  Q_OBJECT

public:
  enum class Encoding { Utf8, Ansi };

  explicit TextViewWin(QWidget *parent = nullptr);

  // The name shown in the title bar until the text is saved; after
  // that, the file's name.
  void setDocTitle(const QString &title);

  // Save As file types, each in QFileDialog form, e.g.
  // "Netlist Files (*.cir *.net *.sp)". The first is the default.
  void setFileFilters(const QStringList &filters);

  // Where Save As starts the first time: a folder plus file name.
  void setSuggestedPath(const QString &path);

  // The content. Enables saving.
  void setText(const QString &text, Encoding enc = Encoding::Utf8);

  // Content whose exact BYTES matter (a netlist): `shown` is displayed,
  // and Save writes `raw` verbatim -- no re-encoding, no line-ending
  // change. The window is read-only, so the two cannot drift apart.
  void setRawText(const QByteArray &raw, const QString &shown);

  // A note shown under the text -- progress, warnings, or an error in
  // place of the text. Empty hides it.
  void setMessage(const QString &message);

  bool saveAs();

  // A Refresh button, left of Save As, that calls `handler` -- for text
  // that can be made again (a netlist).  Without one, no button.
  void setRefreshHandler(std::function<void()> handler);

  // While new text is being made: Refresh disabled, so it cannot start
  // a second run.
  void setRefreshing(bool busy);

  // A button at the left of the row, `label` on it, that calls `handler`
  // -- to bring back the window the text came from: the netlist window's
  // Show Schematic, as the BOM has.  Without one, no button.
  void setShowSourceHandler(const QString        &label,
                            std::function<void()> handler);

  // The text's document, for a caller that colors it: The netlist's
  // highlighter (SchApp's NetlistHighlighter), which the document owns.
  QTextDocument *document() const;

  // The text's font, in place of the system's fixed-width font: Courier
  // New Bold for a netlist, as QSpice's netlist window shows it.
  void setTextFont(const QFont &font);

  // The text box's background and text, in place of the palette's: The
  // netlist keeps QSpice's colors on white even when Windows shows apps
  // dark, since its highlighter's colors are QSpice's (Robert,
  // 2026-12-24).
  void setPaperColors(const QColor &paper, const QColor &ink);

protected:
  bool writeTo(const QString &path);
  void updtTitle();

  // The first extension of a filter, e.g. ".cir" from
  // "Netlist Files (*.cir *.net *.sp)"; empty for "*.*".
  static QString defaultSuffix(const QString &fileFilter);

  QPlainTextEdit *textEdit   = nullptr;
  QLabel         *messageLbl = nullptr;
  QPushButton    *saveAsBtn  = nullptr;
  QPushButton    *refreshBtn = nullptr; // hidden without a handler
  QPushButton    *showSrcBtn = nullptr; // hidden without a handler
  QAction        *saveAsAct  = nullptr; // Ctrl+S, Ctrl+Shift+S

  QString     docTitle;
  QString     filePath; // empty until saved
  QString     suggestedPath;
  QStringList fileFilters;
  Encoding    encoding = Encoding::Utf8;
  QByteArray  rawBytes; // set by setRawText(): written verbatim
  bool        haveRaw = false;

  std::function<void()> refreshHandler;
  std::function<void()> showSrcHandler;
};
