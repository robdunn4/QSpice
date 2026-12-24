#include "SymPinOverlap.h"

#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QObject>
#include <algorithm>
#include <map>
#include <utility>
#include <vector>

#include <SchItemPin.h>

#include "AddRemElemsCmd.h"
#include "ViewNotice.h"

using sch::render::SchItemPin;

namespace SymPinOverlap {
namespace {

// A symbol's own pins: those with a record, not inside a component, and
// not the Pin tool's marker (which has no record).
std::vector<SchItemPin *> topPins(QGraphicsScene *scene) {
  std::vector<SchItemPin *> pins;
  if (scene == nullptr) return pins;

  for (QGraphicsItem *item : scene->items()) {
    SchItemPin *pin = dynamic_cast<SchItemPin *>(item);
    if (pin == nullptr || pin->node() == nullptr ||
        pin->parentItem() != nullptr)
      continue;
    pins.push_back(pin);
  }
  return pins;
}

// Where the pin's record is among its parent's children; large if none.
size_t recordIndex(const SchItemPin *pin) {
  const NodePtr node   = pin->node();
  const NodePtr parent = node->parent();
  if (parent == nullptr) return static_cast<size_t>(-1);

  const std::vector<NodePtr> &siblings = parent->children();
  const auto found = std::find(siblings.begin(), siblings.end(), node);
  return static_cast<size_t>(found - siblings.begin());
}

} // namespace

Places places(QGraphicsScene *scene) {
  Places out;
  for (const SchItemPin *pin : topPins(scene))
    out.insert(pin->node().get(), pin->getPosition());
  return out;
}

Merge plan(QGraphicsScene *scene, const Places &before) {
  Merge merge;

  // The pins at each point, in record order.
  std::map<std::pair<int, int>, std::vector<SchItemPin *>> byPoint;
  for (SchItemPin *pin : topPins(scene)) {
    const Point at = pin->getPosition();
    byPoint[{at.x, at.y}].push_back(pin);
  }

  for (std::pair<const std::pair<int, int>, std::vector<SchItemPin *>> &entry :
       byPoint) {
    std::vector<SchItemPin *> &group = entry.second;
    if (group.size() < 2) continue;

    std::sort(group.begin(), group.end(),
              [](const SchItemPin *a, const SchItemPin *b) {
                return recordIndex(a) < recordIndex(b);
              });

    // Kept: the first the edit left where it was, else the first.
    SchItemPin *kept = group.front();
    for (SchItemPin *pin : group) {
      const auto was = before.constFind(pin->node().get());
      if (was == before.constEnd()) continue;
      const Point now = pin->getPosition();
      if (was->x != now.x || was->y != now.y) continue;

      kept = pin;
      break;
    }

    for (SchItemPin *pin : group) {
      if (pin == kept) continue;
      merge.removed.append(pin);
      merge.lines.append(QObject::tr("Removed %1 (overlapped %2)")
                             .arg(pin->pinLabel(), kept->pinLabel()));
    }
  }

  return merge;
}

QString mergedNotice(int count) {
  return QObject::tr("Pins Merged (%1)").arg(count);
}

} // namespace SymPinOverlap

SetPinOverlapCmd::SetPinOverlapCmd(
    bool allowPins, QGraphicsScene *scene, QWidget *noticeHost,
    std::function<void(bool)>            flagSetter,
    std::function<void(const QString &)> reporter, QUndoCommand *parent)
    : QUndoCommand(parent), allow(allowPins), host(noticeHost),
      setFlag(std::move(flagSetter)), report(std::move(reporter)) {
  setText(allow ? QObject::tr("Allow Overlapping Pins")
                : QObject::tr("Disallow Overlapping Pins"));
  if (allow) return;

  // Worked out now, from the symbol as it stands; done as a child, so the
  // base class redoes and undoes it with this command.
  const SymPinOverlap::Merge merge = SymPinOverlap::plan(scene);
  if (merge.removed.isEmpty()) return;

  new AddRemElemsCmd(scene, merge.removed, AddRemElemsCmd::Mode::Remove,
                     nullptr, this);
  mergedCount = static_cast<int>(merge.removed.size());
  mergedLines = merge.lines.join(QStringLiteral("; "));
}

void SetPinOverlapCmd::redo() {
  QUndoCommand::redo();
  if (setFlag) setFlag(allow);
  show(allow, true);
}

void SetPinOverlapCmd::undo() {
  QUndoCommand::undo();
  if (setFlag) setFlag(!allow);
  show(!allow, false);
}

void SetPinOverlapCmd::show(bool allowNow, bool merging) const {
  QString text = allowNow ? QObject::tr("Allow Overlapping Pins Enabled")
                          : QObject::tr("Allow Overlapping Pins Disabled");
  if (merging && mergedCount > 0)
    text += QLatin1Char('\n') + SymPinOverlap::mergedNotice(mergedCount);
  showViewNotice(host, text);

  if (merging && !mergedLines.isEmpty() && report) report(mergedLines);
}
