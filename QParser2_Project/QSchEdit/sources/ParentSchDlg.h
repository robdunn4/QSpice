#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

class QListWidget;
class QPushButton;
class QWidget;

// Open Parent Schematic's choice: the schematics found to hold a block
// that opens this one (sch::core::hier::findParents()), to open one of,
// or a new parent to create.
//
//   Open                  the selected parent (double-click does the same)
//   Create New Parent...  a new schematic with one block for this one
//   Cancel
//
// With no parents found, the list gives way to a sentence saying where
// was searched. No Q_OBJECT -- lambdas only -- so no moc.
class ParentSchDlg : public QDialog {
public:
  enum class Choice { Cancel, Open, Create };

  // `parents`: absolute paths; `openOnes`: those of them open in another
  // window, marked in the list. `childPath`: the schematic shown here.
  ParentSchDlg(const QStringList &parents, const QStringList &openOnes,
               const QString &childPath, QWidget *parent = nullptr);

  // What was chosen, once exec() returns; for Open, which parent.
  Choice  choice() const { return chosen; }
  QString parentPath() const { return chosenPath; }

protected:
  void finish(Choice choice);

  QListWidget *list    = nullptr;
  QPushButton *openBtn = nullptr;

  Choice  chosen = Choice::Cancel;
  QString chosenPath;
};
