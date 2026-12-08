#pragma once

#include <QDialog>
#include <QString>

#include "DllTools.h"

class QCheckBox;
class QComboBox;
class QSpinBox;

// Preferences > Compilers and Editors (C++ DLL Tools until 0.4.40): which
// DllTools setups are used -- the editor for text files, the editor for
// Digital Mars code, the editor for other code, and the compiler for
// sources with no compiler mark -- the stale-DLL check before a run, and
// the compile timeout. Shows what was found where (QUX.exe, Digital
// Mars, VS Code, Visual Studio and its 32-bit tools).
//
// "Use .clang-format": formatting code made by Create C++ Template, and
// VS Code's format on save -- with the style file that applies in the
// current project's folder (the active schematic's), and a button that
// sets that folder's VS Code settings to match the box now.
//
// Setups whose program was not found are listed grayed, "(not found)".
// QSpice's editor is not offered for other code: its Compile always runs
// Digital Mars.
//
// The dialog only chooses; the caller saves (DllTools::saveUse()).
//
// No Q_OBJECT -- lambdas only -- so no moc.
class DllToolsDlg : public QDialog {
public:
  // `projectDir`: the active schematic's folder; empty when there is no
  // saved one.
  DllToolsDlg(const DllTools::Settings &settings, const QString &projectDir,
              QWidget *parent = nullptr);

  // The settings as chosen.
  DllTools::Settings chosen() const;

protected:
  // Fills `combo` with `setups` -- each found one by its label, the rest
  // grayed -- leaving out QSpice's editor when `noQSpice`, and selects
  // `current`, added as "(no setup)" if it names none.
  void fill(QComboBox *combo, const QList<DllTools::Setup> &setups,
            const QString &current, bool noQSpice);

  // Fills `combo` with the text editor setups, selecting the one in use.
  // One that cannot start an empty document is marked "(opens files
  // only)".
  void fillText(QComboBox *combo);

  DllTools::Settings settings;
  DllTools::Files    probe; // stands in for a source when testing a setup
  QString            projectDir;

  QComboBox *dmcEditorCombo    = nullptr;
  QComboBox *otherEditorCombo  = nullptr;
  QComboBox *textEditorCombo   = nullptr;
  QComboBox *compilerCombo     = nullptr;
  QCheckBox *checkBeforeRunBox = nullptr;
  QSpinBox  *timeoutSpin       = nullptr;
  QCheckBox *clangFormatBox    = nullptr;
};
