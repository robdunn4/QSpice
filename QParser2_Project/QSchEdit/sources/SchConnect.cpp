#include "SchConnect.h"

#include <QDebug>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QtGlobal>

#include <cmath>
#include <utility>

#include <ItemLine.h>
#include <ItemNet.h>
#include <ItemWire.h>
#include <SchConnPlan.h>
#include <SchItemBase.h>
#include <SchItemJunction.h>
#include <SchItemLine.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemWire.h>
#include <SchNetModel.h>
#include <SchScene.h>
#include <SelHiLiteItem.h>

#include "AddRemElemsCmd.h"
#include "SetNetAlignCmd.h"
#include "SetNetNameCmd.h"

// SchRender names used in this file.
using sch::render::SchItemBase;
using sch::render::SchItemJunction;
using sch::render::SchItemLine;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemWire;
using sch::render::SchScene;
using sch::render::SelHiLiteItem;

namespace SchConnect {

// Emits an Add/Remove command AND applies it at once -- scene and
// document tree together, by redoing it.
//
// The passes below run one after another inside a single gesture, and
// each plans from the RECORDS, so the tree has to be current between
// them, not only the scene. Commands do not take effect until the
// gesture is pushed; redoing each one as it is made applies it now, and
// the push's own redo finds it already applied and does nothing more.
//
// CONFIRMED in the scene-only days: drawing two wires and dragging an
// endpoint until they were collinear left THREE overlapping records,
// because a later pass read a stale scene and removed the same wire
// again. The same would follow from a stale tree.
void applyAdd(QGraphicsScene *scene, const QList<QGraphicsItem *> &items,
              const NodePtr &parentNode, QUndoCommand *parentCmd) {
  AddRemElemsCmd *cmd = new AddRemElemsCmd(
      scene, items, AddRemElemsCmd::Mode::Add, parentNode, parentCmd);
  cmd->redo();
}

void applyRemove(QGraphicsScene *scene, const QList<QGraphicsItem *> &items,
                 QUndoCommand *parentCmd) {
  // The command is constructed FIRST, while the nodes are still
  // attached, so it can record where to put them back.
  AddRemElemsCmd *cmd = new AddRemElemsCmd(
      scene, items, AddRemElemsCmd::Mode::Remove, nullptr, parentCmd);
  cmd->redo();
}

QGraphicsItem *makeLineLike(const SchItemLine *like, const Point &a,
                            const Point &b) {
  ItemLinePtr record = ItemLine::makePtr();
  record->pt1.setValue(a);
  record->pt2.setValue(b);

  // Style is left at the record's defaults. Copying it from `like`
  // would need accessors SchItemLine does not expose, and every line a
  // single gesture produces is created the same way, so a run of
  // segments is already consistent. Worth revisiting when line style
  // becomes editable.
  Q_UNUSED(like);

  SchItemLine *line = new SelHiLiteItem<SchItemLine>(record);
  line->setNode(TreeNode::make(record));
  return line;
}

QGraphicsItem *makeWireLike(const SchItemWire *like, const Point &a,
                            const Point &b) {
  // Fields are assigned directly rather than going through the
  // three-argument makePtr(), whose constructor quotes the net name it
  // is handed -- and netNameRaw() is already quoted, so that route
  // would double-quote it.
  ItemWirePtr record = ItemWire::makePtr();
  record->pt1.setValue(a);
  record->pt2.setValue(b);
  if (like != nullptr) record->netName.setValue(like->netNameRaw());

  SchItemWire *wire = new SelHiLiteItem<SchItemWire>(record);

  // Node created DETACHED; AddRemElemsCmd attaches it when the command
  // runs, so the tree changes only through undo/redo.
  wire->setNode(TreeNode::make(record));
  return wire;
}

QList<QPointF> scenePoints(const QGraphicsItem *item) {
  const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
  if (schItem == nullptr) return {};

  QList<QPointF> points;
  for (const QPointF &p : schItem->connectionPoints())
    points.append(item->mapToScene(p));
  return points;
}

namespace {

// The wire endpoint counts each scene's junctions were last brought into
// line with -- see updtJunctions(). Dropped when the scene goes.
QHash<const QGraphicsScene *, QHash<PointKey, int>> junctionBaselines;

QHash<PointKey, int> &baselineFor(QGraphicsScene *scene) {
  if (!junctionBaselines.contains(scene)) {
    QObject::connect(scene, &QObject::destroyed,
                     [scene]() { junctionBaselines.remove(scene); });
  }
  return junctionBaselines[scene];
}

// The document's model, or null when the scene does not show this tree.
const sch::core::NetModel *modelFor(QGraphicsScene *scene,
                                    const NodePtr  &parentNode) {
  if (scene == nullptr || parentNode == nullptr) return nullptr;

  // Placement previews are not part of the document and do not count.
  SchScene *schScene = dynamic_cast<SchScene *>(scene);
  if (schScene == nullptr || schScene->root() != parentNode) return nullptr;

  return schScene->netModel();
}

} // namespace

void setJunctionBaseline(QGraphicsScene *scene, const NodePtr &parentNode) {
  const sch::core::NetModel *model = modelFor(scene, parentNode);
  if (model == nullptr) return;

  baselineFor(scene) = model->wireEndCounts();
}

int updtJunctions(QGraphicsScene *scene, const NodePtr &parentNode) {
  const sch::core::NetModel *model = modelFor(scene, parentNode);
  if (model == nullptr) return 0;

  // Copied: the model is rebuilt once junctions change.
  const QHash<PointKey, int> counts = model->wireEndCounts();

  QHash<PointKey, int> &before = baselineFor(scene);

  // The points whose count changed, either way -- including those that
  // now have no wire ends at all.
  QSet<PointKey> changed;
  for (auto it = counts.constBegin(); it != counts.constEnd(); ++it)
    if (before.value(it.key(), 0) != it.value()) changed.insert(it.key());
  for (auto it = before.constBegin(); it != before.constEnd(); ++it)
    if (!counts.contains(it.key())) changed.insert(it.key());

  before = counts;
  if (changed.isEmpty()) return 0;

  int changes = 0;

  // At the changed points: remove the junctions that no longer qualify,
  // and note where qualifying ones already are.
  //
  // The document's junctions only: not one inside a symbol (a child
  // item, whose record belongs to the symbol), and not one in a
  // placement preview (whose record is not under parentNode yet).
  QSet<PointKey> covered;
  for (QGraphicsItem *item : scene->items()) {
    SchItemJunction *junction = dynamic_cast<SchItemJunction *>(item);
    if (junction == nullptr) continue;
    if (junction->parentItem() != nullptr) continue;
    if (junction->node() == nullptr || junction->node()->parent() != parentNode)
      continue;

    const PointKey key = keyFor(
        junction->mapToScene(junction->connectionPoints().value(0, QPointF())));

    if (!changed.contains(key)) continue;

    if (counts.value(key, 0) >= kJunctionMinEndpoints) {
      covered.insert(key);
      continue;
    }

    // Tree first, while the node is still reachable through the item.
    if (const NodePtr node = junction->node()) node->detach();
    scene->removeItem(junction);
    delete junction;
    ++changes;
  }

  // Add the ones that are missing.
  for (const PointKey &key : changed) {
    if (counts.value(key, 0) < kJunctionMinEndpoints) continue;
    if (covered.contains(key)) continue;

    ItemJunctionPtr  record   = ItemJunction::makePtr(ArgPoint(key.x, key.y));
    SchItemJunction *junction = new SchItemJunction(record);

    junction->setNode(parentNode->addLast(record));

    scene->addItem(junction);
    ++changes;
  }

  // Junction records were added or removed behind the model's back.
  if (changes > 0) static_cast<SchScene *>(scene)->invalidateNetModel();

  return changes;
}

namespace {

// Last reported violation signature per scene, so an unchanged set of
// violations is reported once rather than on every undo-stack change.
// A pre-existing problem in a file would otherwise bury every later
// message under dozens of identical repeats.
QHash<const QGraphicsScene *, QString> lastAuditSignature;

// Describes why a pin is off-grid, from the two facts that separate the
// causes: where the owning component's ANCHOR is, and its rotation code.
//
// Rotation is never the cause. Every code, the 45-degree ones included,
// maps through sch::core::rotdecode::rotMatrix(), whose entries are 0 and +/-1
// -- it sends the 100-unit lattice onto itself. So a pin is off-grid
// only if the anchor is, or if the symbol's own pin offset is not a
// multiple of 100.
//
// This used to blame QGraphicsItem::rotation(), claiming a 45-degree
// turn puts a 100-unit offset on an irrational coordinate. Both halves
// were wrong: QSpice's odd codes are rotation plus a sqrt(2) scale, not
// a rigid turn, and SchItemComp applies its code through setTransform()
// with rotation() held at 0 -- so every report read "rotated 0 degrees,
// so the component itself is placed off-grid", whatever the real cause.
QString offGridCause(const QGraphicsItem *pin) {
  // The top-level element: a pin may sit below intermediate children.
  const QGraphicsItem *owner = pin->parentItem();
  while (owner != nullptr && owner->parentItem() != nullptr)
    owner = owner->parentItem();

  const SchItemBase *comp = dynamic_cast<const SchItemBase *>(owner);
  if (comp == nullptr) return QStringLiteral("pin has no owning component");

  const Point at = comp->getPosition();

  if (at.x % kElectricalGrid != 0 || at.y % kElectricalGrid != 0)
    return QStringLiteral("owning component's anchor (%1, %2) is off the "
                          "grid")
        .arg(at.x)
        .arg(at.y);

  return QStringLiteral("owning component's anchor is on the grid, so the "
                        "symbol's own pin offset is not a multiple of %1 "
                        "(rotation code %2 cannot cause this)")
      .arg(kElectricalGrid)
      .arg(comp->orientCode());
}

} // namespace

// ===========================================================================
// The editing passes -- PLANNED from the records, applied to both.
//
// Step 5 of the connectivity rework. Each pass works out what to do from
// the document tree (sch::core::NetModel and the sheet root), describes every
// edit as a line of text (for the log, should an edit fail to apply),
// and only then applies the edits -- through the usual undo commands.
//
// For the records to be current while the passes run, every command a
// pass makes is APPLIED as it is made -- scene and tree together, see
// applyAdd() -- and normalizeConnectivity() first redoes the gesture's
// own earlier children. Every command's redo() is idempotent, so the
// push that follows redoes them all again harmlessly.
//
// The DECISIONS are SchConnPlan's (records in, edits out); this file
// applies them.
//
// HISTORY (2026-10-07): until step 5b, Debug builds also planned every
// pass from the SCENE the old way and logged any difference ("EDIT PASS
// ..."). The logs stayed clean through the step-5 testing, and the scene
// planners were deleted. A symbol's only electrical content is its pins
// (SchRecordRules removes anything else), so the passes see sheet wires,
// taps, labels and pins, nothing more.
// ===========================================================================

namespace {

using sch::core::connplan::ReplaceOp;
using sch::core::connplan::Seg;

// The sheet root the scene's document hangs from, if it keeps one.
NodePtr rootOf(QGraphicsScene *scene) {
  const SchScene *schScene = dynamic_cast<const SchScene *>(scene);
  return (schScene != nullptr) ? schScene->root() : nullptr;
}

// The records changed behind the cached model's back.
void touchModel(QGraphicsScene *scene) {
  if (SchScene *schScene = dynamic_cast<SchScene *>(scene))
    schScene->invalidateNetModel();
}

// The scene's top-level elements, by record.
QHash<const TreeNode *, QGraphicsItem *> itemsByNode(QGraphicsScene *scene) {
  QHash<const TreeNode *, QGraphicsItem *> out;
  for (QGraphicsItem *item : scene->items()) {
    if (item->parentItem() != nullptr) continue;

    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem == nullptr || schItem->node() == nullptr) continue;

    out.insert(schItem->node().get(), item);
  }
  return out;
}

// Applies the wire or line edits through the usual commands.
int applyReplaceOps(QGraphicsScene *scene, const NodePtr &parentNode,
                    QUndoCommand *parentCmd, const QList<ReplaceOp> &ops,
                    bool asWires) {
  if (ops.isEmpty()) return 0;

  const QHash<const TreeNode *, QGraphicsItem *> items = itemsByNode(scene);

  int done = 0;
  for (const ReplaceOp &op : ops) {
    QList<QGraphicsItem *> doomed;
    for (const NodePtr &node : op.remove)
      if (QGraphicsItem *item = items.value(node.get(), nullptr))
        doomed.append(item);

    // Every record a plan names came from this document, so a missing
    // item means the scene and the tree have parted company.
    if (doomed.size() != op.remove.size()) {
      qWarning().noquote() << QStringLiteral(
                                  "EDIT PASS: an element of \"%1\" has no item "
                                  "in the scene -- edit skipped")
                                  .arg(op.text);
      continue;
    }

    const SchItemWire *like =
        dynamic_cast<const SchItemWire *>(items.value(op.like.get(), nullptr));

    QList<QGraphicsItem *> fresh;
    for (const Seg &seg : op.add) {
      const Point a(seg.first.x, seg.first.y);
      const Point b(seg.second.x, seg.second.y);
      fresh.append(asWires ? makeWireLike(like, a, b)
                           : makeLineLike(nullptr, a, b));
    }

    if (!fresh.isEmpty()) applyAdd(scene, fresh, parentNode, parentCmd);
    applyRemove(scene, doomed, parentCmd);
    ++done;
  }

  touchModel(scene);
  return done;
}

} // namespace

QList<QPair<Point, Point>>
splitSegmentAtPins(QGraphicsScene *scene, const Point &from, const Point &to) {
  if (scene == nullptr || (from.x == to.x && from.y == to.y))
    return {qMakePair(from, to)};

  // No document behind the scene: no pins to cut at.
  const NodePtr root = rootOf(scene);
  if (root == nullptr) return {qMakePair(from, to)};

  return sch::core::connplan::cutAtPins(from, to, sch::core::NetModel(root));
}

int splitWiresAtConnections(QGraphicsScene *scene, const NodePtr &parentNode,
                            QUndoCommand *parentCmd) {
  if (scene == nullptr || parentNode == nullptr) return 0;

  const QList<ReplaceOp> ops =
      sch::core::connplan::planSplits(sch::core::NetModel(parentNode));

  return applyReplaceOps(scene, parentNode, parentCmd, ops, /*asWires=*/true);
}

int removeDegenerateShapes(QGraphicsScene *scene, QUndoCommand *parentCmd) {
  const NodePtr root = rootOf(scene);
  if (scene == nullptr || root == nullptr) return 0;

  const QList<ReplaceOp> ops = sch::core::connplan::planDegenerate(root);

  return applyReplaceOps(scene, root, parentCmd, ops, /*asWires=*/false);
}

int mergeLines(QGraphicsScene *scene, const NodePtr &parentNode,
               QUndoCommand *parentCmd) {
  if (scene == nullptr || parentNode == nullptr) return 0;

  const QList<ReplaceOp> ops = sch::core::connplan::planLines(parentNode);

  return applyReplaceOps(scene, parentNode, parentCmd, ops, /*asWires=*/false);
}

void normalizeAnnotations(QGraphicsScene *scene, const NodePtr &parentNode,
                          QUndoCommand *parentCmd) {
  // The gesture's own edits so far, applied to scene AND tree, so the
  // passes plan from the document as it now stands. Idempotent: the
  // push redoes them again.
  if (parentCmd != nullptr) parentCmd->redo();

  // Degenerate first: a collapsed segment has no direction, so leaving
  // it in would make the collinear test meaningless for it.
  removeDegenerateShapes(scene, parentCmd);
  mergeLines(scene, parentNode, parentCmd);

  touchModel(scene);
}

void normalizeConnectivity(QGraphicsScene *scene, const NodePtr &parentNode,
                           QUndoCommand                 *parentCmd,
                           const QList<QGraphicsItem *> &touchedNets) {
  // See normalizeAnnotations().
  if (parentCmd != nullptr) parentCmd->redo();

  // Not connectivity as such, but it belongs to the same "tidy up after
  // a gesture" pass: a resize that collapses a box should clear it away
  // wherever the resize came from, and every editing gesture already
  // reaches here.
  removeDegenerateShapes(scene, parentCmd);

  splitWiresAtConnections(scene, parentNode, parentCmd);
  mergeOverlappingWires(scene, parentNode, parentCmd);
  mergeCollinearWires(scene, parentNode, parentCmd);

  // Names come LAST of the wire passes: splitting and merging change
  // which wires belong to which net, so extraction has to see the final
  // set of wires.
  nameNets(scene, parentNode, parentCmd);

  // What the gesture moved, plus any ground still waiting to be
  // oriented -- see unorientedGrounds().
  QList<QGraphicsItem *> touched = touchedNets;
  {
    const QHash<const TreeNode *, QGraphicsItem *> items = itemsByNode(scene);
    for (const NodePtr &ground :
         sch::core::connplan::unorientedGrounds(parentNode)) {
      QGraphicsItem *item = items.value(ground.get(), nullptr);
      if (item != nullptr && !touched.contains(item)) touched.append(item);
    }
  }

  updtNetAnchors(scene, parentCmd, touched);

  touchModel(scene);
}

int mergeOverlappingWires(QGraphicsScene *scene, const NodePtr &parentNode,
                          QUndoCommand *parentCmd) {
  if (scene == nullptr || parentNode == nullptr) return 0;

  const QList<ReplaceOp> ops =
      sch::core::connplan::planOverlaps(sch::core::NetModel(parentNode));

  return applyReplaceOps(scene, parentNode, parentCmd, ops, /*asWires=*/true);
}

int mergeCollinearWires(QGraphicsScene *scene, const NodePtr &parentNode,
                        QUndoCommand *parentCmd) {
  if (scene == nullptr || parentNode == nullptr) return 0;

  const QList<ReplaceOp> ops =
      sch::core::connplan::planChains(sch::core::NetModel(parentNode));

  return applyReplaceOps(scene, parentNode, parentCmd, ops, /*asWires=*/true);
}

int nameNets(QGraphicsScene *scene, const NodePtr &parentNode,
             QUndoCommand *parentCmd) {
  if (scene == nullptr || parentNode == nullptr) return 0;

  const QList<sch::core::connplan::Rename> renames =
      sch::core::connplan::planNames(sch::core::NetModel(parentNode));

  if (renames.isEmpty()) return 0;

  const QHash<const TreeNode *, QGraphicsItem *> items = itemsByNode(scene);

  QList<SchItemWire *> changed;
  QList<QString>       oldNames;
  QList<QString>       newNames;
  for (const sch::core::connplan::Rename &rename : renames) {
    SchItemWire *wire =
        dynamic_cast<SchItemWire *>(items.value(rename.wire.get(), nullptr));
    if (wire == nullptr) {
      qWarning().noquote() << QStringLiteral(
                                  "EDIT PASS nameNets: \"%1\" has no wire item "
                                  "in the scene -- skipped")
                                  .arg(rename.text);
      continue;
    }

    changed.append(wire);
    oldNames.append(rename.oldName);
    newNames.append(rename.newName);
  }

  if (changed.isEmpty()) return 0;

  // Through the command, so the rename undoes with the edit that caused
  // it -- and applied NOW, like every other pass here.
  SetNetNameCmd *cmd =
      new SetNetNameCmd(changed, oldNames, newNames, parentCmd);
  cmd->redo();

  touchModel(scene);
  return static_cast<int>(changed.size());
}

int updtNetAnchors(QGraphicsScene *scene, QUndoCommand *parentCmd,
                   const QList<QGraphicsItem *> &touched) {
  if (touched.isEmpty()) return 0;
  if (scene == nullptr) return 0;

  // The TOUCHED labels only -- QSpice re-anchors what you moved and
  // leaves the rest alone. No document behind the scene: nothing to do.
  const NodePtr root = rootOf(scene);
  if (root == nullptr) return 0;

  // Planned by record; applied to the items those records belong to.
  QList<NodePtr> touchedNodes;
  for (QGraphicsItem *item : touched) {
    const SchItemNet *net = dynamic_cast<const SchItemNet *>(item);
    if (net != nullptr && net->node() != nullptr)
      touchedNodes.append(net->node());
  }

  const QList<sch::core::connplan::Realign> realigns =
      sch::core::connplan::planAnchors(sch::core::NetModel(root), touchedNodes);
  if (realigns.isEmpty()) return 0;

  const QHash<const TreeNode *, QGraphicsItem *> items = itemsByNode(scene);

  // Recorded only: the push applies them. This is the last pass.
  int count = 0;
  for (const sch::core::connplan::Realign &realign : realigns) {
    SchItemNet *net =
        dynamic_cast<SchItemNet *>(items.value(realign.net.get(), nullptr));
    if (net == nullptr) continue;

    new SetNetAlignCmd(net, realign.oldAlign, realign.newAlign, parentCmd);
    ++count;
  }
  return count;
}

bool auditPinGrid(QGraphicsScene *scene, const QString &context) {
  if (scene == nullptr) return true;

  int         violations = 0;
  QStringList messages;

  for (QGraphicsItem *item : scene->items()) {
    if (dynamic_cast<SchItemPin *>(item) == nullptr) continue;

    for (const QPointF &p : scenePoints(item)) {
      // Checked against the rounded integer AND against the raw double:
      // a pin at 349.9999 rounds to 350, which is off-grid anyway, but
      // a pin at 700.0001 rounds to 700 and would pass silently while
      // actually sitting a hair off. Both are worth knowing about,
      // since QSpice compares exactly.
      const PointKey key = keyFor(p);
      const bool     onGrid =
          (key.x % kElectricalGrid == 0) && (key.y % kElectricalGrid == 0);
      const bool exact = qFuzzyCompare(p.x(), static_cast<qreal>(key.x)) &&
                         qFuzzyCompare(p.y(), static_cast<qreal>(key.y));

      if (onGrid && exact) continue;

      ++violations;
      messages.append(
          QStringLiteral("  pin at (%1, %2) is %3; %4")
              .arg(p.x(), 0, 'f', 4)
              .arg(p.y(), 0, 'f', 4)
              .arg(onGrid ? QStringLiteral("not an exact integer coordinate")
                          : QStringLiteral("off the 100-unit electrical grid"))
              .arg(offGridCause(item)));
    }
  }

  // Signature is the violations themselves, not the count: four pins
  // moving from one bad place to another is worth a new report, four
  // pins staying put is not.
  const QString signature   = messages.join(QLatin1Char('\n'));
  const bool    changed     = lastAuditSignature.value(scene) != signature;
  lastAuditSignature[scene] = signature;

  if (violations > 0 && changed)
    qWarning("PIN GRID AUDIT [%s]: %d pin(s) off-grid -- these cannot "
             "connect in QSpice:\n%s",
             qPrintable(context), violations, qPrintable(signature));

  return violations == 0;
}

} // namespace SchConnect
