#pragma once

#include <QDialog>
#include <QStringList>

class QListWidget;
class QPushButton;

// Symbol & IP browser > Edit User-Supplied Directories: the user's own
// symbol folders as a list to add to, remove from and reorder. The
// order is the order the browser shows them in.
//
// Edits a COPY: nothing changes until OK, and Cancel discards. A folder
// already in the list cannot be added again -- see
// sch::link::prefs::sameDirectory().
//
// No signals or slots of its own (buttons are wired to lambdas), so no
// Q_OBJECT and nothing for moc.
class UserSymDirsDlg : public QDialog {
public:
  explicit UserSymDirsDlg(const QStringList &dirs, QWidget *parent = nullptr);

  // The list as edited; meaningful after exec() returns Accepted.
  QStringList dirs() const;

protected:
  void addDir();
  void removeDir();
  void moveSel(int step);
  void updtButtons();

  QListWidget *list      = nullptr;
  QPushButton *removeBtn = nullptr;
  QPushButton *upBtn     = nullptr;
  QPushButton *downBtn   = nullptr;
};
