// SchViewInteract's operations for a SYMBOL document -- see "A SYMBOL
// document" in SchViewInteract.h.

#include "SchViewInteract.h"

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QObject>
#include <QUndoStack>

#include <algorithm>
#include <cmath>
#include <memory>

#include <ItemPin.h>
#include <ItemText.h>
#include <ItemType.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchStringDecode.h>
#include <SchTextLayout.h>
#include <SelHiLiteItem.h>

#include "AddRemElemsCmd.h"
#include "DllBlock.h"
#include "InteractActivity.h"
#include "InteractController.h"
#include "InteractGesture.h"
#include "PinCmds.h"
#include "PinOrderDlg.h"
#include "PortTypeMenu.h"
#include "ViewNotice.h"

// SchRender names used in this file.
using sch::render::SchItemBase;
using sch::render::SchItemPin;
using sch::render::SchItemRect;
using sch::render::SelHiLiteItem;

namespace {

// QSpice's symbol pins sit on the electrical grid.
constexpr double kSymPinGrid = 100.0;

// A new symbol pin's label size: QSpice's own symbols' (the resistor's).
constexpr double kSymPinFont = 1.0;

// Attribute Order: the longest first line shown before it is cut short.
constexpr qsizetype kOrderNameMax = 30;

} // namespace

bool SchViewInteract::beginSymPinPlace() {
  if (!symbolDoc || view->scene() == nullptr || controller == nullptr)
    return false;

  exitLiveEdit();
  releaseFocus();

  controller->starting(InteractController::Activity::PinPlace);
  controller->enter(std::make_shared<PinPlaceActivity>(*this, nullptr));
  return true;
}

Point SchViewInteract::newSymPinPoint(const QPointF &scenePos) const {
  const double x = std::round(scenePos.x() / kSymPinGrid) * kSymPinGrid;
  const double y = std::round(scenePos.y() / kSymPinGrid) * kSymPinGrid;
  return Point(static_cast<int>(std::lround(x)),
               static_cast<int>(std::lround(y)));
}

QRectF SchViewInteract::symbolBox() const {
  QRectF best;
  if (view->scene() == nullptr) return best;

  double bestArea = 0.0;
  for (QGraphicsItem *item : view->scene()->items()) {
    if (item->parentItem() != nullptr) continue;

    const SchItemRect *rect = dynamic_cast<const SchItemRect *>(item);
    if (rect == nullptr || rect->node() == nullptr) continue;

    const QRectF box  = item->mapRectToScene(rect->elementRect()).normalized();
    const double area = box.width() * box.height();
    if (area <= bestArea) continue;

    bestArea = area;
    best     = box;
  }
  return best;
}

void SchViewInteract::setAllowOverlappingPins(bool on) {
  allowOverlapPins = on;
  notePinPlaces();
}

void SchViewInteract::changeAllowOverlappingPins(bool on) {
  if (on == allowOverlapPins) return;
  if (!symbolDoc || undoStack == nullptr || view->scene() == nullptr) {
    setAllowOverlappingPins(on);
    return;
  }

  undoStack->push(new SetPinOverlapCmd(
      on, view->scene(), view->viewport(),
      [this](bool allow) { allowOverlapPins = allow; },
      [this](const QString &text) { statusMsg(text); }));
}

void SchViewInteract::undoStep() {
  if (undoStack == nullptr || !undoStack->canUndo()) return;

  const QUndoCommand *top   = undoStack->command(undoStack->index() - 1);
  const auto          found = pinMerges.constFind(top);
  if (found != pinMerges.constEnd()) {
    const QList<std::shared_ptr<AddRemElemsCmd>> &merges = found.value();
    for (auto it = merges.crbegin(); it != merges.crend(); ++it) (*it)->undo();
  }

  undoStack->undo();
}

void SchViewInteract::notePinPlaces() {
  pinPlaces = symbolDoc ? SymPinOverlap::places(view->scene())
                        : SymPinOverlap::Places();
}

void SchViewInteract::mergeOverlapsAfter(const QUndoCommand *cmd) {
  if (cmd != nullptr && symbolDoc && !allowOverlapPins &&
      view->scene() != nullptr) {
    const SymPinOverlap::Merge merge =
        SymPinOverlap::plan(view->scene(), pinPlaces);

    if (!merge.removed.isEmpty()) {
      std::shared_ptr<AddRemElemsCmd> remove = std::make_shared<AddRemElemsCmd>(
          view->scene(), merge.removed, AddRemElemsCmd::Mode::Remove);
      remove->redo();
      pinMerges[cmd].append(remove);

      showViewNotice(
          view->viewport(),
          SymPinOverlap::mergedNotice(static_cast<int>(merge.removed.size())));
      statusMsg(merge.lines.join(QStringLiteral("; ")));
    }
  }

  notePinPlaces();
}

bool SchViewInteract::addSymPinAt(const Point &at) {
  const NodePtr root = treeRootNode();
  if (root == nullptr || root->getEnumID() != QPI::SYM ||
      undoStack == nullptr || view->scene() == nullptr)
    return false;

  // Not on a pin already there, unless overlapping pins are allowed.
  // (The Pin tool's own marker has no record: it is not one of them.)
  if (!allowOverlapPins)
    for (QGraphicsItem *item : view->scene()->items()) {
      const SchItemPin *other = dynamic_cast<const SchItemPin *>(item);
      if (other == nullptr || other->node() == nullptr ||
          other->parentItem() != nullptr)
        continue;

      const Point p = other->getPosition();
      if (p.x != at.x || p.y != at.y) continue;

      statusMsg(QObject::tr("Pin overlaps %1").arg(other->pinLabel()));
      return false;
    }

  // Pin# -- the 0-based record number it gets: it goes last. A name
  // another pin already has is allowed, as for Add Port.
  int pinCount = 0;
  for (const NodePtr &child : root->children())
    if (child->getEnumID() == QPI::PIN) ++pinCount;
  const QString name = QStringLiteral("Pin%1").arg(pinCount);

  // A DLL symbol's pin is a port: Input, float(64 bit double) (Robert).
  bool dll = false;
  if (const NodePtr typeNode = root->findFirstOf(QPI::TYPE)) {
    const ItemTypePtr type =
        std::static_pointer_cast<ItemType>(typeNode->item());
    dll = (type != nullptr) &&
          sch::core::decodeQSpiceString(type->text.getValue())
                  .trimmed()
                  .compare(DllBlock::typeName(), Qt::CaseInsensitive) == 0;
  }
  const int info = dll ? PortTypeMenu::withPortType(0, ArgPinInfo::TYPE_INPORT,
                                                    ArgPinInfo::DATA_FLOAT)
                       : 0;

  // The label faces into the symbol's box as a block port's does; with
  // no box, to the pin's right.
  const QRectF box    = symbolBox();
  const int    align  = blockpin::newPinAlign(box, at);
  const Point  offset = blockpin::newPinOffset(box, at);

  ItemPinPtr        rec = ItemPin::makePtr();
  const std::string args =
      QStringLiteral("(%1,%2) (%3,%4) %5 %6 %7 0x1000000 -1 \"%8\"")
          .arg(at.x)
          .arg(at.y)
          .arg(offset.x)
          .arg(offset.y)
          .arg(kSymPinFont)
          .arg(align)
          .arg(info)
          .arg(name)
          .toStdString();
  if (!rec->parseItem(args)) return false;

  // A top-level element, as the tree builder makes one.
  SchItemPin *pin = new SelHiLiteItem<SchItemPin>(rec);
  pin->setNode(TreeNode::make(rec));

  AddRemElemsCmd *cmd =
      new AddRemElemsCmd(view->scene(), {pin}, AddRemElemsCmd::Mode::Add, root);
  cmd->setText(QObject::tr("Add Pin"));
  undoStack->push(cmd);
  return true;
}

void SchViewInteract::showTextOrder(const NodePtr &symNode,
                                    const NodePtr &current) {
  if (symNode == nullptr || symNode->getEnumID() != QPI::SYM ||
      undoStack == nullptr)
    return;

  // The texts in record order, each by its first line.
  QList<NodePtr> texts;
  QStringList    names;
  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;

    const ItemTextPtr rec  = std::static_pointer_cast<ItemText>(child->item());
    QString           name = sch::render::stripOverbarMarkers(
        sch::core::decodeQSpiceString(rec->text.getValue()));
    name = name.section(QLatin1Char('\n'), 0, 0);
    if (name.size() > kOrderNameMax)
      name = name.left(kOrderNameMax - 1) + QChar(0x2026);
    if (name.trimmed().isEmpty()) name = QObject::tr("(empty)");

    texts.append(child);
    names.append(name);
  }

  // What the first places mean -- as Symbol Properties names them. A DLL's
  // or hierarchical schematic's (blank type) second text is a file name.
  QString typeText;
  if (const NodePtr typeNode = symNode->findFirstOf(QPI::TYPE)) {
    const ItemTypePtr type =
        std::static_pointer_cast<ItemType>(typeNode->item());
    if (type != nullptr)
      typeText = sch::core::decodeQSpiceString(type->text.getValue()).trimmed();
  }
  const bool namesFile =
      typeText.isEmpty() ||
      typeText.compare(DllBlock::typeName(), Qt::CaseInsensitive) == 0;

  const QString note =
      namesFile ? QObject::tr("The symbol's texts, first to last. The first "
                              "is the RefDes, the second the file name. "
                              "Drag a text, or use Move Up and Move Down.")
                : QObject::tr("The symbol's texts, first to last. The first "
                              "is the RefDes. Drag a text, or use Move Up "
                              "and Move Down.");

  QList<int> order;
  if (!PinOrderDlg::edit(
          view, QObject::tr("Attribute Order"), note, names, QStringList(),
          std::max(0, static_cast<int>(texts.indexOf(current))), order))
    return;

  QList<NodePtr> reordered;
  for (const int index : order) reordered.append(texts.value(index));

  undoStack->push(new ReorderPinsCmd(symNode, reordered, nullptr, QPI::TEXT));
}
