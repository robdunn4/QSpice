#include "CodeGenDlg.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <algorithm>

#include "DlgHelp.h"

using sch::codegen::Option;
using sch::codegen::Template;

CodeGenDlg::CodeGenDlg(const QString         &caption,
                       const QList<Template> &templateList, int initial,
                       const sch::codegen::Context &labelValues,
                       const DllTools::Settings    &toolSettings,
                       const DllTools::Files &files, QWidget *parent)
    : QDialog(parent), templates(templateList), labels(labelValues),
      settings(toolSettings) {
  for (const DllTools::Setup &setup : settings.editors)
    if (DllTools::available(settings, setup.name, files))
      found.append(setup.name);

  setWindowTitle(caption);
  setWindowFlag(Qt::WindowContextHelpButtonHint, false);
  setSizeGripEnabled(true);

  QVBoxLayout *layout = new QVBoxLayout(this);

  if (templates.size() > 1) {
    QFormLayout *form = new QFormLayout;
    templateCombo     = new QComboBox(this);
    for (const Template &tmpl : templates) templateCombo->addItem(tmpl.title());
    form->addRow(tr("Template:"), templateCombo);
    layout->addLayout(form);
  }

  optionsLayout = new QVBoxLayout;
  layout->addLayout(optionsLayout);
  layout->addStretch(1);

  QFormLayout *openForm = new QFormLayout;
  editorCombo           = new QComboBox(this);
  openForm->addRow(tr("Open in:"), editorCombo);
  layout->addLayout(openForm);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("codegen"));
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  layout->addWidget(buttons);

  current = std::clamp(initial, 0,
                       std::max(0, static_cast<int>(templates.size()) - 1));

  if (templateCombo != nullptr) {
    templateCombo->setCurrentIndex(current);
    connect(templateCombo, &QComboBox::currentIndexChanged, this,
            [this](int index) { showOptions(index); });
  }

  showOptions(current);

  // Never narrower than its title -- the frame's own buttons and icon
  // take about 150 pixels more.
  setMinimumWidth(fontMetrics().horizontalAdvance(caption) + 150);
}

int CodeGenDlg::chosen() const { return current; }

QString CodeGenDlg::openIn() const {
  return editorCombo->currentData().toString();
}

void CodeGenDlg::fillEditors(int index) {
  editorCombo->clear();
  if (index < 0 || index >= templates.size()) return;

  const QString compiler = templates.at(index).compiler();
  const QString preset   = DllTools::editorFor(settings, compiler);

  int presetIndex  = -1;
  int firstAllowed = -1;
  for (const QString &editor : found) {
    if (editor.compare(preset, Qt::CaseInsensitive) == 0)
      presetIndex = editorCombo->count();
    if (firstAllowed < 0 && DllTools::canOpen(editor, compiler))
      firstAllowed = editorCombo->count();

    // QSpice's editor is offered for any code, but for code it cannot
    // build, says so: its Compile always runs Digital Mars.
    QString label = DllTools::editorLabel(editor);
    if (!DllTools::canOpen(editor, compiler))
      label = tr("%1 (its Compile uses Digital Mars)").arg(label);
    editorCombo->addItem(label, editor);
  }
  editorCombo->addItem(tr("Don't Open"), QString());

  // The preset when found, else the first allowed, else Don't Open.
  if (presetIndex < 0) presetIndex = firstAllowed;
  if (presetIndex < 0) presetIndex = editorCombo->count() - 1;
  editorCombo->setCurrentIndex(presetIndex);
}

QSet<QString> CodeGenDlg::optionsOn() const {
  QSet<QString> on;
  if (current < 0 || current >= templates.size()) return on;

  const QList<Option> &options = templates.at(current).options();
  for (int i = 0; i < boxes.size() && i < options.size(); ++i)
    if (boxes.at(i)->isChecked()) on.insert(options.at(i).id);
  return on;
}

void CodeGenDlg::showOptions(int index) {
  for (QCheckBox *box : boxes) {
    optionsLayout->removeWidget(box);
    delete box;
  }
  boxes.clear();

  current = index;
  if (index < 0 || index >= templates.size()) return;

  for (const Option &option : templates.at(index).options()) {
    // '&' is a shortcut marker in a check box's text.
    QString text = Template::substitute(option.label, labels);
    text.replace(QLatin1Char('&'), QStringLiteral("&&"));

    // QSpice's layout: the label, then the box at the right.
    QCheckBox *box = new QCheckBox(text, this);
    box->setLayoutDirection(Qt::RightToLeft);
    box->setChecked(option.defaultOn);
    connect(box, &QCheckBox::toggled, this, [this]() { updtEnabled(); });

    optionsLayout->addWidget(box);
    // Now: a layout shows a box added to a visible dialog only later,
    // after adjustSize() has sized the dialog without it.
    box->show();
    boxes.append(box);
  }

  updtEnabled();
  fillEditors(index);
  adjustSize();
}

void CodeGenDlg::updtEnabled() {
  if (current < 0 || current >= templates.size()) return;

  const QList<Option> &options = templates.at(current).options();

  sch::codegen::Context ticked;
  ticked.on = optionsOn();

  for (int i = 0; i < boxes.size() && i < options.size(); ++i) {
    const QString &needs = options.at(i).needs;
    boxes.at(i)->setEnabled(needs.isEmpty() || ticked.isOn(needs, options));
  }
}
