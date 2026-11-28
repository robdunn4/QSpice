#include "PropMenu.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QObject>
#include <QUndoCommand>
#include <QUndoStack>

#include <RenderStyle.h>
#include <SchItemBase.h>
#include <SchItemNet.h>
#include <SchItemText.h>

#include "LineWidthMenu.h"
#include "SchColorDlg.h"
#include "SetColorCmd.h"
#include "SetFontSizeCmd.h"
#include "SetLineStyleCmd.h"

using sch::render::RenderStyle;
using sch::render::SchItemBase;
using sch::render::SchItemNet;
using sch::render::SchItemText;

namespace {

// A ground's name is never drawn: its size changes nothing visible.
bool isGround(const SchItemBase *item) {
  const SchItemNet *net = dynamic_cast<const SchItemNet *>(item);
  return net != nullptr && net->isGroundSymbol();
}

// Which of QSpice's lists an element's sizes come from: a top-level text
// element (directive, comment) the text list; an attribute, a net label
// or a pin label the label list.
FontSizeMenu::List listOf(const SchItemBase *item) {
  const bool topText = dynamic_cast<const SchItemText *>(item) != nullptr &&
                       item->parentItem() == nullptr;
  return topText ? FontSizeMenu::List::Text : FontSizeMenu::List::Label;
}

} // namespace

PropMenu::PropMenu(const QList<SchItemBase *> &items, const Target &how)
    : subjects(items), target(how) {}

PropMenu::~PropMenu() = default;

QString PropMenu::counted(const QString &label, qsizetype count) {
  if (count <= 1) return label;
  return QObject::tr("%1 [%2 items]").arg(label).arg(count);
}

bool PropMenu::owns(const QAction *act) const {
  if (act == nullptr) return false;
  if (acts.contains(act)) return true;

  const QMenu *owner = qobject_cast<const QMenu *>(act->parent());
  return owner != nullptr && menus.contains(owner);
}

void PropMenu::addFontSize(QMenu &menu, const QIcon &icon) {
  fontItems.clear();
  bool groundsOnly = false;

  for (SchItemBase *item : subjects) {
    if (item == nullptr || item->fontSize() <= 0.0) continue;
    if (isGround(item)) {
      groundsOnly = true;
      continue;
    }
    fontItems.append(item);
  }

  if (fontItems.isEmpty()) {
    // A ground alone: shown, but disabled -- as it always was.
    if (groundsOnly) {
      QMenu *dead = menu.addMenu(icon, QObject::tr("Font &Size"));
      dead->setEnabled(false);
    }
    return;
  }

  // One list when they agree on it; Custom alone when they do not.
  FontSizeMenu::List list = listOf(fontItems.first());
  for (const SchItemBase *item : fontItems)
    if (listOf(item) != list) list = FontSizeMenu::List::Mixed;

  // The current size only when every one has it.
  const double first   = fontItems.first()->fontSize();
  double       current = first;
  for (const SchItemBase *item : fontItems)
    if (!FontSizeMenu::sameSize(item->fontSize(), first)) current = 0.0;

  QMenu *fontMenu =
      menu.addMenu(icon, counted(QObject::tr("Font &Size"), fontItems.size()));
  menus.append(fontMenu);

  fontSizes = std::make_unique<FontSizeMenu>(fontMenu, list, current, first);

  QObject::connect(fontMenu, &QMenu::triggered, fontMenu, [this](QAction *act) {
    double size = 0.0;
    if (fontSizes != nullptr && fontSizes->chosenSize(act, target.parent, size))
      applyFontSize(size);
  });
}

void PropMenu::applyFontSize(double size) {
  if (fontItems.isEmpty()) return;

  // While EDITING: straight onto the element, and the editor told.
  if (target.liveFontSize && fontItems.size() == 1) {
    fontItems.first()->setFontSize(size);
    target.liveFontSize(size);
    return;
  }

  if (target.undoStack == nullptr) return;

  if (fontItems.size() == 1) {
    SchItemBase *item = fontItems.first();
    target.undoStack->push(new SetFontSizeCmd(item, item->fontSize(), size));
    return;
  }

  QUndoCommand *group =
      new QUndoCommand(counted(QObject::tr("Font Size"), fontItems.size()));
  for (SchItemBase *item : fontItems)
    new SetFontSizeCmd(item, item->fontSize(), size, group);
  target.undoStack->push(group);
}

void PropMenu::addTextColor(QMenu &menu, const QIcon &icon) {
  QList<SchItemBase *> items;
  for (SchItemBase *item : subjects)
    if (item != nullptr && item->textColorRaw() >= 0) items.append(item);

  addColor(menu, icon, ColorField::Text, QObject::tr("Text &Color..."), items);
}

void PropMenu::addLineColors(QMenu &menu, const QIcon &lineIcon,
                             const QIcon &fillIcon) {
  QList<SchItemBase *> lined;
  QList<SchItemBase *> filled;

  for (SchItemBase *item : subjects) {
    if (item == nullptr) continue;
    if (item->lineColorRaw() >= 0) lined.append(item);
    if (item->fillColorRaw() >= 0) filled.append(item);
  }

  addColor(menu, lineIcon, ColorField::Line, QObject::tr("Line C&olor..."),
           lined);
  addColor(menu, fillIcon, ColorField::Fill, QObject::tr("F&ill Color..."),
           filled);
}

void PropMenu::addColor(QMenu &menu, const QIcon &icon, ColorField field,
                        const QString              &label,
                        const QList<SchItemBase *> &items) {
  if (items.isEmpty()) return;

  QAction *act = menu.addAction(icon, counted(label, items.size()));
  acts.append(act);

  QObject::connect(act, &QAction::triggered, act,
                   [this, field, items]() { applyColor(field, items); });
}

void PropMenu::applyColor(ColorField field, const QList<SchItemBase *> &items) {
  if (items.isEmpty()) return;

  const std::function<int(const SchItemBase *)> rawOf =
      [field](const SchItemBase *item) {
        if (field == ColorField::Line) return item->lineColorRaw();
        if (field == ColorField::Fill) return item->fillColorRaw();
        return item->textColorRaw();
      };

  // The FIRST element's value opens the dialog: a mixed group has no
  // single current color, and showing one of them beats showing none.
  // "Default" gives each element its own.
  SchItemBase *first = items.first();

  SchColorDlg::Field dlgField    = SchColorDlg::Field::Line;
  SetColorCmd::Field cmdField    = SetColorCmd::Field::Line;
  QColor             typeDefault = RenderStyle::current().graphicAnnotation;

  if (field == ColorField::Fill) {
    dlgField    = SchColorDlg::Field::Fill;
    cmdField    = SetColorCmd::Field::Fill;
    typeDefault = RenderStyle::current().solidAnnotationFill;
  } else if (field == ColorField::Text) {
    dlgField    = SchColorDlg::Field::Text;
    cmdField    = SetColorCmd::Field::Text;

    // The swatch beside "Default" is what the elements draw in by
    // default -- each element says, since that differs by kind (a
    // comment, an attribute, a pin label). Elements that differ give no
    // single color: the dialog shows "mixed" (an invalid color).
    typeDefault = first->defaultTextColor();
    for (const SchItemBase *item : items) {
      if (item->defaultTextColor().rgb() == typeDefault.rgb()) continue;

      typeDefault = QColor();
      break;
    }
  }

  int chosen = 0;
  if (!SchColorDlg::choose(target.parent, dlgField, rawOf(first), typeDefault,
                           chosen, static_cast<int>(items.size())))
    return;

  // While EDITING: straight onto the element, and the editor told.
  if (field == ColorField::Text && target.liveColor && items.size() == 1) {
    first->setTextColorRaw(chosen);
    target.liveColor();
    return;
  }

  if (target.undoStack == nullptr) return;

  QList<int> oldValues;
  for (const SchItemBase *item : items) oldValues.append(rawOf(item));

  SetColorCmd *cmd = new SetColorCmd(items, cmdField, oldValues, chosen);
  cmd->setText(counted(cmd->text(), items.size()));
  target.undoStack->push(cmd);
}

void PropMenu::addLineStyle(QMenu &menu) {
  QList<SchItemBase *> items;
  for (SchItemBase *item : subjects)
    if (item != nullptr && item->lineWidth() >= 0) items.append(item);

  if (items.isEmpty()) return;

  // Ticked only when every element agrees -- with a mixed group there
  // is no single current value to show.
  int width = items.first()->lineWidth();
  int type  = items.first()->lineType();
  for (const SchItemBase *item : items) {
    if (item->lineWidth() != width) width = -1;
    if (item->lineType() != type) type = -1;
  }

  const Target                                           how = target;
  const std::function<void(SetLineStyleCmd::Field, int)> push =
      [how, items](SetLineStyleCmd::Field which, int value) {
        if (how.undoStack == nullptr) return;

        QList<int> oldValues;
        for (const SchItemBase *item : items)
          oldValues.append(which == SetLineStyleCmd::Field::Width
                               ? item->lineWidth()
                               : item->lineType());

        SetLineStyleCmd *cmd =
            new SetLineStyleCmd(items, which, oldValues, value);
        cmd->setText(counted(cmd->text(), items.size()));
        how.undoStack->push(cmd);
      };

  // --- Width: 0 is "Default", taking CADlineWidth from the registry ---
  //
  // Shown as EXAMPLES, drawn in the current style, as QSpice lists them
  // (Robert, 2026-10-25) -- LineWidthMenu.
  QMenu *widthMenu =
      menu.addMenu(counted(QObject::tr("Line &Width"), items.size()));
  menus.append(widthMenu);
  LineWidthMenu::addSamples(
      widthMenu, width, type, QObject::tr("Default"),
      [push](int w) { push(SetLineStyleCmd::Field::Width, w); });

  // --- Style: the five Windows pen styles QSpice offers ---
  QMenu *styleMenu =
      menu.addMenu(counted(QObject::tr("Line St&yle"), items.size()));
  menus.append(styleMenu);
  LineWidthMenu::addStyleSamples(styleMenu, type, width, [push](int t) {
    push(SetLineStyleCmd::Field::Type, t);
  });
}
