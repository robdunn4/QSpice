#include "Themes.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>

#include <cmath>

using sch::render::RenderStyle;

namespace sch::app::themes {

namespace {

QString tr(const char *text) {
  return QCoreApplication::translate("sch::app::themes", text);
}

// One drawing color: Its key, label, QSpice's name, and the Light, Dark,
// and Print values.  Light is QSpice's own (RenderStyle's stock values);
// Dark and Print are first guesses, to be tuned (Robert, 2026-12-24).
Entry color(const char *key, const char *label, const char *qspiceName,
            const char *light, const char *dark, const char *print,
            bool printed = true) {
  Entry entry;
  entry.key        = QString::fromLatin1(key);
  entry.label      = tr(label);
  entry.qspiceName = QString::fromLatin1(qspiceName);
  entry.printed    = printed;
  entry.shipped    = {QString::fromLatin1(light), QString::fromLatin1(dark),
                      QString::fromLatin1(print)};
  return entry;
}

Entry number(const char *key, const char *label, const char *qspiceName,
             double min, double max, const char *light, const char *dark,
             const char *print) {
  Entry entry    = color(key, label, qspiceName, light, dark, print);
  entry.kind     = Kind::Number;
  entry.min      = min;
  entry.max      = max;
  entry.decimals = 2;
  return entry;
}

QList<Entry> makeDrawingEntries() {
  // QSpice's wording (its Color Preferences list), with its two slips put
  // right: "Hierarchal" and "Pin Color Color".
  QList<Entry> entries = {
      color("Highlight", "Highlight Color", "CADHighlightColor", "#646432",
            "#C8C878", "#646432", false),
      color("Background", "Background", "CADBackgroundColor", "#FFFFE9",
            "#1E1E24", "#FFFFFF"),
      color("Grid", "Schematic Grid Color", "CADbomberSight", "#000000",
            "#6E6E6E", "#000000", false),
      color("GraphicAnnotation", "Graphic Annotation Color",
            "CADgrapicAnnotation", "#0000FF", "#78AAFF", "#0000FF"),
      color("SolidAnnotationFill", "Solid Annotation Fill Color",
            "CADsolidAnnotation", "#FFFF00", "#6E6420", "#FFFFAA"),
      color("GraphicText", "Symbol Graphic Text Color", "CADgrapicText",
            "#0000FF", "#78AAFF", "#0000FF"),
      color("ComponentText", "Component Text Color", "CADnormalText", "#000000",
            "#E6E6E6", "#000000"),
      color("SchematicText", "Schematic Text Color", "CADnormalSchText",
            "#000000", "#E6E6E6", "#000000"),
      color("CommentText", "Comment Text Color", "CADcommentText", "#0000FF",
            "#6EBEFF", "#0000FF"),
      color("NetLabel", "Net Label Color", "CADnetLabelText", "#FF0000",
            "#FF6E6E", "#E00000"),
      color("Wire", "Wire Color", "CADwireColor", "#0000FF", "#64A0FF",
            "#0000FF"),
      color("HighlightWire", "Highlight Wire Color", "CADhighlightWireColor",
            "#E1E164", "#F0F078", "#E1E164", false),
      color("PinDot", "Pin Dot Color", "CADpinDotColor", "#000000", "#E6E6E6",
            "#000000"),
      color("SpritedAnchor", "Sprited Anchor Color", "CADspritedAnchor",
            "#FFFF00", "#FFFF00", "#FFFF00", false),
      color("Pin", "Pin Color", "CADpinColor", "#000000", "#DCDCDC", "#000000"),
      color("PortBackground", "Port Background Color", "CADportBkColor",
            "#FFFFFF", "#32323C", "#FFFFFF"),
      color("HierarchicalBox", "Hierarchical Box Color", "CADhierarchalBlock",
            "#0000FF", "#78AAFF", "#0000FF"),
      color("HierarchicalFill", "Hierarchical Fill Color", "CADhierarchalFill",
            "#C8C8C8", "#46464F", "#DCDCDC"),
      color("UnconnectedPin", "Unconnected Pin Color", "CADunconnectedPin",
            "#FFFFFF", "#FFFFFF", "#FFFFFF"),
      color("BusTapError", "Incorrect Bus Tap Color", "CADbusTapError",
            "#FF0000", "#FF5050", "#FF0000"),
      number("JunctionSize", "Junction Size", "JunctionSize", 0.1, 10.0, "1",
             "1", "1"),
      number("LineWidth", "Default Line Width", "CADlineWidth", 0.1, 20.0,
             "1.5", "1.5", "2"),
      number("BusWidthMultiplier", "Bus Width Multiplier", "BUSwidthMultiplier",
             0.0, 20.0, "2", "2", "2"),
  };

  entries[1].tip  = tr("The canvas.");
  entries[3].tip  = tr("Symbol line work and drawn shapes.");
  entries[4].tip  = tr("The fill of shapes filled with Solid Fill Color.");
  entries[20].tip = tr("How big a junction dot is drawn: A multiplier.");
  entries[21].tip = tr("The width of lines whose width is 0 (Default) in the "
                       "file.");
  entries[22].tip = tr("How much wider a bus is drawn than a wire.");
  return entries;
}

bool isNumber(const QString &text, double &value) {
  bool ok = false;
  value   = text.trimmed().toDouble(&ok);
  return ok && std::isfinite(value);
}

} // namespace

QString sectionName(Theme theme) {
  switch (theme) {
  case Theme::Light:
    return QStringLiteral("Light");
  case Theme::Dark:
    return QStringLiteral("Dark");
  case Theme::Print:
    return QStringLiteral("Print");
  }
  return QStringLiteral("Light");
}

QString displayName(Theme theme) {
  switch (theme) {
  case Theme::Light:
    return tr("Light");
  case Theme::Dark:
    return tr("Dark");
  case Theme::Print:
    return tr("Print");
  }
  return tr("Light");
}

std::array<Theme, kThemeCount> allThemes() {
  return {Theme::Light, Theme::Dark, Theme::Print};
}

const QList<Entry> &drawingEntries() {
  static const QList<Entry> entries = makeDrawingEntries();
  return entries;
}

Values shipped(const QList<Entry> &entries, Theme theme) {
  Values values;
  for (const Entry &entry : entries)
    values.insert(entry.key, entry.shipped[static_cast<int>(theme)]);
  return values;
}

Values read(QSettings &file, const QList<Entry> &entries, Theme theme) {
  Values values = shipped(entries, theme);

  file.beginGroup(sectionName(theme));
  for (const Entry &entry : entries) {
    const QString text = file.value(entry.key).toString().trimmed();
    if (valid(entry, text)) values.insert(entry.key, text);
  }
  file.endGroup();
  return values;
}

void write(QSettings &file, const QList<Entry> &entries, Theme theme,
           const Values &values) {
  file.beginGroup(sectionName(theme));
  for (const Entry &entry : entries)
    if (values.contains(entry.key))
      file.setValue(entry.key, values.value(entry.key));
  file.endGroup();
}

void writeMissing(QSettings &file, const QList<Entry> &entries) {
  for (const Theme theme : allThemes()) {
    file.beginGroup(sectionName(theme));
    for (const Entry &entry : entries)
      if (!file.contains(entry.key))
        file.setValue(entry.key, entry.shipped[static_cast<int>(theme)]);
    file.endGroup();
  }
}

void applyTo(const Values &values, RenderStyle &style) {
  // A value missing or unreadable leaves the style's as it was.
  const auto setColor = [&values](const char *key, QColor &target) {
    const QColor color = colorOf(values.value(QString::fromLatin1(key)));
    if (color.isValid()) target = color;
  };
  const auto setNumber = [&values](const char *key, double &target) {
    double value = 0.0;
    if (isNumber(values.value(QString::fromLatin1(key)), value)) target = value;
  };

  setColor("Highlight", style.highlight);
  setColor("Background", style.background);
  setColor("Grid", style.grid);
  setColor("GraphicAnnotation", style.graphicAnnotation);
  setColor("SolidAnnotationFill", style.solidAnnotationFill);
  setColor("GraphicText", style.graphicText);
  setColor("ComponentText", style.componentText);
  setColor("SchematicText", style.schematicText);
  setColor("CommentText", style.commentText);
  setColor("NetLabel", style.netLabelText);
  setColor("Wire", style.wire);
  setColor("HighlightWire", style.highlightWire);
  setColor("PinDot", style.pinDot);
  setColor("SpritedAnchor", style.spritedAnchor);
  setColor("Pin", style.pin);
  setColor("PortBackground", style.portBk);
  setColor("HierarchicalBox", style.hierarchicalBlock);
  setColor("HierarchicalFill", style.hierarchicalFill);
  setColor("UnconnectedPin", style.unconnectedPin);
  setColor("BusTapError", style.busTapError);
  setNumber("JunctionSize", style.junctionSize);
  setNumber("LineWidth", style.cadLineWidth);
  setNumber("BusWidthMultiplier", style.busWidthMultiplier);
}

QColor colorOf(const QString &text) {
  const QString trimmed = text.trimmed();
  if (!trimmed.startsWith(QLatin1Char('#')) || trimmed.size() != 7)
    return QColor();
  return QColor::fromString(trimmed);
}

QString textOf(const QColor &color) {
  return color.name(QColor::HexRgb).toUpper();
}

QString noneText() { return QStringLiteral("none"); }
QString autoText() { return QStringLiteral("auto"); }

bool isNone(const QString &text) {
  return text.trimmed().compare(noneText(), Qt::CaseInsensitive) == 0;
}

bool isAuto(const QString &text) {
  return text.trimmed().compare(autoText(), Qt::CaseInsensitive) == 0;
}

bool same(const QString &a, const QString &b) {
  const QColor colorA = colorOf(a);
  const QColor colorB = colorOf(b);
  if (colorA.isValid() || colorB.isValid()) return colorA == colorB;

  double numberA = 0.0;
  double numberB = 0.0;
  if (isNumber(a, numberA) && isNumber(b, numberB))
    return std::abs(numberA - numberB) < 1e-9;

  return a.trimmed().compare(b.trimmed(), Qt::CaseInsensitive) == 0;
}

bool valid(const Entry &entry, const QString &text) {
  switch (entry.kind) {
  case Kind::Color:
    return colorOf(text).isValid();
  case Kind::ColorOrNone:
    return isNone(text) || colorOf(text).isValid();
  case Kind::ColorOrAuto:
    return isAuto(text) || colorOf(text).isValid();
  case Kind::Number: {
    double value = 0.0;
    return isNumber(text, value) && value >= entry.min && value <= entry.max;
  }
  }
  return false;
}

QString choiceText(ScreenChoice choice) {
  switch (choice) {
  case ScreenChoice::Light:
    return QStringLiteral("Light");
  case ScreenChoice::Dark:
    return QStringLiteral("Dark");
  case ScreenChoice::FollowWindows:
    return QStringLiteral("FollowWindows");
  }
  return QStringLiteral("FollowWindows");
}

ScreenChoice choiceOf(const QString &text) {
  const QString trimmed = text.trimmed();
  if (trimmed.compare(QLatin1String("Light"), Qt::CaseInsensitive) == 0)
    return ScreenChoice::Light;
  if (trimmed.compare(QLatin1String("Dark"), Qt::CaseInsensitive) == 0)
    return ScreenChoice::Dark;
  return ScreenChoice::FollowWindows;
}

Theme screenTheme(ScreenChoice choice) {
  if (choice == ScreenChoice::Light) return Theme::Light;
  if (choice == ScreenChoice::Dark) return Theme::Dark;

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  const bool dark =
      QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
  // Before Qt 6.5 (the test harness): By the palette.
  const bool dark =
      QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
#endif
  return dark ? Theme::Dark : Theme::Light;
}

void applyAppScheme(ScreenChoice choice) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
  QStyleHints *hints = QGuiApplication::styleHints();
  if (choice == ScreenChoice::Light) {
    hints->setColorScheme(Qt::ColorScheme::Light);
    return;
  }
  if (choice == ScreenChoice::Dark) {
    hints->setColorScheme(Qt::ColorScheme::Dark);
    return;
  }
  hints->unsetColorScheme();
#else
  Q_UNUSED(choice);
#endif
}

} // namespace sch::app::themes
