#include "LookupMerge.h"

#include <QHash>
#include <QLatin1Char>
#include <QRegularExpression>
#include <QSet>
#include <QStringDecoder>

#include <map>

#include <ItemArc3P.h>
#include <ItemArc4P.h>
#include <ItemCoil.h>
#include <ItemEllipse.h>
#include <ItemLine.h>
#include <ItemPin.h>
#include <ItemRect.h>
#include <ItemSym.h>
#include <ItemText.h>
#include <ItemTriangle.h>
#include <ItemZigzag.h>

#include "ProgAttr.h"

namespace sch::progattr {
namespace {

// QSpice merged a self-referring LOOKUP 15 times and then stopped.
constexpr int kMaxDepth = 15;

int toInt(qsizetype n) { return static_cast<int>(n); }

// The records a LOOKUP file contributes: everything with a lookup index.
bool mergeable(QPI kind) {
  switch (kind) {
  case QPI::LINE:
  case QPI::RECT:
  case QPI::ELLIPSE:
  case QPI::ARC3P:
  case QPI::ARC4P:
  case QPI::TRIANGLE:
  case QPI::COIL:
  case QPI::ZIGZAG:
  case QPI::TEXT:
  case QPI::PIN:
    return true;
  default:
    return false;
  }
}

int tagOf(const NodePtr &node) {
  const ArgLookupNdx *field = lookupNdxOf(node->item());
  return (field == nullptr) ? -1 : field->getValue();
}

QString textOf(const NodePtr &node) {
  if (node == nullptr || node->getEnumID() != QPI::TEXT) return QString();
  const ItemTextPtr text = std::static_pointer_cast<ItemText>(node->item());
  return decodeRecordString(text->text.getValue());
}

QString pinNameOf(const ItemPin &pin) {
  return decodeRecordString(pin.pinLabel.getValue());
}

// A text being worked through: the record, and how deep the LOOKUP that
// brought it in was nested (-1 for the symbol's own).
struct TextEntry {
  NodePtr node;
  int     depth = -1;
};

// A pin being worked on: the node it belongs to and the record it will
// have. For a pin the symbol already had, `work` is a copy; for one a
// merge adds, it is the new node's own record.
struct PinEntry {
  NodePtr                  node;
  std::shared_ptr<ItemPin> work;
  bool                     added = false;
};

class Planner {
public:
  Planner(const NodePtr &symNode, const LookupSource &source)
      : sym(symNode), src(source) {}

  LookupPlan run();

protected:
  NodePtr load(const QString &file, LookupStatus &status, QString &detail);
  void    resolve(int index);
  bool    chooseFile(const LookupAttr &lookup, int &fileIndex, QString &detail);
  void    merge(int index, const NodePtr &second);
  void    keepOld(int index);
  void    addRecord(const NodePtr &node, int depth);
  void    finish();

  NodePtr             sym;
  const LookupSource &src;
  QString             symbolName;
  LookupPlan          plan;

  // Per kind, the records as they will be, in order.
  std::map<QPI, std::vector<NodePtr>> byKind;

  std::vector<TextEntry> texts;
  std::vector<PinEntry>  pins;

  // The records removed at the start, by the lookup index they carried.
  std::map<int, std::vector<NodePtr>> oldByTag;

  // Files read so far, by name (case aside); a null node for one that
  // could not be read, with why.
  struct Loaded {
    NodePtr      node;
    LookupStatus status = LookupStatus::Merged;
    QString      detail;
  };
  QHash<QString, Loaded> cache;
};

NodePtr Planner::load(const QString &file, LookupStatus &status,
                      QString &detail) {
  const QString key = file.toLower();
  if (!cache.contains(key)) {
    Loaded entry;
    entry.status = LookupStatus::Merged;
    if (src.load)
      entry.node = src.load(symbolName, file, entry.status, entry.detail);
    if (entry.node == nullptr && entry.status == LookupStatus::Merged)
      entry.status = LookupStatus::ReadError;
    cache.insert(key, entry);
  }

  const Loaded &entry = cache[key];
  status              = entry.status;
  detail              = entry.detail;
  return entry.node;
}

bool Planner::chooseFile(const LookupAttr &lookup, int &fileIndex,
                         QString &detail) {
  int index = 0;

  for (const QString &key : lookup.keys) {
    ProgAttr found;
    bool     seen = false;

    for (const TextEntry &entry : texts) {
      const ProgAttr attr = parse(textOf(entry.node));
      if (!attr.isProgrammable()) continue;
      if (attr.name.compare(key, Qt::CaseInsensitive) != 0) continue;

      found = attr;
      seen  = true;
      break;
    }

    if (!seen || found.kind != Kind::Choice) {
      detail = key;
      return false;
    }

    const int count    = toInt(found.choices.size());
    const int selected = (found.selected < 0) ? 0 : found.selected;
    index              = index * count + selected;
  }

  fileIndex = index;
  return true;
}

void Planner::resolve(int index) {
  const TextEntry  entry  = texts[static_cast<size_t>(index)];
  const QString    text   = textOf(entry.node);
  const LookupAttr lookup = parseLookup(text);
  if (!lookup.valid) return;

  LookupOutcome outcome;
  outcome.textIndex  = index;
  outcome.depth      = entry.depth + 1;
  outcome.lookupText = text;

  if (outcome.depth >= kMaxDepth) {
    outcome.status = LookupStatus::TooDeep;
    plan.outcomes.append(outcome);
    return;
  }

  int fileIndex = 0;
  if (!chooseFile(lookup, fileIndex, outcome.detail)) {
    outcome.status = LookupStatus::BadKey;
    plan.outcomes.append(outcome);
    keepOld(index);
    return;
  }

  if (fileIndex >= lookup.files.size()) {
    outcome.status = LookupStatus::NoFile;
    outcome.detail = QString::number(fileIndex + 1);
    plan.outcomes.append(outcome);
    keepOld(index);
    return;
  }

  outcome.file         = lookup.files.at(fileIndex);
  const NodePtr second = load(outcome.file, outcome.status, outcome.detail);
  plan.outcomes.append(outcome);

  if (second == nullptr) {
    keepOld(index);
    return;
  }

  merge(index, second);
}

void Planner::merge(int index, const NodePtr &second) {
  const int depth = texts[static_cast<size_t>(index)].depth + 1;

  for (const NodePtr &child : second->children()) {
    if (!mergeable(child->getEnumID())) continue;

    const ItemBasePtr copy = child->item()->clone();
    if (ArgLookupNdx *field = lookupNdxOf(copy)) field->setValue(index);

    if (copy->getEnumID() == QPI::PIN) {
      const std::shared_ptr<ItemPin> pin =
          std::static_pointer_cast<ItemPin>(copy);
      const QString name = pinNameOf(*pin).toLower();

      bool replacedPin = false;
      for (PinEntry &entry : pins) {
        if (pinNameOf(*entry.work).toLower() != name) continue;

        const int keep = entry.work->lookupNdx.getValue();
        copyPinFields(*entry.work, *pin);
        entry.work->lookupNdx.setValue(keep);
        replacedPin = true;
        break;
      }

      if (replacedPin) continue;
    }

    addRecord(TreeNode::make(copy), depth);
  }
}

// An unresolvable LOOKUP keeps what it brought in before, as QSpice does.
void Planner::keepOld(int index) {
  const std::map<int, std::vector<NodePtr>>::const_iterator found =
      oldByTag.find(index);
  if (found == oldByTag.end()) return;

  const int depth = texts[static_cast<size_t>(index)].depth + 1;
  for (const NodePtr &node : found->second) addRecord(node, depth);
}

void Planner::addRecord(const NodePtr &node, int depth) {
  const QPI kind = node->getEnumID();

  if (kind == QPI::PIN) {
    PinEntry entry;
    entry.node  = node;
    entry.work  = std::static_pointer_cast<ItemPin>(node->item());
    entry.added = true;
    pins.push_back(entry);
  }

  if (kind == QPI::TEXT) texts.push_back({node, depth});

  byKind[kind].push_back(node);
}

// How many of `nodes` are pins.
int pinCount(const std::vector<NodePtr> &nodes) {
  int count = 0;
  for (const NodePtr &node : nodes)
    if (node->getEnumID() == QPI::PIN) ++count;
  return count;
}

void Planner::finish() {
  // The order of the record kinds is the file's.
  for (const std::pair<const QPI, std::vector<NodePtr>> &run : byKind)
    for (const NodePtr &node : run.second) plan.after.push_back(node);

  QSet<const TreeNode *> beforeSet;
  QSet<const TreeNode *> afterSet;
  for (const NodePtr &node : plan.before) beforeSet.insert(node.get());
  for (const NodePtr &node : plan.after) afterSet.insert(node.get());

  for (const NodePtr &node : plan.before)
    if (!afterSet.contains(node.get())) plan.removed.push_back(node);
  for (const NodePtr &node : plan.after)
    if (!beforeSet.contains(node.get())) plan.added.push_back(node);

  // Pins the symbol had whose record changes.
  for (const PinEntry &entry : pins) {
    if (entry.added) continue;

    const ItemBasePtr was = entry.node->item();
    if (was->toString() == entry.work->toString()) continue;

    plan.pinEdits.push_back({entry.node, was->clone(), entry.work});
  }

  plan.pinsBefore = pinCount(plan.before);
  plan.pinsAfter  = pinCount(plan.after);

  // Changed if any record, in order, reads differently.
  if (!plan.removed.empty() || !plan.added.empty() || !plan.pinEdits.empty()) {
    plan.changed = true;
    return;
  }

  for (size_t i = 0; i < plan.before.size(); ++i)
    if (plan.before[i] != plan.after[i]) plan.changed = true;
}

LookupPlan Planner::run() {
  if (sym == nullptr) return plan;

  plan.before    = sym->children();
  plan.hasLookup = hasLookup(sym);
  if (!plan.hasLookup) return plan;

  const ItemSymPtr symItem = std::static_pointer_cast<ItemSym>(sym->item());
  symbolName = decodeRecordString(symItem->text.getValue()).trimmed();

  // What the symbol keeps whatever is chosen: every record without a
  // lookup index. The rest is set aside by the index it carries.
  for (const NodePtr &child : plan.before) {
    const int tag = tagOf(child);
    if (tag != -1) {
      oldByTag[tag].push_back(child);
      continue;
    }

    byKind[child->getEnumID()].push_back(child);

    if (child->getEnumID() == QPI::TEXT) texts.push_back({child, -1});

    if (child->getEnumID() == QPI::PIN) {
      PinEntry entry;
      entry.node = child;
      entry.work = std::static_pointer_cast<ItemPin>(child->item())->clonePtr();
      pins.push_back(entry);
    }
  }

  // Texts added on the way are reached too: that is how nested LOOKUPs
  // are merged, in turn, after the symbol's own.
  for (size_t i = 0; i < texts.size(); ++i) resolve(static_cast<int>(i));

  finish();
  return plan;
}

} // namespace

LookupAttr parseLookup(const QString &text) {
  LookupAttr lookup;

  static const QRegularExpression kForm(
      QStringLiteral("^\\s*lookup\\s*<([^;<>]*);([^;<>]*)>\\s*$"),
      QRegularExpression::CaseInsensitiveOption);
  const QRegularExpressionMatch match = kForm.match(text);
  if (!match.hasMatch()) return lookup;

  const QStringList keys  = match.captured(1).split(QLatin1Char(','));
  const QStringList files = match.captured(2).split(QLatin1Char(','));

  for (const QString &raw : keys) {
    QString name = raw.trimmed();
    QString type;

    // "bool EnablePin", "char* FilterType", "char *FilterType"
    const qsizetype space = name.lastIndexOf(QLatin1Char(' '));
    if (space >= 0) {
      type = name.left(space).trimmed();
      name = name.mid(space + 1);
      while (name.startsWith(QLatin1Char('*'))) {
        type += QLatin1Char('*');
        name.remove(0, 1);
      }
    }

    if (name.isEmpty()) return LookupAttr();
    lookup.keys.append(name);
    lookup.keyTypes.append(type.simplified());
  }

  for (const QString &raw : files) {
    const QString file = raw.trimmed();
    if (file.isEmpty()) return LookupAttr();
    lookup.files.append(file);
  }

  lookup.valid = true;
  return lookup;
}

bool LookupPlan::broken() const {
  for (const LookupOutcome &outcome : outcomes)
    if (!outcome.ok()) return true;
  return false;
}

QStringList LookupPlan::problems(const QString &instance) const {
  QStringList lines;

  for (const LookupOutcome &outcome : outcomes) {
    QString why;
    switch (outcome.status) {
    case LookupStatus::Merged:
      continue;
    case LookupStatus::MissingFolder:
      why =
          QStringLiteral("Repository folder not found: %1").arg(outcome.detail);
      break;
    case LookupStatus::MissingFile:
      why = QStringLiteral("file not found: %1").arg(outcome.detail);
      break;
    case LookupStatus::ReadError:
      why = QStringLiteral("could not read %1 as a symbol").arg(outcome.detail);
      break;
    case LookupStatus::BadKey:
      why =
          QStringLiteral("%1 is not a multiple-choice attribute of the symbol")
              .arg(outcome.detail);
      break;
    case LookupStatus::NoFile:
      why =
          QStringLiteral("the selection needs file %1 but the list is shorter")
              .arg(outcome.detail);
      break;
    case LookupStatus::TooDeep:
      why = QStringLiteral("nested more than %1 levels; not merged")
                .arg(kMaxDepth);
      break;
    }

    lines.append(
        QStringLiteral("%1: %2 -- %3").arg(instance, outcome.lookupText, why));
  }

  return lines;
}

QString LookupPlan::pinCountNote(const QString &instance) const {
  if (pinsBefore == pinsAfter) return QString();
  return QStringLiteral("%1: the LOOKUP changed the pin count from %2 to %3")
      .arg(instance)
      .arg(pinsBefore)
      .arg(pinsAfter);
}

bool hasLookup(const NodePtr &symNode) {
  if (symNode == nullptr) return false;

  for (const NodePtr &child : symNode->children())
    if (child->getEnumID() == QPI::TEXT && parseLookup(textOf(child)).valid)
      return true;

  return false;
}

LookupPlan planLookups(const NodePtr &symNode, const LookupSource &source) {
  Planner planner(symNode, source);
  return planner.run();
}

void applyPlan(const NodePtr &symNode, const LookupPlan &plan, bool forward) {
  if (symNode == nullptr || !plan.changed) return;

  const std::vector<NodePtr> current = symNode->children();
  for (const NodePtr &child : current) child->detach();

  for (const LookupPlan::PinEdit &edit : plan.pinEdits) {
    ItemPin       &pin = *std::static_pointer_cast<ItemPin>(edit.node->item());
    const ItemPin &from =
        *std::static_pointer_cast<ItemPin>(forward ? edit.now : edit.was);
    copyPinFields(pin, from);
    pin.lookupNdx.setValue(from.lookupNdx.getValue());
  }

  for (const NodePtr &node : forward ? plan.after : plan.before)
    symNode->addLast(node);
}

ArgLookupNdx *lookupNdxOf(const ItemBasePtr &item) {
  if (item == nullptr) return nullptr;

  switch (item->getEnumID()) {
  case QPI::LINE:
    return &std::static_pointer_cast<ItemLine>(item)->lookupNdx;
  case QPI::RECT:
    return &std::static_pointer_cast<ItemRect>(item)->lookupNdx;
  case QPI::ELLIPSE:
    return &std::static_pointer_cast<ItemEllipse>(item)->lookupNdx;
  case QPI::ARC3P:
    return &std::static_pointer_cast<ItemArc3P>(item)->lookupNdx;
  case QPI::ARC4P:
    return &std::static_pointer_cast<ItemArc4P>(item)->lookupNdx;
  case QPI::TRIANGLE:
    return &std::static_pointer_cast<ItemTriangle>(item)->lookupNdx;
  case QPI::COIL:
    return &std::static_pointer_cast<ItemCoil>(item)->lookupNdx;
  case QPI::ZIGZAG:
    return &std::static_pointer_cast<ItemZigzag>(item)->lookupNdx;
  case QPI::TEXT:
    return &std::static_pointer_cast<ItemText>(item)->lookupNdx;
  case QPI::PIN:
    return &std::static_pointer_cast<ItemPin>(item)->lookupNdx;
  default:
    return nullptr;
  }
}

void copyPinFields(ItemPin &dst, const ItemPin &src) {
  // Field by field through the values: QParser2's Arg types declare copy
  // constructors but no assignment.
  dst.pt1.setValue(src.pt1.getValue());
  dst.pt2.setValue(src.pt2.getValue());
  dst.fontSize.setValue(src.fontSize.getValue());
  dst.rotateAlign.setValue(src.rotateAlign.getValue());
  dst.pinInfo.setValue(src.pinInfo.getValue());
  dst.textColor.setValue(src.textColor.getValue());
  dst.lookupNdx.setValue(src.lookupNdx.getValue());
  dst.pinLabel.setValue(src.pinLabel.getValue());
}

QString decodeRecordString(const std::string &raw) {
  const QByteArray bytes = QByteArray::fromStdString(raw);

  QStringDecoder utf8(QStringDecoder::Utf8);
  QString        s = utf8(bytes);
  if (utf8.hasError()) s = QString::fromLatin1(bytes);

  s.remove(QChar(0xFEFF));
  if (s.size() >= 2 && s.front() == QLatin1Char('"') &&
      s.back() == QLatin1Char('"'))
    return s.mid(1, s.size() - 2);
  return s;
}

} // namespace sch::progattr
