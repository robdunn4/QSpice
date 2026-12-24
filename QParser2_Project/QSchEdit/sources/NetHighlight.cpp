#include "NetHighlight.h"

#include <SchBus.h>

using sch::core::BusName;
using sch::core::NetModel;
using sch::core::PointKey;

namespace nethighlight {

namespace {

bool sameName(const QString &a, const QString &b) {
  return a.compare(b, Qt::CaseInsensitive) == 0;
}

// P on the segment A-B, ends included.
bool onSegment(const PointKey &p, const PointKey &a, const PointKey &b) {
  const qint64 dx = static_cast<qint64>(b.x) - a.x;
  const qint64 dy = static_cast<qint64>(b.y) - a.y;
  const qint64 rx = static_cast<qint64>(p.x) - a.x;
  const qint64 ry = static_cast<qint64>(p.y) - a.y;

  if (dx * ry - dy * rx != 0) return false;

  const qint64 along = dx * rx + dy * ry;
  return along >= 0 && along <= dx * dx + dy * dy;
}

bool isBusGroup(const NetModel &model, const NetModel::Net &net) {
  for (int index : net.wires)
    if (model.wires()[index].bus) return true;
  return false;
}

bool groupNamed(const NetModel::Net &net, const QString &name) {
  for (const QString &each : net.wireNames)
    if (sameName(each, name)) return true;
  for (const QString &each : net.labelNames)
    if (sameName(each, name)) return true;
  return false;
}

bool groupInBus(const NetModel::Net &net, const BusName &bus) {
  for (const QString &each : net.wireNames)
    if (sch::core::isBusMember(each, bus)) return true;
  for (const QString &each : net.labelNames)
    if (sch::core::isBusMember(each, bus)) return true;
  return false;
}

bool groupHolds(const NetModel &model, const NetModel::Net &net,
                const TreeNode *node) {
  for (int index : net.wires)
    if (model.wires()[index].node.get() == node) return true;
  for (int index : net.labels)
    if (model.labels()[index].node.get() == node) return true;
  return false;
}

// A group's wires and labels, and the junctions at its wire ends.
void addGroup(const NetModel &model, const NetModel::Net &net, NodeSet &out) {
  QSet<PointKey> ends;
  for (int index : net.wires) {
    const NetModel::Wire &wire = model.wires()[index];
    out.insert(wire.node.get());
    ends.insert(wire.a);
    ends.insert(wire.b);
  }
  for (int index : net.labels) out.insert(model.labels()[index].node.get());

  for (const NetModel::Junction &junction : model.junctions())
    if (ends.contains(junction.at)) out.insert(junction.node.get());
}

// A valid tap's two sides: the bus at one end, the member net at the
// other. False for a tap that is not valid.
bool tapSides(const NetModel &model, const NetModel::Tap &tap, QString &bus,
              QString &member) {
  if (model.tapState(tap.a, tap.b) != NetModel::TapState::Valid) return false;

  // Valid means a bus at exactly one end -- through it or ending there.
  bool busAtA = false;
  for (const NetModel::Wire &wire : model.wires()) {
    if (!wire.bus || !onSegment(tap.a, wire.a, wire.b)) continue;
    bus    = wire.netName;
    busAtA = true;
    break;
  }
  if (!busAtA)
    for (const NetModel::Wire &wire : model.wires()) {
      if (!wire.bus || !onSegment(tap.b, wire.a, wire.b)) continue;
      bus = wire.netName;
      break;
    }

  // The member: an ordinary wire through or ending at its end, else a
  // label anchored there -- as NetModel::tapState() finds it.
  const PointKey &end = busAtA ? tap.b : tap.a;
  for (const NetModel::Wire &wire : model.wires()) {
    if (wire.bus || !onSegment(end, wire.a, wire.b)) continue;
    member = wire.netName;
    return true;
  }
  for (const NetModel::Label &label : model.labels()) {
    if (!(label.at == end)) continue;
    member = label.netName;
    return true;
  }
  return false;
}

// Every group of the given kind carrying NAME, and every label so named
// -- one on no wire included.
void addNamed(const NetModel &model, const QString &name, bool bus,
              NodeSet &out) {
  for (const NetModel::Net &net : model.nets())
    if (isBusGroup(model, net) == bus && groupNamed(net, name))
      addGroup(model, net, out);

  for (const NetModel::Label &label : model.labels())
    if (sameName(label.netName, name)) out.insert(label.node.get());
}

} // namespace

QString netNameOf(const NetModel &model, const TreeNode *anchor) {
  if (anchor == nullptr) return QString();

  for (const NetModel::Net &net : model.nets()) {
    if (!groupHolds(model, net, anchor)) continue;

    for (int index : net.wires)
      if (!model.wires()[index].netName.isEmpty())
        return model.wires()[index].netName;
    for (int index : net.labels)
      if (!model.labels()[index].netName.isEmpty())
        return model.labels()[index].netName;
    return QString();
  }

  for (const NetModel::Label &label : model.labels())
    if (label.node.get() == anchor) return label.netName;
  return QString();
}

NodeSet members(const NetModel &model, const QString &name,
                const TreeNode *anchor) {
  NodeSet out;

  if (name.isEmpty()) {
    for (const NetModel::Net &net : model.nets())
      if (groupHolds(model, net, anchor)) addGroup(model, net, out);
    return out;
  }

  BusName busName;
  if (sch::core::parseBusName(name, busName)) {
    addNamed(model, name, /*bus=*/true, out);

    // Every member net, tapped or not.
    for (const NetModel::Net &net : model.nets())
      if (!isBusGroup(model, net) && groupInBus(net, busName))
        addGroup(model, net, out);
    for (const NetModel::Label &label : model.labels())
      if (sch::core::isBusMember(label.netName, busName))
        out.insert(label.node.get());

    for (const NetModel::Tap &tap : model.taps()) {
      QString bus;
      QString member;
      if (!tapSides(model, tap, bus, member)) continue;
      if (sameName(bus, name) && sch::core::isBusMember(member, busName))
        out.insert(tap.node.get());
    }
    return out;
  }

  addNamed(model, name, /*bus=*/false, out);

  // Each bus a valid tap reaches, and the tap -- not the bus's other
  // members.
  QSet<QString> buses;
  for (const NetModel::Tap &tap : model.taps()) {
    QString bus;
    QString member;
    if (!tapSides(model, tap, bus, member) || !sameName(member, name)) continue;

    out.insert(tap.node.get());
    buses.insert(bus.toLower());
  }
  for (const QString &bus : buses) addNamed(model, bus, /*bus=*/true, out);

  return out;
}

} // namespace nethighlight
