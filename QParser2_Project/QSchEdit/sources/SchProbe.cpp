#include "SchProbe.h"

#include <QCoreApplication>
#include <QGraphicsItem>
#include <QLineF>
#include <QString>

// Inside the block too: they bring in Qt headers of their own.
#include <ItemDesc.h>
#include <ItemPin.h>
#include <ItemText.h>
#include <ItemTypes.h>
#include <SchItemArc3P.h>
#include <SchItemArc4P.h>
#include <SchItemCoil.h>
#include <SchItemComp.h>
#include <SchItemEllipse.h>
#include <SchItemJunction.h>
#include <SchItemLine.h>
#include <SchItemNet.h>
#include <SchItemPin.h>
#include <SchItemRect.h>
#include <SchItemTap.h>
#include <SchItemText.h>
#include <SchItemTriangle.h>
#include <SchItemWire.h>
#include <SchItemZigzag.h>
#include <SchStringDecode.h>

#include "DllBlock.h"

using sch::render::SchItemBase;
using sch::render::SchItemComp;
using sch::render::SchItemJunction;
using sch::render::SchItemNet;
using sch::render::SchItemPin;
using sch::render::SchItemRect;
using sch::render::SchItemTap;
using sch::render::SchItemText;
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

namespace {

QString tr(const char *text) {
  return QCoreApplication::translate("SchProbe", text);
}

// "  Net 'N02'", or nothing for a net with no name.
QString netPart(const QString &rawName) {
  const QString name = rawName.trimmed();
  if (name.isEmpty()) return QString();
  return tr("  Net '%1'").arg(name);
}

// A text record's whole text, each line break -- QSpice writes one as
// "\\n" -- a space (Robert, 2026-12-15), cut short past kMaxChars, in
// double quotes.
QString quoted(const SchItemBase *item) {
  constexpr int kMaxChars = 60;

  const NodePtr node = item->node();
  if (node == nullptr) return QStringLiteral("\"\"");
  const ItemTextPtr record = std::static_pointer_cast<ItemText>(node->item());
  if (record == nullptr) return QStringLiteral("\"\"");

  QString text = sch::core::decodeQSpiceString(record->text.getValue());
  text.replace(QStringLiteral("\\n"), QStringLiteral(" "));
  text.replace(QStringLiteral("\r\n"), QStringLiteral(" "));
  text.replace(QLatin1Char('\n'), QLatin1Char(' '));
  text = text.trimmed();
  if (text.size() > kMaxChars) text = text.left(kMaxChars - 1) + QChar(0x2026);
  return QLatin1Char('"') + text + QLatin1Char('"');
}

QString sizePart(double size) {
  if (size <= 0.0) return QString();
  return tr("  Size %1").arg(QString::number(size, 'g', 4));
}

// The component's description: its symbol's «description:» record.
QString descriptionOf(const SchItemBase *comp) {
  const NodePtr compNode = comp->node();
  if (compNode == nullptr) return QString();

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  const NodePtr descNode = symNode->findFirstOf(QPI::DESC);
  if (descNode == nullptr) return QString();

  const ItemDescPtr desc = std::static_pointer_cast<ItemDesc>(descNode->item());
  if (desc == nullptr) return QString();
  return sch::core::decodeQSpiceString(desc->text.getValue()).trimmed();
}

QString componentText(const SchItemComp *comp) {
  QString text = tr("Component '%1'").arg(designatorOf(comp));

  const QString desc = descriptionOf(comp);
  if (!desc.isEmpty()) text += QLatin1Char(' ') + desc;
  return text;
}

// A symbol's own pin, in the symbol editor: Its index -- as Symbol
// Properties numbers it -- and label, and a DLL symbol's port type.
QString symbolPinText(const SchItemPin *pin) {
  const NodePtr node    = pin->node();
  const NodePtr symNode = (node != nullptr) ? node->parent() : nullptr;

  int index = -1;
  if (symNode != nullptr) {
    int at = 0;
    for (const NodePtr &child : symNode->children()) {
      if (child->getEnumID() != QPI::PIN) continue;
      if (child == node) {
        index = at;
        break;
      }
      ++at;
    }
  }

  QString text = (index >= 0)
                     ? tr("Pin %1 '%2'").arg(index).arg(pinLabelOf(pin))
                     : tr("Pin '%1'").arg(pinLabelOf(pin));

  if (DllBlock::isDllSymbol(symNode)) {
    const ItemPinPtr record = std::static_pointer_cast<ItemPin>(node->item());
    if (record != nullptr)
      text += QStringLiteral(" (%1)").arg(DllBlock::portCode(*record));
  }
  return text;
}

// The first wire among `hits` that is not a bus, or null.
const SchItemWire *netWireIn(const QList<QGraphicsItem *> &hits) {
  for (QGraphicsItem *hit : hits) {
    const SchItemWire *wire = dynamic_cast<const SchItemWire *>(hit);
    if (wire != nullptr && !wire->isBus()) return wire;
  }
  return nullptr;
}

} // namespace

QString describeAt(const QList<QGraphicsItem *> &hits, const QPointF &scenePos,
                   double tolerance) {
  // A component's pin first, wherever its component ranks, as for
  // probing: Its net is what is wanted there.
  for (QGraphicsItem *hit : hits) {
    const SchItemComp *comp = dynamic_cast<const SchItemComp *>(hit);
    if (comp == nullptr) continue;

    const SchItemPin *pin = pinNear(comp, scenePos, tolerance);
    if (pin == nullptr) continue;

    return componentText(comp) + tr("  Pin '%1'").arg(pinLabelOf(pin)) +
           netPart(pin->connectedNetName());
  }

  if (hits.isEmpty()) return QString();
  QGraphicsItem *hit = hits.first();

  if (const SchItemComp *comp = dynamic_cast<const SchItemComp *>(hit))
    return componentText(comp);

  if (const SchItemWire *wire = dynamic_cast<const SchItemWire *>(hit)) {
    if (wire->isBus()) {
      const QString name = wire->netName().trimmed();
      return name.isEmpty() ? tr("Bus") : tr("Bus  '%1'").arg(name);
    }
    return tr("Wire") + netPart(wire->netName());
  }

  // A junction and a tap name the net of the wire they sit on.
  if (dynamic_cast<const SchItemJunction *>(hit) != nullptr) {
    const SchItemWire *wire = netWireIn(hits);
    return tr("Junction") +
           ((wire != nullptr) ? netPart(wire->netName()) : QString());
  }

  if (dynamic_cast<const SchItemTap *>(hit) != nullptr) {
    const SchItemWire *wire = netWireIn(hits);
    return tr("Bus Tap") +
           ((wire != nullptr) ? netPart(wire->netName()) : QString());
  }

  if (const SchItemNet *label = dynamic_cast<const SchItemNet *>(hit)) {
    if (label->isGroundSymbol())
      return tr("Ground") + netPart(label->netName());
    return (label->isPort() ? tr("Port") : tr("Net Label")) +
           netPart(label->netName());
  }

  if (const SchItemPin *pin = dynamic_cast<const SchItemPin *>(hit))
    return symbolPinText(pin);

  if (const SchItemText *text = dynamic_cast<const SchItemText *>(hit))
    return (text->isComment() ? tr("Comment ") : tr("Text ")) + quoted(text) +
           sizePart(text->fontSize());

  if (const SchItemRect *rect = dynamic_cast<const SchItemRect *>(hit))
    return rect->hasImageData() ? tr("Picture") : tr("Box");

  if (dynamic_cast<const sch::render::SchItemEllipse *>(hit) != nullptr)
    return tr("Ellipse");
  if (dynamic_cast<const sch::render::SchItemLine *>(hit) != nullptr)
    return tr("Line");
  if (dynamic_cast<const sch::render::SchItemArc3P *>(hit) != nullptr ||
      dynamic_cast<const sch::render::SchItemArc4P *>(hit) != nullptr)
    return tr("Arc");
  if (dynamic_cast<const sch::render::SchItemTriangle *>(hit) != nullptr)
    return tr("Triangle");
  if (dynamic_cast<const sch::render::SchItemCoil *>(hit) != nullptr)
    return tr("Coil");
  if (dynamic_cast<const sch::render::SchItemZigzag *>(hit) != nullptr)
    return tr("Zigzag");

  return QString();
}

QString designator(const QGraphicsItem *comp) {
  const SchItemBase *item = dynamic_cast<const SchItemBase *>(comp);
  return (item != nullptr) ? designatorOf(item) : QString();
}

} // namespace SchProbe
