#include "QSpiceShadow.h"

#include <QCoreApplication>
#include <QDebug>
#include <QHash>
#include <QMessageBox>
#include <QSettings>

#include <QSpicePrefs.h>

#include "InputPrefs.h"

namespace QSpiceShadow {

namespace {

namespace prefs = sch::link::prefs;

constexpr const char *kShadowGroup   = "QSpiceShadow";
constexpr const char *kLastSeenGroup = "QSpiceLastSeen";

const QString kUserSymDirs = QStringLiteral("UserSymbolDirectories");

QString tr(const char *text) {
  return QCoreApplication::translate("QSpiceShadow", text);
}

// Two values the same? Text as QSpice stores it, spaces round it and
// case aside ("0xFF0000" is "0xff0000"; folder paths are not case
// sensitive either).
bool same(const QString &a, const QString &b) {
  return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0;
}

// QSpice's value for `name`: the registry's, or -- for a value an older
// QSpice does not write -- the stock value the accessors fall back to.
QString qspiceText(const QHash<QString, QString> &registry,
                   const QString                 &name) {
  if (registry.contains(name)) return registry.value(name);

  for (const QPair<QString, QString> &stock : prefs::stockDrawingValues())
    if (stock.first == name) return stock.second;

  return QString();
}

// The ini's value, if it has one. QSettings reads a value written with a
// comma in it back as a list; joined again here.
bool iniText(QSettings &settings, const QString &name, QString &text) {
  if (!settings.contains(name)) return false;

  const QVariant value = settings.value(name);
  text                 = (value.typeId() == QMetaType::QStringList)
                             ? value.toStringList().join(QLatin1Char(','))
                             : value.toString();
  return true;
}

void writeText(const char *group, const QString &name, const QString &text) {
  QSettings settings(Prefs::iniFilePath(), QSettings::IniFormat);
  settings.beginGroup(QString::fromLatin1(group));
  settings.setValue(name, text);
  settings.endGroup();
  settings.sync();
}

// A value for the question's table: colors with a swatch, the folder
// list one folder to a line.
QString shown(const QString &name, const QString &text) {
  if (name == kUserSymDirs) {
    const QStringList dirs = text.split(QLatin1Char('|'), Qt::SkipEmptyParts);
    if (dirs.isEmpty()) return tr("(none)");

    QStringList escaped;
    for (const QString &dir : dirs) escaped.append(dir.toHtmlEscaped());
    return escaped.join(QStringLiteral("<br>"));
  }

  quint32 bgr = 0;
  if (isColor(name)) {
    if (prefs::bgrFromString(text, bgr)) {
      const QString rgb =
          QStringLiteral("#%1%2%3")
              .arg(bgr & 0xFFu, 2, 16, QLatin1Char('0'))
              .arg((bgr >> 8) & 0xFFu, 2, 16, QLatin1Char('0'))
              .arg((bgr >> 16) & 0xFFu, 2, 16, QLatin1Char('0'));
      return QStringLiteral("<span style=\"background-color:%1\">"
                            "&nbsp;&nbsp;&nbsp;&nbsp;</span> %2")
          .arg(rgb, text.toHtmlEscaped());
    }
  }

  return text.toHtmlEscaped();
}

} // namespace

Result compare() {
  Result result;

  const QHash<QString, QString> registry     = prefs::readRegistry();
  const bool                    haveRegistry = !registry.isEmpty();

  QSettings settings(Prefs::iniFilePath(), QSettings::IniFormat);
  bool      wrote = false;

  for (const QString &name : prefs::shadowableNames()) {
    const QString qspice = qspiceText(registry, name);

    settings.beginGroup(QString::fromLatin1(kShadowGroup));
    QString    ours;
    const bool haveOurs = iniText(settings, name, ours);
    settings.endGroup();

    settings.beginGroup(QString::fromLatin1(kLastSeenGroup));
    QString    seen;
    const bool haveSeen = iniText(settings, name, seen);
    settings.endGroup();

    // No copy, and nothing to start one from (QSpice's settings could not
    // be read): left to what was loaded, and nothing written.
    if (!haveOurs && !haveRegistry) continue;

    // First run: the copy starts as QSpice's value, following it.
    if (!haveOurs) {
      ours = qspice;
      seen = qspice;
      settings.setValue(
          QStringLiteral("%1/%2").arg(QString::fromLatin1(kShadowGroup), name),
          ours);
      settings.setValue(QStringLiteral("%1/%2").arg(
                            QString::fromLatin1(kLastSeenGroup), name),
                        seen);
      wrote = true;
    } else if (!haveSeen) {
      // A copy with no record of QSpice's value: taken as it stands.
      seen = qspice;
      settings.setValue(QStringLiteral("%1/%2").arg(
                            QString::fromLatin1(kLastSeenGroup), name),
                        seen);
      wrote = true;
    } else if (haveRegistry && !same(qspice, seen)) {
      // QSpice changed it. Followed: ask. Overridden: just note it.
      if (same(ours, seen)) {
        result.pending.append({name, ours, qspice});
      } else {
        settings.setValue(QStringLiteral("%1/%2").arg(
                              QString::fromLatin1(kLastSeenGroup), name),
                          qspice);
        wrote = true;
        qInfo().noquote() << QStringLiteral(
                                 "QSpice settings: %1 changed in QSpice to "
                                 "\"%2\"; QSchEdit keeps its own \"%3\"")
                                 .arg(name, qspice, ours);
      }
    }

    if (prefs::valueText(name) == ours) continue;

    if (!same(prefs::valueText(name), ours)) result.applied.append(name);
    prefs::useValue(name, ours);
  }

  if (wrote) settings.sync();
  return result;
}

void accept(const QList<Change> &changes) {
  for (const Change &change : changes) {
    writeText(kShadowGroup, change.name, change.qspice);
    writeText(kLastSeenGroup, change.name, change.qspice);
    prefs::useValue(change.name, change.qspice);

    qInfo().noquote() << QStringLiteral(
                             "QSpice settings: %1 taken from QSpice: \"%2\" "
                             "(was \"%3\")")
                             .arg(change.name, change.qspice, change.ours);
  }
}

void decline(const QList<Change> &changes) {
  for (const Change &change : changes) {
    writeText(kLastSeenGroup, change.name, change.qspice);

    qInfo().noquote() << QStringLiteral(
                             "QSpice settings: %1 changed in QSpice to "
                             "\"%2\"; QSchEdit keeps \"%3\"")
                             .arg(change.name, change.qspice, change.ours);
  }
}

bool ask(QWidget *parent, const QList<Change> &changes) {
  if (changes.isEmpty()) return false;

  QString rows;
  for (const Change &change : changes)
    rows += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                .arg(label(change.name).toHtmlEscaped(),
                     shown(change.name, change.ours),
                     shown(change.name, change.qspice));

  const QString text =
      tr("<p>QSpice has changed settings that QSchEdit was using.</p>"
         "<table cellspacing=\"0\" cellpadding=\"4\" border=\"1\">"
         "<tr><th>Setting</th><th>QSchEdit</th><th>QSpice now</th></tr>"
         "%1</table>"
         "<p>Use QSpice's new values in QSchEdit? Every open QSchEdit "
         "window is updated.</p>"
         "<p>No keeps QSchEdit's values as its own; QSpice's later "
         "changes to them are not asked about again.</p>")
          .arg(rows);

  QMessageBox box(QMessageBox::Question, tr("QSpice Settings Changed"), text,
                  QMessageBox::Yes | QMessageBox::No, parent);
  box.setTextFormat(Qt::RichText);
  box.setDefaultButton(QMessageBox::Yes);
  return box.exec() == QMessageBox::Yes;
}

void setOurs(const QString &name, const QString &text) {
  writeText(kShadowGroup, name, text);
  prefs::useValue(name, text);

  qInfo().noquote() << QStringLiteral("QSpice settings: QSchEdit's %1 set to "
                                      "\"%2\" (QSpice not changed)")
                           .arg(name, text);
}

bool isDrawingValue(const QString &name) { return name != kUserSymDirs; }

bool isColor(const QString &name) {
  static const QStringList kSizes = {
      QStringLiteral("JunctionSize"), QStringLiteral("CADlineWidth"),
      QStringLiteral("BUSwidthMultiplier"), QStringLiteral("DefaultTextSize")};
  return isDrawingValue(name) && !kSizes.contains(name);
}

QStringList colorNames() {
  QStringList names;
  for (const QString &name : prefs::shadowableNames())
    if (isColor(name)) names.append(name);
  return names;
}

QString label(const QString &name) {
  // QSpice's own wording (its Color Preferences list), with its two slips
  // put right: "Hierarchal" and "Pin Color Color".
  static const QHash<QString, const char *> kLabels = {
      {QStringLiteral("CADHighlightColor"), "Highlight Color"},
      {QStringLiteral("CADBackgroundColor"), "Background"},
      {QStringLiteral("CADbomberSight"), "Schematic Grid Color"},
      {QStringLiteral("CADgrapicAnnotation"), "Graphic Annotation Color"},
      {QStringLiteral("CADsolidAnnotation"), "Solid Annotation Fill Color"},
      {QStringLiteral("CADgrapicText"), "Symbol Graphic Text Color"},
      {QStringLiteral("CADnormalText"), "Component Text Color"},
      {QStringLiteral("CADnormalSchText"), "Schematic Text Color"},
      {QStringLiteral("CADcommentText"), "Comment Text Color"},
      {QStringLiteral("CADnetLabelText"), "Net Label Color"},
      {QStringLiteral("CADwireColor"), "Wire Color"},
      {QStringLiteral("CADhighlightWireColor"), "Highlight Wire Color"},
      {QStringLiteral("CADpinDotColor"), "Pin Dot Color"},
      {QStringLiteral("CADspritedAnchor"), "Sprited Anchor Color"},
      {QStringLiteral("CADpinColor"), "Pin Color"},
      {QStringLiteral("CADportBkColor"), "Port Background Color"},
      {QStringLiteral("CADhierarchalBlock"), "Hierarchical Box Color"},
      {QStringLiteral("CADhierarchalFill"), "Hierarchical Fill Color"},
      {QStringLiteral("CADunconnectedPin"), "Unconnected Pin Color"},
      {QStringLiteral("CADbusTapError"), "Incorrect Bus Tap Color"},
      {QStringLiteral("JunctionSize"), "Junction Size"},
      {QStringLiteral("CADlineWidth"), "Default Line Width"},
      {QStringLiteral("BUSwidthMultiplier"), "Bus Width Multiplier"},
      {QStringLiteral("DefaultTextSize"), "Default Text Size"},
      {QStringLiteral("UserSymbolDirectories"), "User Symbol Folders"},
  };

  const char *text = kLabels.value(name, nullptr);
  return (text != nullptr) ? tr(text) : name;
}

QString qspiceValue(const QString &name) {
  return qspiceText(prefs::readRegistry(), name);
}

void useQSpice(const QStringList &names) {
  const QHash<QString, QString> registry = prefs::readRegistry();

  for (const QString &name : names) {
    const QString qspice = qspiceText(registry, name);
    writeText(kShadowGroup, name, qspice);
    writeText(kLastSeenGroup, name, qspice);
    prefs::useValue(name, qspice);
  }

  if (!names.isEmpty())
    qInfo().noquote() << QStringLiteral("QSpice settings: following QSpice "
                                        "again for %1")
                             .arg(names.join(QStringLiteral(", ")));
}

QString userSymbolDirectoriesName() { return kUserSymDirs; }

} // namespace QSpiceShadow
