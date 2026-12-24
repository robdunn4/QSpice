#pragma once

#include <QList>

class QAction;
class QActionGroup;
class QMenu;
class QWidget;

// The Font Size submenu, shared by every kind of text -- directives,
// comments, attributes, net labels and pin labels -- whether the text is
// selected or being edited.
//
// QSpice offers two lists, by kind:
//
//   Label  attributes, net labels, pin labels
//          0.500 ... 1.360, fourteen steps
//   Text   directives and comments
//          0.650 ... 5.000, ten steps
//
// Above the list sits "Custom...", which opens a dialog for any size.
// When the current size is in neither list it is shown on that entry,
// "Custom (1.100)...", and checked. A listed current size is checked and
// disabled: picking it would change nothing. Sizes are compared to three
// decimals, as the menus show them and the file records them.
//
// No Q_OBJECT, so no moc.
class FontSizeMenu {
public:
  // Mixed: a GROUP holding both kinds -- no list is right for both, so
  // only Custom is offered (its arrows step through both lists).
  enum class List { Label, Text, Mixed };

  // The list for `list`, smallest first.
  static const QList<double> &sizes(List list);

  // Fills `menu` (an empty Font Size submenu) for elements whose size is
  // `current` -- or, for a group whose sizes differ, 0: nothing is then
  // checked or disabled, and Custom starts from `start`.
  FontSizeMenu(QMenu *menu, List list, double current, double start = 0.0);

  // True if `act` is one of this menu's entries.
  bool owns(const QAction *act) const;

  // The size `act` asks for: a listed entry's own, or, for Custom, what
  // the dialog returns. False if nothing should change -- the dialog was
  // cancelled or the size is the current one.
  bool chosenSize(const QAction *act, QWidget *parent, double &size) const;

  // Whether `a` and `b` are the same size to three decimals.
  static bool sameSize(double a, double b);

  // A dialog for any size. The arrows step through the kind's list and
  // stop at its ends; any value from 0.500 to 5.000 -- widened to take
  // `current` if that lies outside -- may be typed. False if cancelled.
  static bool askSize(QWidget *parent, List list, double current, double &size);

protected:
  List             list;
  double           current; // 0: a group's sizes differ
  double           start;   // Custom's starting value
  QAction         *customAct = nullptr;
  QList<QAction *> sizeActs;
};
