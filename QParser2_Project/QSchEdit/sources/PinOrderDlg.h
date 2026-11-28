#pragma once

#include <QDialog>
#include <QList>
#include <QStringList>

class QListWidget;
class QPushButton;
class QWidget;

// A RECORD ORDER to rearrange, by dragging a row or with Move Up and
// Move Down:
//
//   Pin Order        a hierarchical block's ports -- the order of their
//                    pin records, which is the order the subcircuit's
//                    nodes are netlisted in
//   Attribute Order  a symbol's or component's texts (Robert, 2026-11-20)
//                    -- where position is meaning: the first is the
//                    RefDes, the second a DLL's or hierarchical symbol's
//                    file name; the note says so
//
// Each row reads "position  name", and "(role)" after it where the caller
// gives that position one -- renumbered as rows move, since a role belongs
// to the place, not to the record.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class PinOrderDlg : public QDialog {
public:
  // `rowNames`: the records in their present order. `posRoles`: what each
  // POSITION means, by position; empty or short where none. `current`:
  // the row to start on -- the record whose menu it came from. On OK,
  // true, with `order` holding the original indices in their new order;
  // false on Cancel or when nothing moved.
  static bool edit(QWidget *parent, const QString &title, const QString &note,
                   const QStringList &rowNames, const QStringList &posRoles,
                   int current, QList<int> &order);

protected:
  PinOrderDlg(QWidget *parent, const QString &title, const QString &note,
              const QStringList &rowNames, const QStringList &posRoles,
              int current);

  void moveCurrent(int step);
  void updtButtons();

  // Every row's position and role, from where it now is.
  void renumber();

  QList<int> result() const;

  QStringList  names;
  QStringList  roles;
  QListWidget *list    = nullptr;
  QPushButton *upBtn   = nullptr;
  QPushButton *downBtn = nullptr;
};
