#pragma once

#include <QDialog>
#include <QWidget>

#include "SchPrint.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;

namespace sch::output {

// Printing Defaults' controls, as a panel: In a dialog of its own
// (SchPrintDefaultsDlg, QSchView's Options) or as a page of a program's
// preferences (QSchEdit's Printing page).  What the Print dialog opens
// with, and the ONLY place (besides Headers/Footers, and the question
// the Print dialog's Configure... asks) that writes print settings to the
// program's .ini.  Changes made in the Print dialog itself last for that
// print only.
//
// Never opens the printer: Printers are listed by name, and the paper
// from the standard sizes, so a printer that is asleep cannot hold the
// panel up.
//
// Works on copies; save() writes them.  No Q_OBJECT -- lambdas only -- so
// no moc.
class SchPrintDefaultsPanel : public QWidget {
public:
  // `print`: The program's printing -- its .ini and its own defaults.
  // `shownPath`: The file the window shows, for the header/footer
  // sample; empty while it shows none.
  SchPrintDefaultsPanel(const SchPrint *print, const QString &shownPath,
                        QWidget *parent = nullptr);

  // Every setting as a fresh install has it, in the controls only.  The
  // file is untouched until save().
  void restoreDefaults();

  // Whether the controls differ from what was last saved (or read).
  bool changed();

  // Writes everything to the .ini.
  void save();

  // What the header/footer fields become, for the sample line -- built
  // WITHOUT the printer: Page 1 of 1, the printer saved in `settings`'
  // file.  For `filePath`, or a made-up "Example.qsch" when it is empty.
  static SchPrintContext sampleContext(const QString          &filePath,
                                       const SchPrintSettings &settings);

protected:
  void buildUi();

  // The controls from `settingsCopy` and `choiceCopy`.
  void showValues();

  // The controls back into `settingsCopy` and `choiceCopy`.
  void readValues();

  // The controls as last saved, for changed().  Read back from the
  // controls rather than the file, so a scale the controls round is not
  // a change.
  void markSaved();

  void showScale();
  void onUnitChanged();
  void onHeaderFooter();

  QString          docPath;
  SchPrintSettings programDefaults; // as a fresh install
  QString          iniPath;
  SchPrintSettings settingsCopy;
  SchPrinterChoice choiceCopy;
  SchPrintSettings savedSettings; // as last saved, for changed()
  SchPrinterChoice savedChoice;

  bool loading = false;

  QComboBox      *modeCombo     = nullptr;
  QDoubleSpinBox *scaleSpin     = nullptr;
  QComboBox      *unitCombo     = nullptr;
  QCheckBox      *autoOrientChk = nullptr;
  QCheckBox      *overlapChk    = nullptr;
  QDoubleSpinBox *overlapSpin   = nullptr;
  QCheckBox      *cropChk       = nullptr;
  QDoubleSpinBox *minLineSpin   = nullptr;
  QSpinBox       *pageLimitSpin = nullptr;
  QCheckBox      *headerChk     = nullptr;
  QCheckBox      *footerChk     = nullptr;
  QCheckBox      *backgroundChk = nullptr;
  QComboBox      *printerCombo  = nullptr;
  QComboBox      *paperCombo    = nullptr;
  QComboBox      *orientCombo   = nullptr;
};

// Printing Defaults as a dialog -- Options in QSchView: The panel above
// with OK, Cancel, Restore Defaults, and Help.  Shared by both programs;
// QSchEdit shows the panel on the Printing page of its Preferences
// instead.
class SchPrintDefaultsDlg : public QDialog {
public:
  SchPrintDefaultsDlg(const SchPrint *print, const QString &shownPath,
                      QWidget *parent = nullptr);

  // Writes everything to the .ini.  Call on Accepted.
  void save() { panel->save(); }

  // As SchPrintDefaultsPanel::sampleContext().
  static SchPrintContext sampleContext(const QString          &filePath,
                                       const SchPrintSettings &settings) {
    return SchPrintDefaultsPanel::sampleContext(filePath, settings);
  }

protected:
  SchPrintDefaultsPanel *panel = nullptr;
};

} // namespace sch::output
