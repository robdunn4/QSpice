#pragma once

#include <QDialog>
#include <QIcon>

class QLabel;
class QListWidget;

// The toolbar's New: "Start a New File", as QSpice asks it (Robert,
// 2026-12-05). A list of the kinds of file -- Schematic, Symbol and
// ASCII File, each with File > New's picture -- a line describing the
// one selected, and Cancel and OK. Schematic is selected first; a
// double-click is OK.
//
// The dialog only asks; the caller starts the file.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class NewFileDlg : public QDialog {
public:
  enum class Kind { Schematic, Symbol, AsciiFile };

  // The pictures: File > New Schematic's, New Symbol's and New ASCII
  // File's.
  NewFileDlg(const QIcon &schematic, const QIcon &symbol, const QIcon &ascii,
             QWidget *parent = nullptr);

  // The kind selected.
  Kind chosen() const;

protected:
  // Shows the selected kind's description.
  void showDescription();

  QListWidget *list        = nullptr;
  QLabel      *description = nullptr;
};
