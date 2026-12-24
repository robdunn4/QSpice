#include "PaneTitleBar.h"

#include <QActionGroup>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QStyle>
#include <QToolButton>

PaneTitleBar::PaneTitleBar(QDockWidget *dock, const QString &title)
    : QWidget(dock), dock_(dock) {
  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setContentsMargins(4, 2, 2, 2);
  layout->setSpacing(2);

  label_ = new QLabel(title, this);
  layout->addWidget(label_, 1);

  // --- The down-arrow menu ---
  QToolButton *menuBtn = new QToolButton(this);
  menuBtn->setArrowType(Qt::DownArrow);
  menuBtn->setAutoRaise(true);
  menuBtn->setPopupMode(QToolButton::InstantPopup);
  menuBtn->setToolTip(tr("Window Position"));

  QMenu *menu = new QMenu(menuBtn);

  QActionGroup *placement = new QActionGroup(menu);
  placement->setExclusive(true);

  QAction *floatingAct = menu->addAction(tr("&Floating"));
  floatingAct->setCheckable(true);
  placement->addAction(floatingAct);

  QAction *dockingAct = menu->addAction(tr("&Docking"));
  dockingAct->setCheckable(true);
  placement->addAction(dockingAct);

  // Listed because QSpice lists them; disabled because neither means
  // anything for these panes -- QSpice grays them too.
  QAction *tabbedAct = menu->addAction(tr("&Tabbed Document"));
  tabbedAct->setEnabled(false);

  QAction *autoHideAct = menu->addAction(tr("&Auto Hide"));
  autoHideAct->setEnabled(false);

  QAction *hideAct = menu->addAction(tr("&Hide"));

  menuBtn->setMenu(menu);
  layout->addWidget(menuBtn);

  // The checks are read from the dock each time the menu opens, rather
  // than tracked, so they cannot go stale when the dock is floated by
  // dragging its title bar instead of through this menu.
  connect(menu, &QMenu::aboutToShow, this, [this, floatingAct, dockingAct]() {
    floatingAct->setChecked(dock_->isFloating());
    dockingAct->setChecked(!dock_->isFloating());
  });

  connect(floatingAct, &QAction::triggered, this,
          [this]() { dock_->setFloating(true); });
  connect(dockingAct, &QAction::triggered, this,
          [this]() { dock_->setFloating(false); });
  // Through the dock's toggle action, not hide(): its `triggered` is how
  // the window tells the USER's hide from one Qt makes itself.
  connect(hideAct, &QAction::triggered, this,
          [this]() { dock_->toggleViewAction()->trigger(); });

  // --- Close ---
  QToolButton *closeBtn = new QToolButton(this);
  closeBtn->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
  closeBtn->setAutoRaise(true);
  closeBtn->setToolTip(tr("Hide"));
  layout->addWidget(closeBtn);

  connect(closeBtn, &QToolButton::clicked, this,
          [this]() { dock_->toggleViewAction()->trigger(); });
}
