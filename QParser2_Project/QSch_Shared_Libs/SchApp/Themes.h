#pragma once

#include <QColor>
#include <QHash>
#include <QList>
#include <QString>

#include <array>

#include <RenderStyle.h>

class QSettings;

// Themes (Robert, 2026-12-24): The colors and line widths a schematic is
// drawn with, in three sets.
//
//   Light  For the screen, as QSpice ships its colors.
//   Dark   For the screen, on a dark canvas.
//   Print  For printing and exporting.
//
// The program ships all three and keeps the user's in ONE settings file,
// a section per theme:
//
//     [Light]
//     Background=#FFFFE9
//     Wire=#0000FF
//     LineWidth=1.5
//
// QSpice's colors are not followed: QSpice has one set, and its changes
// are not copied in.  (QSpice's registry is never written either.)
//
// Text sizes are the same in every theme, so they are not here.
//
// Each program adds its own entries to the shared ones, drawingEntries()
// -- QSchEdit its selection colors and the like.  An entry's value is
// kept as text: "#RRGGBB"; "none" or "auto" where the entry allows it;
// or a number.  Missing or unreadable values are the shipped ones.
//
// Shared (SchApp) so the viewer can use the same themes.  No moc.
namespace sch::app::themes {

enum class Theme { Light, Dark, Print };
constexpr int kThemeCount = 3;

// "Light", as the file's section is named.
QString sectionName(Theme theme);

// "Light", as the user sees it.
QString displayName(Theme theme);

// All three, in order.
std::array<Theme, kThemeCount> allThemes();

// What an entry holds.
enum class Kind {
  Color,       // "#RRGGBB"
  ColorOrNone, // a color, or "none" (not drawn)
  ColorOrAuto, // a color, or "auto" (worked out by the program)
  Number       // a decimal number within [min, max]
};

struct Entry {
  QString key;   // "Wire": The key in the file
  QString label; // "Wire Color": What the dialog shows
  QString tip;   // A sentence on what it colors, or empty
  Kind    kind = Kind::Color;

  // Number only.
  double min      = 0.0;
  double max      = 0.0;
  int    decimals = 1;

  // QSpice's registry name of the same setting ("CADwireColor"), or
  // empty for a program's own.
  QString qspiceName;

  // Whether printing or exporting draws with it: The Print theme lists
  // only those.
  bool printed = true;

  // The value shipped in each theme, in Theme order.
  std::array<QString, kThemeCount> shipped;
};

// The key -> value text of one theme.
using Values = QHash<QString, QString>;

// QSpice's 20 schematic colors and three line metrics, in QSpice's order.
const QList<Entry> &drawingEntries();

// The values of `theme` as shipped.
Values shipped(const QList<Entry> &entries, Theme theme);

// The values of `theme` in `file` (at its top level), the shipped value
// for any missing or unreadable.
Values read(QSettings &file, const QList<Entry> &entries, Theme theme);

// `values` written as `theme`'s section of `file`.
void write(QSettings &file, const QList<Entry> &entries, Theme theme,
           const Values &values);

// Each entry missing from `file` written with its shipped value, so every
// one can be found in the file.  Values already there are left alone.
void writeMissing(QSettings &file, const QList<Entry> &entries);

// The drawing entries of `values` put into `style`; the rest of it as it
// was.
void applyTo(const Values &values, sch::render::RenderStyle &style);

// A value's text as a color: Invalid for "none", "auto", a number, or
// anything unreadable.
QColor colorOf(const QString &text);

// "#RRGGBB".
QString textOf(const QColor &color);

// "none" and "auto".
QString noneText();
QString autoText();
bool    isNone(const QString &text);
bool    isAuto(const QString &text);

// The same value: "#c80000" is "#C80000", and "1.50" is "1.5".
bool same(const QString &a, const QString &b);

// Whether `text` is a good value for `entry`.
bool valid(const Entry &entry, const QString &text);

// Which screen theme the user chose.
enum class ScreenChoice { Light, Dark, FollowWindows };

// "Light", "Dark", "FollowWindows", as a setting writes it, and back
// (FollowWindows for anything else).
QString      choiceText(ScreenChoice choice);
ScreenChoice choiceOf(const QString &text);

// The theme to draw the screen with: Follow Windows is Dark while Windows
// shows apps dark, else Light.
Theme screenTheme(ScreenChoice choice);

// The whole program's light or dark look -- menus, panes, dialogs -- set
// to match the choice: Light or Dark whatever Windows shows, or Windows'
// own for Follow Windows (Robert, 2026-12-24).  Qt 6.8 and later; before
// that, the look follows Windows whatever the choice.  Call before
// screenTheme(), which reads the look Qt reports.
void applyAppScheme(ScreenChoice choice);

} // namespace sch::app::themes
