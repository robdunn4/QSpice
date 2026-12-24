#pragma once

#include <QDialog>
#include <QList>
#include <QSet>
#include <QString>

#include <CodeTemplate.h>

#include "DllTools.h"

class QCheckBox;
class QComboBox;
class QVBoxLayout;

// The choices before code is generated from a template (SchCodeGen):
// which template, when there are several of the kind, and the template's
// own options -- built from its @option lines, so a template file decides
// what is offered. QSpice's "Advanced C++ Template Options", with the
// label on the left and the box on the right as there.
//
// An option that requires another is grayed while that one is off, and
// counts as off (Context::isOn()).
//
// Below the options, "Open in:": the editor that opens the file once it
// is written -- preset to the DmcEditor or OtherEditor (DllTools) for the
// chosen template's @compiler, else the first allowed for that code --
// offering the editors found, and Don't Open. QSpice's is offered for any
// code; for code its Compile cannot build (it always runs Digital Mars)
// it is marked so, and never preset. For this file only: nothing is
// remembered.
//
// No Q_OBJECT -- lambdas only -- so no moc.
class CodeGenDlg : public QDialog {
public:
  // `labels` fills the placeholders in option labels ("Include a struct
  // {{STRUCT}} template:"). `initial` is the template to open on.
  // `settings` and `files` decide the editors offered.
  CodeGenDlg(const QString                       &caption,
             const QList<sch::codegen::Template> &templates, int initial,
             const sch::codegen::Context &labels,
             const DllTools::Settings &settings, const DllTools::Files &files,
             QWidget *parent = nullptr);

  // The chosen template's index in the list given.
  int chosen() const;

  // The options ticked -- those grayed included; Context::isOn() counts
  // them as off.
  QSet<QString> optionsOn() const;

  // The editor setup chosen to open the file; empty: Don't Open.
  QString openIn() const;

protected:
  // The option boxes for the template at `index`, replacing any shown.
  void showOptions(int index);

  // Grays each option whose required one is off.
  void updtEnabled();

  // The "Open in:" list for the template at `index`.
  void fillEditors(int index);

  QList<sch::codegen::Template> templates;
  sch::codegen::Context         labels;
  DllTools::Settings            settings;
  QStringList                   found; // editor setups whose program was found

  QComboBox         *templateCombo = nullptr; // only with several templates
  QComboBox         *editorCombo   = nullptr;
  QVBoxLayout       *optionsLayout = nullptr;
  QList<QCheckBox *> boxes; // parallel to the template's options
  int                current = 0;
};
