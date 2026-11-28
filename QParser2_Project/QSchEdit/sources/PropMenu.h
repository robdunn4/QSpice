#pragma once

#include <QList>
#include <QString>

#include <functional>
#include <memory>

#include "FontSizeMenu.h"

class QAction;
class QIcon;
class QMenu;
class QUndoStack;
class QWidget;

namespace sch::render {
class SchItemBase;
}

// The PROPERTY entries of a context menu -- Font Size, Text Color, Line
// Width, Line Style, Line Color, Fill Color -- for one element or many.
//
// Every menu gets them from here, so one element and a group behave
// alike. Each entry appears only when some subject HAS that property,
// and changes only those that do: a box, a line and a wire selected get
// Line Color for the box and the line, and the wire is skipped. Where
// the entry would change more than one element it says so -- "Text
// &Color... [3 items]" -- and the change is one undo step named the
// same way. A current value is shown (checked) only when every element
// it would change agrees.
//
// The entries act when triggered, during the menu's exec(): build the
// menu, add these, exec() it, and ignore a chosen action owns() claims.
// The object must outlive the exec().
//
// No Q_OBJECT, so no moc.
class PropMenu {
public:
  // How a choice is applied.
  struct Target {
    QWidget    *parent    = nullptr; // for the dialogs
    QUndoStack *undoStack = nullptr;

    // While EDITING (one subject, the edited element): the change goes
    // straight onto the element -- the session commits as one step --
    // and these keep the open editor in step. Unset otherwise.
    std::function<void(double)> liveFontSize; // given the new size
    std::function<void()>       liveColor;
  };

  PropMenu(const QList<sch::render::SchItemBase *> &subjects,
           const Target                            &target);
  ~PropMenu();

  // Font Size: QSpice's list for the subjects' kind -- see FontSizeMenu.
  // A ground's name is never drawn, so a ground alone gets the entry
  // disabled.
  void addFontSize(QMenu &menu, const QIcon &icon);

  // Text Color, for whatever has one (a net label has none).
  void addTextColor(QMenu &menu, const QIcon &icon);

  // Line Width and Line Style, drawn as examples (LineWidthMenu).
  void addLineStyle(QMenu &menu);

  // Line Color and Fill Color.
  void addLineColors(QMenu &menu, const QIcon &lineIcon, const QIcon &fillIcon);

  // Whether `act` is one of this object's entries -- already acted on.
  bool owns(const QAction *act) const;

  // `label` as an entry changing `count` elements: "Text &Color... [3
  // items]"; unchanged for one.
  static QString counted(const QString &label, qsizetype count);

protected:
  enum class ColorField { Line, Fill, Text };

  void addColor(QMenu &menu, const QIcon &icon, ColorField field,
                const QString                           &label,
                const QList<sch::render::SchItemBase *> &items);

  void applyFontSize(double size);
  void applyColor(ColorField                               field,
                  const QList<sch::render::SchItemBase *> &items);

  QList<sch::render::SchItemBase *> subjects;
  Target                            target;

  QList<sch::render::SchItemBase *> fontItems; // see addFontSize()
  std::unique_ptr<FontSizeMenu>     fontSizes;

  QList<const QAction *> acts;  // owns()
  QList<const QMenu *>   menus; // owns(): the submenus' entries
};
