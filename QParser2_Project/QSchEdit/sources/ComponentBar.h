#pragma once

#include <QChar>
#include <QIcon>
#include <QList>
#include <QToolBar>

#include <functional>

class QAction;
class QMenu;
class QToolButton;

// The Components toolbar (Robert, 2026-12-05): a button for each of the
// built-in symbol hotkeys in kKeys -- G, R, D, C, L, J, M, Q and V -- in
// a row of its own, hidden in the symbol editor (MainWin).
//
// Each button shows its CURRENT symbol, as a picture drawn from the
// built-ins file itself (SchBuiltIns), with the symbol's description as
// its tooltip:
//
//   Click            places the current symbol, as if its key had been
//                    pressed and cycled to it: the same key then moves
//                    on to the next one.
//   Right-click, or  drops down the list of that key's symbols, each
//   the arrow        with its picture; the one picked becomes the
//                    button's current symbol, and is placed.
//
// Every button starts on its key's first symbol: the choice is not
// saved. Keyboard cycling does not change it.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class ComponentBar : public QToolBar {
public:
  // The hotkeys with a button, in toolbar order. Edit to add or move
  // one; a key whose built-ins file is missing or empty gets none.
  static constexpr const char *kKeys = "GRDCLJMQV";

  explicit ComponentBar(QWidget *parent = nullptr);

  // What a click or a pick asks for: place `key`'s symbol `index`.
  void setPlaceHandler(std::function<void(QChar key, int index)> handler);

  // Remakes the buttons from the built-ins as loaded now, each on its
  // first symbol.
  void rebuild();

  // Redraws every picture -- for new colors, or a light or dark palette
  // -- keeping each button's current symbol.
  void refreshIcons();

protected:
  struct Button {
    QChar        key;
    QToolButton *button  = nullptr;
    QAction     *action  = nullptr; // holds the button on the toolbar
    QMenu       *menu    = nullptr;
    int          current = 0;
    QList<QIcon> icons; // one per symbol, in file order
  };

  // Shows `entry`'s symbol `index` on its button, with its tooltip.
  void showCurrent(Button &entry);

  // Fills `entry`'s list from its icons and the built-ins.
  void fillMenu(Button &entry);

  // The Button for `key`; null if it has none.
  Button *find(QChar key);

  // A right-click on a button opens its list rather than the toolbar's
  // menu.
  bool eventFilter(QObject *watched, QEvent *event) override;

  QList<Button>                             buttons;
  std::function<void(QChar key, int index)> place;
};
