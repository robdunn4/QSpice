#pragma once

#include <QWidget>

class QDockWidget;
class QLabel;

// Title bar for a dockable pane, laid out as QSpice's are: the title,
// then a down-arrow menu, then a close button.
//
// The menu offers Floating / Docking as a pair, plus Tabbed Document and
// Auto Hide -- shown but disabled, since QSpice grays them too in this
// context -- and Hide.
//
// Everything it does is done to the dock it is given, through lambdas,
// so it declares no signals and needs no meta-object.
class PaneTitleBar : public QWidget {
public:
  PaneTitleBar(QDockWidget *dock, const QString &title);

private:
  QDockWidget *dock_  = nullptr;
  QLabel      *label_ = nullptr;
};
