#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>

#include <ItemTree.h>

class QComboBox;
class QRadioButton;
class QUndoStack;
class QWidget;

namespace sch::render {
class SchItemBase;
}

// "Standard Value" for resistors, capacitors and inductors: QSpice's
// dialogs that pick a component's VALUE from a preferred-number series.
//
//   Resistor   "Standard Resistor Values"   E96 (1%), E24 (5%), E12 (10%)
//   Capacitor  "Standard Capacitor Values"  E24 (5%), E12 (10%)
//   Inductor   "Inductor Selection Guide"   E24 (5%), E12 (10%)
//
// Offered only for a component whose «type:» is R, C or L -- on its
// context menu and on its VALUE attribute's -- and nowhere else.
//
// The list is editable: any value may be typed. OK writes it to the
// value attribute (text record 1) as one undo step. No Q_OBJECT --
// lambdas only -- so no moc.
class StdValueDlg : public QDialog {
public:
  enum class Kind { Resistor, Capacitor, Inductor };

  // The kind for a «component» node, from its symbol's «type:». False
  // for any other component.
  static bool kindOf(const NodePtr &compNode, Kind &kind);

  // The component's VALUE record: its symbol's second «text» (the first
  // is the designator). Null if it has none.
  static NodePtr valueNode(const NodePtr &compNode);

  // The whole gesture: the dialog for `comp`, then -- if the value
  // changed -- the edit, pushed onto `stack`. False if nothing changed
  // (not R/C/L, no value record, canceled, or the same value).
  static bool editValue(QWidget *parent, QUndoStack *stack,
                        sch::render::SchItemBase *comp);

  // The series' values for `kind`, formatted as QSpice writes them
  // ("1.02K", "4.7µ", "2.2Meg"), smallest first. `series` is 12, 24 or
  // 96.
  static QStringList seriesValues(Kind kind, int series);

  // A SPICE value as a number: "100u", "0.1m", "100µ", "1e-4" and
  // "100uF" are all 1e-4; "4k7" is 4700; "2.2Meg" is 2.2e6 ("M" alone is
  // MILLI). Scale factors ignore case; trailing letters are taken as a
  // unit and ignored. False for anything else -- "<val>", an expression,
  // a parameter.
  static bool parseValue(const QString &text, double &value);

  // The index in `values` (as seriesValues() gives them) nearest
  // `target` by ratio, or -1 if `target` is not positive.
  static int closestIndex(const QStringList &values, double target);

  StdValueDlg(Kind kind, const QString &current, QWidget *parent = nullptr);

  // What the field holds, trimmed.
  QString value() const;

protected:
  void buildUi();

  // The list for the chosen series, with the value nearest `nearText`
  // selected -- or, when that is not a number, the text itself shown.
  // ("near" alone is a macro in windows.h.)
  void fillList(const QString &nearText);

  // The chosen series: 96, 24 or 12.
  int series() const;

  // How wide the window must be for its title to show in full, in
  // logical pixels.
  int titleWidth() const;

  Kind    kind;
  QString current;        // the value when the dialog opened, trimmed
  bool userChose = false; // a value picked or typed since the list was filled

  QComboBox    *valueCombo = nullptr;
  QRadioButton *e96Radio   = nullptr; // resistors only
  QRadioButton *e24Radio   = nullptr;
  QRadioButton *e12Radio   = nullptr;
};
