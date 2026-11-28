#include "SchProbe.h"

#include <QGraphicsItem>
#include <QLineF>
#include <QString>

// Inside the block too: they bring in Qt headers of their own.
#include <ItemPin.h>
#include <ItemText.h>
#include <ItemTypes.h>
#include <SchItemComp.h>
#include <SchItemJunction.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemWire.h>
#include <SchStringDecode.h>

using sch::render::SchItemBase;
using sch::render::SchItemComp;
using sch::render::SchItemJunction;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemWire;

namespace SchProbe {

namespace {

// V(<net>), or nothing for a net that cannot be probed: unnamed, ground
// (node 0 is the reference, always zero), or a bus.
QStringList netCandidates(const QString &rawName) {
  const QString name = rawName.trimmed();
  if (name.isEmpty()) return {};
  if (SchItemNet::isGroundName(name)) return {};
  if (name.contains(QLatin1Char('['))) return {};

  return {QStringLiteral("V(%1)").arg(name)};
}

// The component's designator: its symbol's first text record.
QString designatorOf(const SchItemBase *comp) {
  const NodePtr compNode = comp->node();
  if (compNode == nullptr) return QString();

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;

    const ItemTextPtr text = std::static_pointer_cast<ItemText>(child->item());
    if (text == nullptr) return QString();
    return sch::core::decodeQSpiceString(text->text.getValue()).trimmed();
  }

  return QString();
}

// Letters, digits and underscores only: a pin current's name is built
// from the label ("C" gives "Ic(Q1)"), and a resistor's "+" would give
// nothing any simulation calls a current.
bool isWord(const QString &text) {
  if (text.isEmpty()) return false;
  for (const QChar ch : text)
    if (!ch.isLetterOrNumber() && ch != QLatin1Char('_')) return false;
  return true;
}

QString pinLabelOf(const SchItemPin *pin) {
  const NodePtr node = pin->node();
  if (node == nullptr) return QString();

  const ItemPinPtr record = std::static_pointer_cast<ItemPin>(node->item());
  if (record == nullptr) return QString();

  return sch::core::decodeQSpiceString(record->pinLabel.getValue()).trimmed();
}

// The pin of `item`, at any depth, whose connection point is within
// `tolerance` of `at` -- the nearest; null if none.
const SchItemPin *pinNear(const QGraphicsItem *item, const QPointF &at,
                          double tolerance) {
  const SchItemPin *best     = nullptr;
  double            bestDist = tolerance;

  for (const QGraphicsItem *child : item->childItems()) {
    if (const SchItemPin *pin = dynamic_cast<const SchItemPin *>(child)) {
      if (pin->isInternal()) continue;

      for (const QPointF &point : pin->sceneConnectionPoints()) {
        const double dist = QLineF(point, at).length();
        if (dist > bestDist) continue;
        best     = pin;
        bestDist = dist;
      }
      continue;
    }

    const SchItemPin *deeper = pinNear(child, at, bestDist);
    if (deeper != nullptr) best = deeper;
  }

  return best;
}

} // namespace

QStringList candidatesAt(const QList<QGraphicsItem *> &hits,
                         const QPointF &scenePos, double tolerance) {
  // A PIN first, wherever its component ranks: the wire ending on it is
  // often the better pick for a click, but the pin is what is probed.
  for (QGraphicsItem *hit : hits) {
    const SchItemComp *comp = dynamic_cast<const SchItemComp *>(hit);
    if (comp == nullptr) continue;

    const SchItemPin *pin = pinNear(comp, scenePos, tolerance);
    if (pin == nullptr) continue;

    QStringList list;

    const QString designator = designatorOf(comp);
    const QString label      = pinLabelOf(pin);
    if (!designator.isEmpty() && isWord(label))
      list.append(QStringLiteral("I%1(%2)").arg(label.toLower(), designator));

    list.append(netCandidates(pin->connectedNetName()));
    return list;
  }

  for (QGraphicsItem *hit : hits) {
    // A junction sits on wires, which answer for it.
    if (dynamic_cast<const SchItemJunction *>(hit) != nullptr) continue;

    if (const SchItemWire *wire = dynamic_cast<const SchItemWire *>(hit))
      return netCandidates(wire->netName());

    if (const SchItemNet *label = dynamic_cast<const SchItemNet *>(hit))
      return netCandidates(label->netName());

    const SchItemComp *comp = dynamic_cast<const SchItemComp *>(hit);
    if (comp == nullptr) return {}; // text, graphics: nothing to probe

    const QString designator = designatorOf(comp);
    if (designator.isEmpty()) return {};
    return {QStringLiteral("I(%1)").arg(designator)};
  }

  return {};
}

} // namespace SchProbe
