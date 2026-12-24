#pragma once

#include <QDialog>
#include <QList>
#include <QString>

#include "SelGuide.h"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QResizeEvent;
class QShowEvent;
class QTableWidget;
class QUndoStack;
class QWidget;

namespace sch::render {
class SchItemBase;
}

// The selection guide for a component: a table of the parts its LIBRARY
// offers for its kind (SelGuide) -- the file its «library» record names,
// as QSpice's -- the chosen part's .model below, More Info and
// Buy Now beside Cancel and OK. OK writes the part number as the
// component's VALUE (text record 1) -- QSpice finds the model in that
// same library at simulation time.
//
// Beyond QSpice's own:
//   - a guide for EMBEDDED library text too, not only a named file;
//   - a Part Number Search in every guide, filtering as you type;
//   - columns sort on a click of their heading, numerically;
//   - Buy Now on every part;
//   - resizable, never narrower than its title.
//
// Gate Voltage (FET guides) is a GUESS at QSpice's field: given, the
// Rds(on) column of a VDMOS part becomes Rs + Rd + 1/(Kp(|Vgs| - |Vto|)),
// its linear-region on-resistance at that drive; parts without those
// parameters, or not turned on, keep their rated Ron.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class SelGuideDlg : public QDialog {
public:
  // Whether `comp` has a guide: its symbol's type has parts loaded.
  static bool available(sch::render::SchItemBase *comp);

  // The whole gesture: the dialog, then -- on OK with a different part
  // -- the value written, pushed onto `stack`. False if nothing changed.
  // `schematicDir`: the schematic's folder, searched first for the
  // library -- see SelGuide::readLibrary().
  static bool choosePart(QWidget *parent, QUndoStack *stack,
                         sch::render::SchItemBase *comp,
                         const QString            &schematicDir);

  // `library`: the parts to offer, read by SelGuide::readLibrary().
  SelGuideDlg(const QString &symType, const QString &current,
              const SelGuide::PartSet &library, QWidget *parent = nullptr);

  // The chosen part's name; empty if none is chosen.
  QString partName() const;

protected:
  void buildUi();

  // Fills the table from the library, the search and the gate voltage,
  // keeping the chosen part selected if it is still shown.
  void fillTable();

  // The part a row shows, or null.
  const SelGuide::Part *partAt(int row) const;
  const SelGuide::Part *chosenPart() const;

  // The text shown for a rating -- see SelGuide::Column -- with the gate
  // voltage applied to Rds(on).
  bool cellValue(const SelGuide::Part &part, const SelGuide::Column &column,
                 double &value) const;

  // Scales the columns, keeping their proportions, so together they fill
  // the table's width -- on every resize of the dialog. A column dragged
  // wider than that brings a scroll bar until the dialog is next resized.
  void fitColumns();

  void resizeEvent(QResizeEvent *event) override;
  void showEvent(QShowEvent *event) override;

  void updateDetails();
  void updateTitle();

  int titleWidth() const;

  QString symType;
  QString current;
  QString columnsLayout; // the headers the widths were last sized for

  SelGuide::PartSet             library;
  QList<SelGuide::Column>       columns;
  QList<const SelGuide::Part *> shown; // by table row's data, see partAt()

  QLineEdit      *searchEdit = nullptr;
  QLineEdit      *gateEdit   = nullptr; // FET guides only
  QTableWidget   *table      = nullptr;
  QPlainTextEdit *details    = nullptr;
  QPushButton    *infoBtn    = nullptr;
  QPushButton    *buyBtn     = nullptr;
  QPushButton    *okBtn      = nullptr;
};
