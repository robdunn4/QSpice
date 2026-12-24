#pragma once

#include <QDialog>
#include <QHash>
#include <QPointF>
#include <QString>
#include <QStringList>

#include <functional>
#include <utility>

class QComboBox;
class QHBoxLayout;
class QLabel;
class QSpinBox;
class SchView;

// Preferences > Color Preferences: QSchEdit's own copies of QSpice's 20
// schematic colors (QSpiceShadow), edited with a live preview.
//
// - The list names the 20 colors in QSpice's order, each with a swatch;
//   a click on the schematic chooses one too (colorNameAt()).
// - Red, Green and Blue boxes (the mouse wheel works over them) and
//   Choose Color..., Qt's color dialog.
// - Default Color: the chosen color back to QSpice's current value;
//   Reset Colors: all 20 (asked first). A color equal to QSpice's is
//   FOLLOWING QSpice again; the note under the boxes says which.
// - Import Theme... and Export Theme...: not implemented yet.
//
// Every change is applied at once to the colors in use
// (sch::link::prefs::useValue()) and reported to the preview handler, so
// the owning window redraws. OK keeps the changes, written to QSchEdit.ini
// -- QSpice's registry is never written; Cancel (or Escape) puts every
// color back as it was.
//
// Modeless: the owning window keeps its schematic clickable for picking.
// Deliberately has no Qt meta-object macro: lambdas only, so no moc.
class ColorPrefsDlg : public QDialog {
public:
  explicit ColorPrefsDlg(QWidget *parent = nullptr);

  // Called after the colors in use change -- each live edit, and Cancel
  // putting them back -- with the names that changed.
  void setPreviewHandler(std::function<void(const QStringList &)> handler) {
    previewHandler = std::move(handler);
  }

  // Makes `name` the color being edited -- a click on the schematic.
  void selectColor(const QString &name);

  // The names OK wrote to the ini (empty until then, and after Cancel).
  const QStringList &committed() const { return committedNames; }

  // Which color the object at `scenePos` in `view` is drawn with: its
  // registry name ("CADwireColor"), "CADBackgroundColor" for empty
  // canvas. Highlight, Grid, Sprited Anchor and Incorrect Bus Tap are
  // never answered -- nothing clickable is drawn in them.
  static QString colorNameAt(const SchView *view, const QPointF &scenePos);

protected:
  // OK: the changes written; Cancel: the original colors put back.
  void done(int result) override;

  // One of the Red, Green and Blue boxes, captioned, added to `row`.
  QSpinBox *addRgbBox(QHBoxLayout *row, const QString &caption);

  // The color being edited.
  QString current() const;

  // `values` (name -> registry text) made the colors in use, the
  // controls updated, and the preview handler told.
  void setWorking(const QHash<QString, QString> &values);

  // The controls showing the current color.
  void showCurrent();

  // The list's swatch for `name`.
  void updateSwatch(int row);

  void onRgbChanged();
  void onChooseColor();
  void onDefaultColor();
  void onResetColors();
  void notImplemented(const QString &what);

  QStringList             names;    // the 20, in list order
  QHash<QString, QString> original; // as at opening
  QHash<QString, QString> working;  // as now
  QHash<QString, QString> qspice;   // QSpice's, as at opening

  QComboBox *colorCombo = nullptr;
  QLabel    *swatch     = nullptr;
  QSpinBox  *redBox     = nullptr;
  QSpinBox  *greenBox   = nullptr;
  QSpinBox  *blueBox    = nullptr;
  QLabel    *noteLbl    = nullptr;

  bool updating = false; // the controls being set, not edited

  std::function<void(const QStringList &)> previewHandler;
  QStringList                              committedNames;
};
