#pragma once

#include <QByteArray>
#include <QColor>
#include <QDialog>
#include <QMap>
#include <QSize>

class ColorHoneycomb;
class ColorSwatches;
class QAbstractButton;
class QButtonGroup;
class QColorDialog;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QVBoxLayout;

// Choosing a color for an element, in QSpice's terms.
//
// The result is a RAW ArgColor value -- mode byte in the top byte, RGB
// in the low three -- not a QColor, because the mode is the point:
// "default", "background" and "foreground" are not colors but
// references, resolved from the registry at paint time so that changing
// a QSpice preference restyles existing files.
//
//   0x01000000  default for the element's type / not filled
//   0x02000000  background color
//   0x03000000  foreground color
//   0x04000000  solid fill color
//   0x00BBGGRR  a custom color
//
// Which options appear depends on the field: a LINE or TEXT color is
// default-or-custom, while a FILL adds the three registry references and
// spells "default" as "Not Filled". That mirrors QSpice's three dialogs,
// which are the same dialog with different option sets.
//
// A custom color is picked from TABS of picker styles -- QSpice's
// honeycomb (ColorHoneycomb) and Qt's own picker embedded (Spectrum) --
// or from RECENT, the last 16 custom colors chosen, or typed as Red,
// Green, Blue or Hex. Picking anywhere selects Custom Color, as clicking
// a cell does in QSpice; every picker follows. The tab last used is
// remembered.
//
// Recent is kept in the .ini and SHARED by every running QSchEdit: OK
// re-reads it, puts the color first and writes it back (so two windows
// saving at once merge rather than clobber), then tells the others,
// whose open color dialogs reload it at once.
class SchColorDlg : public QDialog {
  Q_OBJECT

public:
  // PICTURE: a picture's fill, as QSpice's Image Properties -- the Fill
  // options and, first, Picture, whose Raster OP list (fill modes 0x05
  // to 0x0B) draws the picture.  Below them, the picture's size, Image...
  // and Reset Size -- see setPicture().  Choosing a color option turns
  // the picture off; its data stays, and Picture brings it back.
  //
  // SETTING: A color in Preferences > Colors (Robert, 2026-12-24) --
  // default-or-custom as for a line, with no words about objects; Default
  // Color is the setting's default, and Help opens the Colors page.  See
  // chooseSetting().
  enum class Field { Line, Text, Fill, Picture, Setting };

  // `typeDefault` is the color this element would draw in with mode
  // 0x01 -- it differs by element (symbol line work, text inside a
  // symbol, a top-level label), so the caller supplies it rather than
  // the dialog guessing. Ignored for a FILL, where 0x01 means not
  // filled at all. INVALID for elements whose defaults differ: the
  // Default swatch shows "mixed", and if the color starts on Default the
  // pickers start with nothing picked.
  //
  // `count`: how many elements the color goes to -- shown in the title
  // ("Text Color [3 items]") and explained in the text.
  SchColorDlg(Field which, int rawColor, const QColor &defaultColor,
              int count = 1, QWidget *parent = nullptr);
  ~SchColorDlg() override;

  // The chosen value, in ArgColor form.
  int rawColor() const { return raw; }

  // PICTURE only, before exec(): the picture's file bytes, its own size
  // in pixels, and the size it is placed at, in units.
  void setPicture(const QByteArray &bytes, QSize pixels, QSize placed);

  // PICTURE only, after exec(): the picture's bytes (new if Image... chose
  // another, Convert to PNG or Blend with Canvas Color changed it, or an
  // SVG picture's PNG was redrawn for a new size) and the size to place
  // it at (changed by Image... and Reset
  // Size).
  QByteArray pictureBytes() const;
  QSize      placedSize() const { return picPlaced; }

  // Runs the dialog for one field, for `count` elements; returns false
  // if canceled.
  static bool choose(QWidget *parent, Field field, int current,
                     const QColor &typeDefault, int &chosen, int count = 1);

  // A Preferences color: The dialog titled `title`, starting from
  // `current` -- or from Default Color if `atDefault`.  On OK, either
  // `toDefault` is set, or `chosen` is the custom color.  `defaultColor`
  // may be invalid (a default of "none", say): Default Color then shows
  // no swatch.  False if canceled.
  static bool chooseSetting(QWidget *parent, const QString &title,
                            const QColor &current, bool atDefault,
                            const QColor &defaultColor, QColor &chosen,
                            bool &toDefault);

  // Every open color dialog re-reads Recent from the .ini -- another
  // QSchEdit saved a color to it (AppInstances::RecentColorsChanged).
  static void reloadRecent();

protected:
  // Each option carries a SWATCH showing the color it resolves to, so
  // the choice can be made by eye.
  void addOption(int mode, const QString &label);
  void updtSwatches();

  QColor colorForMode(int mode) const;

  // The custom color set from `source` -- one of the tabs, the Recent
  // row or the fields -- which selects Custom Color, and every OTHER
  // picker brought into step. `source` is skipped so that a field being
  // typed in is not rewritten under the caret.
  void setCustom(const QColor &color, const QObject *source);

  // Every picker shown the custom color, except `source`.
  void showCustom(const QObject *source);

  // The tab chosen remembered, and the dialog fitted to it.
  void onTabChanged(int index);

  // The dialog fitted to the page shown -- see onTabChanged().
  void fitToPage();

  void showEvent(QShowEvent *event) override;

  // A custom color chosen goes to the front of the Recent row.
  void accept() override;

  // Recent, as the .ini holds it: newest first.
  static QList<QColor> readRecent();

  // This dialog's Recent row from the .ini.
  void loadRecent();

  Field field;
  int   raw = 0;

  // The custom RGB kept aside, so switching to Default and back does
  // not lose the color the user picked.
  QColor custom = Qt::black;

  QColor typeDefault = Qt::black;

  QButtonGroup       *group = nullptr;
  QMap<int, QLabel *> swatches;

  QTabWidget     *tabs      = nullptr;
  ColorHoneycomb *honeycomb = nullptr;
  QColorDialog   *spectrum  = nullptr;
  ColorSwatches  *recentRow = nullptr;

  QSpinBox  *redFld  = nullptr;
  QSpinBox  *grnFld  = nullptr;
  QSpinBox  *bluFld  = nullptr;
  QLineEdit *hexFld  = nullptr;
  QLabel    *preview = nullptr;

  // Custom selected with no color picked yet (a group on mixed
  // defaults): OK is disabled and `pickHint` takes the preview's place
  // -- see updtPickState().
  QLabel      *pickHint = nullptr;
  QPushButton *okBtn    = nullptr;
  void         updtPickState();

  bool syncing = false; // see showCustom()

  // PICTURE: the option's row, and the rows below the pickers.
  void addPictureOption();
  void addPictureRows(QVBoxLayout *layout);
  void updtPictureInfo();

  QComboBox   *ropCombo   = nullptr;
  QLabel      *picInfo    = nullptr;
  QPushButton *convertBtn = nullptr;
  QPushButton *blendBtn   = nullptr;
  QByteArray picBytes;
  QSize      picPixels;
  QSize      picPlaced;

  // The color dialogs open in this QSchEdit -- see reloadRecent().
  static inline QList<SchColorDlg *> openDlgs;
};
