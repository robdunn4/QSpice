#include "SchBuiltIns.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>

#include <ItemCmp.h>
#include <ItemDesc.h>
#include <ItemLine.h>
#include <ItemNet.h>
#include <ItemSym.h>
#include <ItemTreeIO.h>
#include <SchRecordRules.h>
#include <SchStringDecode.h>
#include <algorithm>

namespace SchBuiltIns {
namespace {

QMap<QChar, Group> groupsByKey;

// Files whose names are longer than one character: no hotkey, but still
// offered in the browser. Keyed by name so the order stays stable.
QMap<QString, Group> namedGroups;

bool wasLoaded = false;

// The library's own trees, held for the lifetime of the program.
//
// Each Entry's `component` points INTO one of these, so they must
// outlive every entry -- which is why they are kept here rather than
// going out of scope at the end of load().
QList<ItemTree> libraryTrees;

QString symbolNameOf(const NodePtr &compNode) {
  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  const ItemSymPtr sym = std::static_pointer_cast<ItemSym>(symNode->item());
  if (sym == nullptr) return QString();

  return sch::core::decodeQSpiceString(sym->text.getValue()).trimmed();
}

// The element's anchor, used for ordering. Components and nets keep it
// in the same place -- pt1 -- but in different record types.
bool anchorOf(const NodePtr &node, Point &out) {
  if (node == nullptr) return false;

  if (node->getEnumID() == QPI::COMP) {
    const ItemCmpPtr comp = std::static_pointer_cast<ItemCmp>(node->item());
    if (comp == nullptr) return false;

    out = comp->pt1.getValue();
    return true;
  }

  if (node->getEnumID() == QPI::NET) {
    const ItemNetPtr net = std::static_pointer_cast<ItemNet>(node->item());
    if (net == nullptr) return false;

    out = net->pt1.getValue();
    return true;
  }

  return false;
}

// A component's own rotation code, or -1 for anything else.
int rotCodeOf(const NodePtr &node) {
  if (node == nullptr || node->getEnumID() != QPI::COMP) return -1;

  const ItemCmpPtr comp = std::static_pointer_cast<ItemCmp>(node->item());
  if (comp == nullptr) return -1;

  return comp->rotate.getValue() & 0x7; // mirror bit is not a column
}

QString netNameOf(const NodePtr &netNode) {
  const ItemNetPtr net = std::static_pointer_cast<ItemNet>(netNode->item());
  if (net == nullptr) return QString();

  return sch::core::decodeQSpiceString(net->netName.getValue()).trimmed();
}

QString descriptionOf(const NodePtr &compNode) {
  // The description lives inside the symbol, not on the component.
  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return QString();

  const NodePtr descNode = symNode->findFirstOf(QPI::DESC);
  if (descNode == nullptr) return QString();

  const ItemDescPtr desc = std::static_pointer_cast<ItemDesc>(descNode->item());
  if (desc == nullptr) return QString();

  return sch::core::decodeQSpiceString(desc->text.getValue()).trimmed();
}

} // namespace

QString Entry::displayName() const {
  // The DESCRIPTION alone. Descriptions can repeat within a file --
  // C.qsch describes two different capacitors identically -- but the
  // preview beneath the tree tells them apart, and the description is
  // what a user is actually choosing by.
  //
  // Falls back to the name for entries with no description, which is
  // every net-based one: GND, EARTH and CHASSIS have nothing else.
  return description.isEmpty() ? symbolName : description;
}

// The three GROUNDS, hard-coded ahead of whatever G.qsch holds.
//
// They are «net» records rather than components, and QSpice treats them
// as the first things the "G" key offers. Kept here rather than in the
// library file because they are not symbols: nothing can be authored
// about them, they have no rotation variants, and a user editing
// G.qsch has no reason to see them.
//
// Built by PARSING, not by constructing records by hand: the text below
// is exactly what QSpice writes, so the parser is the one thing that
// has to agree with it.
QList<Entry> hardCodedGrounds() {
  static const char *kGrounds = "\xab"
                                "schematic\n"
                                "  \xab"
                                "net (-800,1600) 1 13 0 \"GND\"\xbb\n"
                                "  \xab"
                                "net (-800,1200) 1 13 0 \"EARTH\"\xbb\n"
                                "  \xab"
                                "net (-800,900) 1 13 0 \"CHASSIS\"\xbb\n"
                                "\xbb\n";

  QList<Entry> out;

  // reqFileID false: this is a fragment, with no file header.
  ItemTreeIO::ParseResult result =
      ItemTreeIO::readString(std::string_view(kGrounds), false);

  if (!result.ok) {
    qWarning("Built-ins: the hard-coded grounds did not parse (%s)",
             result.error.c_str());
    return out;
  }

  const NodePtr root = result.tree.root();
  if (root == nullptr) return out;

  for (const NodePtr &child : root->children()) {
    if (child->getEnumID() != QPI::NET) continue;

    Entry entry;
    entry.element    = child;
    entry.symbolName = netNameOf(child);

    Point anchor;
    if (anchorOf(child, anchor)) entry.anchor = anchor;

    out.append(entry);
  }

  return out;
}

// --- The variant GRID ---
//
// A library file may lay its symbols out in a grid drawn with top-level
// LINES: horizontal ones separate rows, vertical ones separate columns.
// Column 1 holds the normal orientation and is the only one offered for
// insertion; columns 2, 3 and 4 hold the same symbol drawn at +90, 180
// and -90, exactly as QSpice saved them.
//
// Files with no such lines have one column and behave as they always
// have -- every component insertable, ordered by position.

// The rotation each column is expected to hold. Index 0 is the normal
// column.
constexpr int kColumnRot[4] = {0, 2, 4, 6};

struct Grid {
  QList<int> rowBounds; // descending y: a row lies between two of these
  QList<int> colBounds; // ascending x
};

// Boundary coordinates from the file's top-level lines. A line counts
// as a divider only if it is axis-aligned; anything diagonal is
// decoration.
Grid gridFrom(const NodePtr &root, const QString &fileName,
              QStringList &warnings) {
  Grid grid;
  if (root == nullptr) return grid;

  for (const NodePtr &child : root->children()) {
    if (child->getEnumID() != QPI::LINE) continue;

    const ItemLinePtr line = std::static_pointer_cast<ItemLine>(child->item());
    if (line == nullptr) continue;

    const Point a = line->pt1.getValue();
    const Point b = line->pt2.getValue();

    if (a.y == b.y) {
      grid.rowBounds.append(a.y);
      continue;
    }

    if (a.x == b.x) {
      grid.colBounds.append(a.x);
      continue;
    }

    // NEARLY axis-aligned, and therefore ignored.
    //
    // A divider drawn a few units out of true looks vertical on screen
    // but is not a divider here, so its column silently merges with the
    // next -- which is a genuinely baffling thing to debug from the
    // symptoms. Said out loud instead.
    //
    // The test is proportional: a line 50 units out over 2800 is a
    // mis-drawn divider, while a short diagonal is decoration.
    const int dx = qAbs(a.x - b.x);
    const int dy = qAbs(a.y - b.y);

    const int minor = qMin(dx, dy);
    const int major = qMax(dx, dy);

    if (major > 0 && minor * 20 < major)
      warnings.append(
          QObject::tr("%1: a grid line is not quite straight -- (%2,%3) to "
                      "(%4,%5) -- and was IGNORED; its row or column will "
                      "merge with the next")
              .arg(fileName)
              .arg(a.x)
              .arg(a.y)
              .arg(b.x)
              .arg(b.y));
  }

  std::sort(grid.rowBounds.begin(), grid.rowBounds.end(),
            [](int l, int r) { return l > r; }); // top first
  std::sort(grid.colBounds.begin(), grid.colBounds.end());

  return grid;
}

// Drops boundaries that lie outside the components, keeping only those
// that actually SEPARATE two of them.
//
// A file may or may not draw an outer border, and may put a caption band
// above the first row. Those lines are decoration: counting them as
// dividers shifts every component one cell, which is what turned
// column 1 into column 2 and left every row without a normal
// orientation.
//
// Keeping only interior lines makes the border optional, which it has
// to be -- one library file has one and another does not.
QList<int> interiorBounds(const QList<int> &bounds, int low, int high) {
  QList<int> out;
  for (const int edge : bounds)
    if (edge > low && edge < high) out.append(edge);

  return out;
}

// Which band of a boundary list a coordinate falls in. Boundaries are
// the EDGES between bands, so a coordinate before the first is band 0,
// between the first and second is band 1, and so on.
int bandFor(const QList<int> &bounds, int value, bool descending) {
  int band = 0;
  for (const int edge : bounds) {
    const bool past = descending ? (value < edge) : (value > edge);
    if (!past) break;

    ++band;
  }

  return band;
}

QStringList load(const QString     &folderPath,
                 const QStringList &reservedHotkeys) {
  QStringList warnings;

  groupsByKey.clear();
  namedGroups.clear();
  libraryTrees.clear();
  wasLoaded = true;

  QDir dir(folderPath);
  if (!dir.exists()) {
    warnings.append(QObject::tr("Built-ins folder not found: %1")
                        .arg(QDir::toNativeSeparators(folderPath)));
    return warnings;
  }

  const QStringList files =
      dir.entryList({QStringLiteral("*.qsch")}, QDir::Files, QDir::Name);

  for (const QString &fileName : files) {
    const QString path = dir.filePath(fileName);
    const QString base = QFileInfo(fileName).completeBaseName();

    // Read as BYTES and hand the text to the parser, rather than
    // ItemTreeIO::readFile() -- the same reason saving uses QFile:
    // path encoding on Windows does not survive the std::string round
    // trip.
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
      warnings.append(QObject::tr("Could not read %1").arg(fileName));
      continue;
    }

    const QByteArray bytes = file.readAll();
    file.close();

    ItemTreeIO::ParseResult result = ItemTreeIO::readString(
        std::string_view(bytes.constData(), static_cast<size_t>(bytes.size())));

    if (!result.ok) {
      warnings.append(QObject::tr("Could not parse %1: %2")
                          .arg(fileName, QString::fromStdString(result.error)));
      continue;
    }

    // Records not allowed where they are -- a wire inside a component's
    // symbol, a pin at the top level -- are left out, and reported once
    // loading is done (SchRecordRules).
    sch::core::recordrules::noteLibrary(
        fileName,
        sch::core::recordrules::dropForbidden(
            result.tree.root(), sch::core::recordrules::Dest::Schematic));

    libraryTrees.append(result.tree);
    const NodePtr root = libraryTrees.last().root();
    if (root == nullptr) continue;

    Group group;
    group.name = base;
    group.path = path;

    const int warnedAt = static_cast<int>(warnings.size());

    const Grid grid = gridFrom(root, fileName, warnings);

    // Ordered by POSITION in the library file, top to bottom, then left
    // to right -- NOT by file order.
    //
    // File order cannot be used: QSpice writes all component records
    // before all net records regardless of where they sit on the page,
    // so a ground drawn at the top of G.qsch still lands last in the
    // file. Position is the one thing the author of a library file can
    // actually control, so it is what decides the cycling order: lay
    // the symbols out in the order you want them offered.
    for (const NodePtr &child : root->children()) {
      Entry entry;

      if (child->getEnumID() == QPI::COMP) {
        entry.symbolName  = symbolNameOf(child);
        entry.description = descriptionOf(child);
      } else if (child->getEnumID() == QPI::NET) {
        // A net has no symbol and no description; its NAME is what
        // identifies it -- GND, EARTH, CHASSIS.
        entry.symbolName = netNameOf(child);
      } else {
        continue; // not something that can be placed
      }

      entry.element = child;

      Point anchor;
      if (!anchorOf(child, anchor)) continue;

      entry.anchor = anchor;
      group.entries.append(entry);
    }

    // --- Now the cells, once the components' extent is known ---
    //
    // Which lines are DIVIDERS cannot be decided until every component
    // has been seen: a line outside them all is a border or a caption
    // rule, and only lines between components divide anything.
    if (!group.entries.isEmpty()) {
      int minX = group.entries.first().anchor.x;
      int maxX = minX;
      int minY = group.entries.first().anchor.y;
      int maxY = minY;

      for (const Entry &entry : group.entries) {
        minX = qMin(minX, entry.anchor.x);
        maxX = qMax(maxX, entry.anchor.x);
        minY = qMin(minY, entry.anchor.y);
        maxY = qMax(maxY, entry.anchor.y);
      }

      const QList<int> rowBounds = interiorBounds(grid.rowBounds, minY, maxY);
      const QList<int> colBounds = interiorBounds(grid.colBounds, minX, maxX);

      for (Entry &entry : group.entries) {
        entry.row    = bandFor(rowBounds, entry.anchor.y, /*descending=*/true);
        entry.column = bandFor(colBounds, entry.anchor.x, /*descending=*/false);
      }
    }

    // Topmost first. Model Y increases UPWARD, so "higher on the page"
    // means a LARGER y -- descending. Ties break left to right, and
    // stable_sort keeps file order for anything sharing a position, so
    // the result never depends on sort implementation.
    std::stable_sort(group.entries.begin(), group.entries.end(),
                     [](const Entry &a, const Entry &b) {
                       if (a.anchor.y != b.anchor.y)
                         return a.anchor.y > b.anchor.y;
                       return a.anchor.x < b.anchor.x;
                     });

    // --- Fold the variant columns into their row's entry ---
    //
    // Done AFTER sorting, so the entries are already in row-then-column
    // order and a row's variants follow its normal form directly.
    // TWO passes: every normal first, then the variants.
    //
    // One pass -- attaching each variant to the normals seen so far --
    // depends on sort order, and the order is not dependable: rotating a
    // component moves its ANCHOR, so a rotated copy can sit higher on
    // the page than the upright one and sort ahead of it. Its row then
    // has no normal yet and the variant is refused.
    QList<Entry> normals;

    for (const Entry &entry : group.entries)
      if (entry.column == 0) normals.append(entry);

    for (const Entry &entry : group.entries) {
      if (entry.column == 0) continue;

      if (entry.column >= 4) {
        warnings.append(QObject::tr("%1: \"%2\" is in column %3; only four "
                                    "columns are used")
                            .arg(fileName, entry.symbolName)
                            .arg(entry.column + 1));
        continue;
      }

      // Attach to the normal entry of the SAME row.
      bool attached = false;
      for (Entry &normal : normals) {
        if (normal.row != entry.row) continue;

        const int expected = kColumnRot[entry.column];
        const int actual   = rotCodeOf(entry.element);

        // The column says which rotation this cell is for; the
        // component carries its own. They should agree -- a mismatch
        // means the file was laid out wrongly, and is worth saying so
        // rather than silently trusting either one.
        if (actual >= 0 && actual != expected)
          warnings.append(
              QObject::tr("%1: \"%2\" in the %3 column is rotated %4")
                  .arg(fileName, entry.symbolName)
                  .arg(expected * 45)
                  .arg(actual * 45));

        normal.variants.insert(expected, entry.element);
        attached = true;
        break;
      }

      if (!attached)
        warnings.append(
            QObject::tr("%1: \"%2\" has no normal-orientation symbol in its "
                        "row")
                .arg(fileName, entry.symbolName));
    }

    group.entries = normals;

    // "G" leads with the grounds.
    //
    // Any net records still in the file are dropped first, so it does
    // not matter whether G.qsch has been cleaned of them yet: the
    // grounds come from here either way, and exactly once.
    if (base.compare(QStringLiteral("G"), Qt::CaseInsensitive) == 0) {
      QList<Entry> components;
      for (const Entry &entry : group.entries)
        if (entry.element != nullptr && entry.element->getEnumID() != QPI::NET)
          components.append(entry);

      group.entries = hardCodedGrounds() + components;
    }

    // Only a file that COMPLAINED says any more.
    //
    // A line per library file was 22 lines of noise on every run, which
    // buries the one line that matters. When something is wrong, though,
    // what the loader saw is exactly what is needed: every problem so far
    // has come down to the dividers or the cells differing from what the
    // file looks like on screen.
    if (static_cast<int>(warnings.size()) > warnedAt) {
      int variantCount = 0;
      for (const Entry &entry : group.entries)
        variantCount += entry.variants.size();

      qWarning().noquote()
          << QObject::tr("Built-ins: %1 -- %2 symbol(s), %3 variant(s)")
                 .arg(QDir::toNativeSeparators(path))
                 .arg(group.entries.size())
                 .arg(variantCount);

      QStringList rows;
      for (const int y : grid.rowBounds) rows.append(QString::number(y));

      QStringList cols;
      for (const int x : grid.colBounds) cols.append(QString::number(x));

      qWarning().noquote()
          << QObject::tr("  %1: horizontal lines at [%2], vertical at [%3]")
                 .arg(fileName, rows.join(QStringLiteral(", ")),
                      cols.join(QStringLiteral(", ")));

      for (const Entry &entry : group.entries) {
        QStringList got;
        for (QMap<int, NodePtr>::const_iterator it =
                 entry.variants.constBegin();
             it != entry.variants.constEnd(); ++it)
          got.append(QString::number(it.key() * 45));

        qWarning().noquote()
            << QObject::tr("    \"%1\" at (%2,%3) row %4 -- variants: [%5]")
                   .arg(entry.symbolName)
                   .arg(entry.anchor.x)
                   .arg(entry.anchor.y)
                   .arg(entry.row)
                   .arg(got.isEmpty() ? QObject::tr("none")
                                      : got.join(QStringLiteral(", ")));
      }
    }

    if (group.entries.isEmpty()) {
      // Template.qsch is the PATTERN a library file is built from -- grid
      // lines and captions with nothing in the cells. It lives in the
      // folder on purpose, so its emptiness is not a fault to report.
      if (base.compare(QStringLiteral("Template"), Qt::CaseInsensitive) != 0)
        warnings.append(QObject::tr("%1 contains no components").arg(fileName));

      continue;
    }

    // ONE character means a hotkey; anything longer is browser-only.
    // That is the rule for the extra folders too, so it is written once
    // here rather than per folder.
    if (base.size() != 1) {
      namedGroups.insert(base, group);
      continue;
    }

    const QChar key = base.at(0).toUpper();

    if (reservedHotkeys.contains(QString(key), Qt::CaseInsensitive)) {
      // The editor's own command wins and the hotkey is simply not
      // claimed. The symbols are still loaded and still insertable from
      // the browser, so nothing is lost -- which is why this is not a
      // warning: it is the expected outcome for a library file whose
      // name collides, not a problem to be fixed.
      namedGroups.insert(base, group);
      continue;
    }

    if (groupsByKey.contains(key)) {
      warnings.append(QObject::tr("Two files claim the hotkey \"%1\"; %2 is "
                                  "browser-only")
                          .arg(key, fileName));
      namedGroups.insert(base, group);
      continue;
    }

    group.hotkey = key;
    groupsByKey.insert(key, group);
  }

  return warnings;
}

const Group *groupForHotkey(QChar key) {
  const QMap<QChar, Group>::const_iterator it =
      groupsByKey.constFind(key.toUpper());

  return (it == groupsByKey.constEnd()) ? nullptr : &it.value();
}

QList<const Group *> groups() {
  QList<const Group *> out;

  for (QMap<QChar, Group>::const_iterator it = groupsByKey.constBegin();
       it != groupsByKey.constEnd(); ++it)
    out.append(&it.value());

  for (QMap<QString, Group>::const_iterator it = namedGroups.constBegin();
       it != namedGroups.constEnd(); ++it)
    out.append(&it.value());

  return out;
}

bool loaded() { return wasLoaded; }

NodePtr variantFor(const QString &symbolName, int rotCode) {
  if (symbolName.isEmpty()) return nullptr;

  // Rotation only: the mirror bit is a separate transform, and a
  // mirrored variant would be a fifth column we do not have.
  const int rot = rotCode & 0x7;

  // Every group, not just the one the hotkey would reach: a placed
  // component carries no record of which FILE it came from, only its
  // symbol name -- which is unique across the whole library.
  for (const Group *group : groups()) {
    if (group == nullptr) continue;

    for (const Entry &entry : group->entries) {
      if (entry.symbolName != symbolName) continue;

      // The normal orientation is the entry itself, not a variant.
      if (rot == 0) return entry.element;

      const QMap<int, NodePtr>::const_iterator it =
          entry.variants.constFind(rot);
      return (it == entry.variants.constEnd()) ? nullptr : it.value();
    }
  }

  return nullptr;
}

} // namespace SchBuiltIns
