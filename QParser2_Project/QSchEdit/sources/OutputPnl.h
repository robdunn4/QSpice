#pragma once

#include <QTabWidget>

class QPlainTextEdit;

// Bottom output pane, shown/hidden via View > Output: the "Simulation",
// "Post Process" and "Compile" consoles (the last a DLL block's
// compiler's messages -- see DllTools). Read-only, fixed-width, as QSpice's
// own.
//
// The simulator and QPOST send their console text as window messages
// (see IpcMsg); MainWin decodes them and appends here.
//
// Each console's right-click menu is the standard one -- Copy, Select
// All -- plus Clear, for that console only. Ctrl+C and Ctrl+A work while
// a console has focus: it claims them before the window's own Copy and
// Select All can.
class OutputPnl : public QTabWidget {
  Q_OBJECT

public:
  // Messages: what the editor itself reports while working -- LOOKUP
  // symbols that could not be resolved, say -- as QSpice's message area
  // does.
  enum class Console { Simulation, PostProcess, Compile, Messages };

  explicit OutputPnl(QWidget *parent = nullptr);

  // Appends text as it came -- QSpice's "\n" line ends, possibly several
  // lines, possibly no line end at all. Kept scrolled to the end unless
  // the user has scrolled up to read something.
  void append(Console console, const QString &text);

  // Appends one line of our own commentary, on a line of its own.
  void appendLine(Console console, const QString &line);

  void clear(Console console);

  // A console's whole text, for a diagnostic report.
  QString text(Console console) const;
  void clearAll();

  // Brings that console's tab to the front.
  void showConsole(Console console);

protected:
  QPlainTextEdit *edit(Console console) const;

  // A console: read-only, fixed-width, with the menu and keys above.
  QPlainTextEdit *makeConsole();
  void            showMenu(QPlainTextEdit *console, const QPoint &pos);

  // Ctrl+C and Ctrl+A in a console.
  bool eventFilter(QObject *watched, QEvent *event) override;

  QPlainTextEdit *simEdit     = nullptr;
  QPlainTextEdit *postEdit    = nullptr;
  QPlainTextEdit *compileEdit = nullptr;
  QPlainTextEdit *msgEdit     = nullptr;
};
