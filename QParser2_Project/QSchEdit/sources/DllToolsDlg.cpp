#include "DllToolsDlg.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QVBoxLayout>

// Inside the block too: it brings in Qt headers of its own.
#include <QSpiceInstall.h>

#include <algorithm>

namespace {

constexpr int kMaxTimeoutSecs = 3600;

// A found program's path, selectable; or "not found", grayed.
QLabel *pathLabel(const QString &path, QWidget *parent) {
  QLabel *label = new QLabel(parent);
  label->setTextInteractionFlags(Qt::TextSelectableByMouse);

  if (path.isEmpty()) {
    label->setText(QObject::tr("not found"));
    label->setEnabled(false);
    return label;
  }

  label->setText(QDir::toNativeSeparators(path));
  label->setWordWrap(true);
  return label;
}

} // namespace

DllToolsDlg::DllToolsDlg(const DllTools::Settings &toolSettings,
                         const QString &project, QWidget *parent)
    : QDialog(parent), settings(toolSettings), projectDir(project) {
  setWindowTitle(tr("C++ DLL Tools"));
  setWindowFlag(Qt::WindowContextHelpButtonHint, false);
  setSizeGripEnabled(true);

  probe.dir     = QDir::tempPath();
  probe.base    = QStringLiteral("probe");
  probe.cppPath = QDir(probe.dir).filePath(QStringLiteral("probe.cpp"));
  probe.dllPath = QDir(probe.dir).filePath(QStringLiteral("probe.dll"));

  QVBoxLayout *layout = new QVBoxLayout(this);

  // --- What is used ---
  QFormLayout *form = new QFormLayout;

  dmcEditorCombo = new QComboBox(this);
  fill(dmcEditorCombo, settings.editors, settings.dmcEditor, false);
  form->addRow(tr("Editor for Digital Mars code:"), dmcEditorCombo);

  otherEditorCombo = new QComboBox(this);
  fill(otherEditorCombo, settings.editors, settings.otherEditor, true);
  form->addRow(tr("Editor for other code:"), otherEditorCombo);

  compilerCombo = new QComboBox(this);
  fill(compilerCombo, settings.compilers, settings.compiler, false);
  form->addRow(tr("Compiler for files with no mark:"), compilerCombo);

  timeoutSpin = new QSpinBox(this);
  timeoutSpin->setRange(5, kMaxTimeoutSecs);
  timeoutSpin->setSuffix(tr(" s"));
  timeoutSpin->setValue(settings.timeoutSecs);
  form->addRow(tr("Stop a compile after:"), timeoutSpin);

  layout->addLayout(form);

  checkBeforeRunBox = new QCheckBox(tr("Before Run Simulation, offer to "
                                       "compile DLLs older than their source"),
                                    this);
  checkBeforeRunBox->setChecked(settings.checkBeforeRun);
  layout->addWidget(checkBeforeRunBox);

  QLabel *note =
      new QLabel(tr("A source made by Create C++ Template names the compiler "
                    "its code is written for, "
                    "and is compiled with it. Code not written for Digital "
                    "Mars never opens in QSpice's "
                    "editor, whose Compile always runs Digital Mars."),
                 this);
  note->setWordWrap(true);
  layout->addWidget(note);

  // --- Formatting ---
  QGroupBox   *formatting = new QGroupBox(tr("Formatting"), this);
  QVBoxLayout *formatBox  = new QVBoxLayout(formatting);

  clangFormatBox = new QCheckBox(tr("Use .clang-format"), formatting);
  clangFormatBox->setChecked(settings.useClangFormat);
  formatBox->addWidget(clangFormatBox);

  QLabel *formatNote =
      new QLabel(tr("Formats code made by Create C++ Template, and has VS Code "
                    "format on save, in the "
                    "style of the nearest .clang-format at or above the "
                    "source's folder. A folder with "
                    "none is left as it is."),
                 formatting);
  formatNote->setWordWrap(true);
  formatBox->addWidget(formatNote);

  QString styleText = tr("(no saved schematic open)");
  if (!projectDir.isEmpty()) {
    const QString style = DllTools::styleFileFor(projectDir);
    styleText           = style.isEmpty() ? tr("none found") : style;
  }
  formatBox->addWidget(
      new QLabel(tr("Style file for the current project:"), formatting));
  QLabel *styleLabel =
      new QLabel(QStringLiteral("    ") + styleText, formatting);
  styleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  formatBox->addWidget(styleLabel);

  QHBoxLayout *applyRow = new QHBoxLayout;
  QPushButton *apply =
      new QPushButton(tr("Apply to Current Project"), formatting);
  apply->setEnabled(!projectDir.isEmpty());
  apply->setToolTip(
      tr("Set the current project's VS Code format on save to match the box"));
  applyRow->addWidget(apply);
  applyRow->addStretch(1);
  formatBox->addLayout(applyRow);

  if (!projectDir.isEmpty()) {
    QLabel *applyTo = new QLabel(
        QStringLiteral("    ") +
            QDir::toNativeSeparators(DllTools::vsCodeSettingsPath(projectDir)),
        formatting);
    applyTo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    formatBox->addWidget(applyTo);
  }
  layout->addWidget(formatting);

  // The box as it is now, before OK.
  connect(apply, &QPushButton::clicked, this, [this]() {
    const bool on = clangFormatBox->isChecked();
    QString    error;
    if (!DllTools::setFormatOnSave(chosen(), projectDir, on, error)) {
      QMessageBox::warning(this, windowTitle(), error);
      return;
    }
    QMessageBox::information(
        this, windowTitle(),
        (on ? tr("VS Code now formats on save in:\n\n%1")
            : tr("VS Code no longer formats on save in:\n\n%1"))
                .arg(QDir::toNativeSeparators(projectDir)) +
            tr("\n\nWhen VS Code is opened on that folder."));
  });

  // --- What was found ---
  QGroupBox   *found     = new QGroupBox(tr("Found"), this);
  QFormLayout *foundForm = new QFormLayout(found);
  foundForm->addRow(tr("QUX.exe:"),
                    pathLabel(sch::link::install::quxExePath(), found));
  foundForm->addRow(tr("Digital Mars:"), pathLabel(DllTools::dmcPath(), found));
  foundForm->addRow(tr("VS Code:"), pathLabel(DllTools::vscodePath(), found));
  foundForm->addRow(tr("Visual Studio:"),
                    pathLabel(DllTools::devenvPath(), found));
  foundForm->addRow(tr("Its 32-bit C++ tools:"),
                    pathLabel(DllTools::vcvars32Path(), found));

  // clang-format, with its version.
  const QString clangFormat = DllTools::clangFormatPath(settings);
  QLabel       *clangLabel  = pathLabel(clangFormat, found);
  if (!clangFormat.isEmpty()) {
    QProcess version;
    version.start(clangFormat, {QStringLiteral("--version")});
    if (version.waitForFinished(5000)) {
      static const QRegularExpression versionRe(
          QStringLiteral(R"(version\s+([0-9][0-9.]*))"));
      const QRegularExpressionMatch m = versionRe.match(
          QString::fromLocal8Bit(version.readAllStandardOutput()));
      if (m.hasMatch())
        clangLabel->setText(clangLabel->text() +
                            tr("  (version %1)").arg(m.captured(1)));
    }
  }
  foundForm->addRow(tr("clang-format:"), clangLabel);
  layout->addWidget(found);

  // --- Buttons ---
  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  layout->addWidget(buttons);

  setMinimumWidth(520);

  // Its full height from the start: sized by default, the dialog can come
  // out at its minimum, squeezing the wrapped labels to one line each.
  resize(sizeHint().expandedTo(QSize(520, 0)));
}

DllTools::Settings DllToolsDlg::chosen() const {
  DllTools::Settings result = settings;
  result.dmcEditor          = dmcEditorCombo->currentData().toString();
  result.otherEditor        = otherEditorCombo->currentData().toString();
  result.compiler           = compilerCombo->currentData().toString();
  result.checkBeforeRun     = checkBeforeRunBox->isChecked();
  result.timeoutSecs        = timeoutSpin->value();
  result.useClangFormat     = clangFormatBox->isChecked();
  return result;
}

void DllToolsDlg::fill(QComboBox *combo, const QList<DllTools::Setup> &setups,
                       const QString &current, bool noQSpice) {
  QStandardItemModel *model =
      qobject_cast<QStandardItemModel *>(combo->model());

  int currentIndex = -1;
  for (const DllTools::Setup &setup : setups) {
    if (noQSpice &&
        setup.name.compare(QString::fromLatin1(DllTools::kQSpiceEditor),
                           Qt::CaseInsensitive) == 0)
      continue;

    QString       error;
    QString       command;
    const bool    ok = DllTools::expand(setup.command, probe, command, error);
    const QString label = DllTools::editorLabel(setup.name);

    if (setup.name.compare(current, Qt::CaseInsensitive) == 0)
      currentIndex = combo->count();
    combo->addItem(ok ? label : tr("%1 (not found)").arg(label), setup.name);
    combo->setItemData(combo->count() - 1, setup.command, Qt::ToolTipRole);

    if (!ok && model != nullptr)
      model->item(combo->count() - 1)->setEnabled(false);
  }

  if (currentIndex < 0 && !current.isEmpty()) {
    currentIndex = combo->count();
    combo->addItem(tr("%1 (no setup)").arg(current), current);
  }

  combo->setCurrentIndex(std::max(currentIndex, 0));
}
