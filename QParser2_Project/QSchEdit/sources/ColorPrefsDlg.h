#pragma once

#include <QDialog>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QString>

#include <array>
#include <functional>
#include <utility>

#include <Themes.h>

#include "InputPrefs.h"

class QCheckBox;
class QDoubleSpinBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSpinBox;
class QTabBar;
class QTableWidget;
class SchView;

// Preferences > Themes (Robert, 2026-12-24; Colors before): The Light,
// Dark, and Print themes, a tab each, edited with a live preview of the
// one on screen.
//
// - The table: QSpice's 20 schematic colors and three line metrics
//   (themes::drawingEntries()), then QSchEdit's own nine colors (the
//   selection colors, Do Not Stuff, the text anchor mark, and the
//   operating-point tooltip).  The Print tab lists only what prints.
//   Each row shows the value and whether it is changed from the shipped
//   theme.  A click on the schematic selects the row of the color it is
//   drawn with (colorNameAt()), on the screen's tab.
// - Under the table, the selected entry: For a color, Red, Green, and
//   Blue boxes (the mouse wheel works over them) and Choose Color...,
//   QSchEdit's own picker; the text anchor mark's colors may also be None
//   and the tooltip's Automatic, which takes the theme's net label and
//   background colors.  For a line metric, a number box.
// - Default: The selected entry back to the shipped theme's value.  Reset
//   Theme: Every entry of the tab shown so (asked first).
// - Import Theme... and Export Theme...: Not implemented yet.
//
// Changes to the screen's theme are applied at once through the preview
// handler, so the owning window redraws.  OK writes every theme to
// QSchEdit_Themes.ini.  Cancel, Escape, or the close button asks before
// discarding changes, then puts the screen back as it was.
//
// Modeless: The owning window keeps its schematic clickable for picking.
// Deliberately has no Qt meta-object macro: Lambdas only, so no moc.
class ColorPrefsDlg : public QDialog {
public:
  // `live`: The owning window's Prefs, for which theme is on screen.
  explicit ColorPrefsDlg(const Prefs *live, QWidget *parent = nullptr);

  // Called with the screen theme's values after each change to them, and
  // after Cancel puts them back.
  void setPreviewHandler(
      std::function<void(const sch::app::themes::Values &)> handler) {
    previewHandler = std::move(handler);
  }

  // Makes the entry `key` the one being edited, on the screen's tab -- a
  // click on the schematic.
  void selectColor(const QString &key);

  // How many entries OK wrote (0 until then, and after Cancel).
  int committedCount() const { return committed; }

  // Cancel, Escape, and the close button: Asks first when there are
  // changes, then done(Rejected).
  void reject() override;

  // OK: The changes written; Rejected: The screen's theme put back.
  // Public so the owning window can close it without the question.
  void done(int result) override;

  // Which color the object at `scenePos` in `view` is drawn with: Its
  // theme key ("Wire"), "Background" for empty canvas.  Highlight, Grid,
  // Sprited Anchor and Incorrect Bus Tap are never answered -- nothing
  // clickable is drawn in them.
  static QString colorNameAt(const SchView *view, const QPointF &scenePos);

protected:
  using Theme  = sch::app::themes::Theme;
  using Values = sch::app::themes::Values;
  using Entry  = sch::app::themes::Entry;

  // The theme of the tab shown.
  Theme shownTheme() const;
  int   shownIndex() const;

  // The selected row; -1 if none.
  int current() const;

  // Whether a row differs from the shipped theme.
  bool isChanged(int row) const;

  // `values` (key -> text) made the tab's working values, the table and
  // controls updated, and -- for the screen's theme -- the preview
  // handler told.
  void setWorking(const Values &values);

  // The rows the tab shows, and every row's cells.
  void showTheme();

  // A row's cells, from the tab's working values.
  void showRow(int row);

  // The controls showing the selected entry.
  void showCurrent();

  // Whether any value differs from what it was at opening.
  bool unsaved() const;

  void onRgbChanged();
  void onNumberChanged(double value);
  void onAlsoToggled(bool on);
  void onChooseColor();
  void onDefault();
  void onResetTheme();
  void notImplemented(const QString &what);

  // One of the Red, Green and Blue boxes, captioned, added to `row`.
  QSpinBox *addRgbBox(QHBoxLayout *row, const QString &caption);

  QList<Entry> entries;
  Theme        screen = Theme::Light; // the theme on screen

  std::array<Values, sch::app::themes::kThemeCount> original; // at opening
  std::array<Values, sch::app::themes::kThemeCount> working;  // as now

  QTabBar         *tabs     = nullptr;
  QLabel          *introLbl = nullptr;
  QTableWidget    *table    = nullptr;
  QLabel          *swatch   = nullptr;
  QList<QWidget *> colorCtls;  // shown for a color
  QList<QWidget *> numberCtls; // shown for a number
  QSpinBox        *redBox    = nullptr;
  QSpinBox        *greenBox  = nullptr;
  QSpinBox        *blueBox   = nullptr;
  QPushButton     *chooseBtn = nullptr;
  QCheckBox       *alsoBox   = nullptr; // None or Automatic, where allowed
  QDoubleSpinBox  *numberBox = nullptr;
  QLabel          *noteLbl   = nullptr;

  bool updating = false; // the controls being set, not edited

  std::function<void(const Values &)> previewHandler;
  int                                 committed = 0;
};
