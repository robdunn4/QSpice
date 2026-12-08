#include "FontSizeMenu.h"

#include <QAction>
#include <QActionGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QMenu>
#include <QObject>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "DlgHelp.h"

namespace {

constexpr double kMinSize = 0.5;
constexpr double kMaxSize = 5.0;

long long milli(double size) { return std::llround(size * 1000.0); }

// A spin box whose arrows move to the next or previous size in a list,
// from whatever value is in the box, and stop at the list's ends.
class SizeSpin : public QDoubleSpinBox {
public:
  SizeSpin(const QList<double> &sizeSteps, QWidget *parent)
      : QDoubleSpinBox(parent), steps(sizeSteps) {}

  void stepBy(int count) override {
    double stepped = value();

    for (; count > 0; --count) {
      const double next = above(stepped);
      if (next < 0.0) break;
      stepped = next;
    }

    for (; count < 0; ++count) {
      const double prior = below(stepped);
      if (prior < 0.0) break;
      stepped = prior;
    }

    setValue(stepped);
    selectAll();
  }

protected:
  QList<double> steps;

  // The first list size above `from`; negative if none.
  double above(double from) const {
    for (const double step : steps)
      if (milli(step) > milli(from)) return step;
    return -1.0;
  }

  // The last list size below `from`; negative if none.
  double below(double from) const {
    for (int i = static_cast<int>(steps.size()) - 1; i >= 0; --i)
      if (milli(steps[i]) < milli(from)) return steps[i];
    return -1.0;
  }

  StepEnabled stepEnabled() const override {
    StepEnabled flags = StepNone;
    if (above(value()) > 0.0) flags |= StepUpEnabled;
    if (below(value()) > 0.0) flags |= StepDownEnabled;
    return flags;
  }
};

} // namespace

const QList<double> &FontSizeMenu::sizes(List kind) {
  // As QSpice's menus show them, not computed: the Label list looks like
  // powers of 1.08, but the menu's own figures are what count.
  static const QList<double> kLabel = {0.500, 0.540, 0.583, 0.630, 0.681,
                                       0.735, 0.794, 0.857, 0.926, 1.000,
                                       1.080, 1.166, 1.260, 1.360};

  static const QList<double> kText = {0.65, 0.80, 1.00, 1.25, 1.60,
                                      2.00, 2.50, 3.00, 4.00, 5.00};

  // Both, in order, for Custom's arrows on a mixed group.
  static const QList<double> kBoth = [] {
    QList<double> both = kLabel;
    for (const double size : kText) {
      bool known = false;
      for (const double have : both)
        if (sameSize(have, size)) known = true;
      if (!known) both.append(size);
    }
    std::sort(both.begin(), both.end());
    return both;
  }();

  if (kind == List::Label) return kLabel;
  if (kind == List::Text) return kText;
  return kBoth;
}

bool FontSizeMenu::sameSize(double a, double b) { return milli(a) == milli(b); }

FontSizeMenu::FontSizeMenu(QMenu *menu, List kind, double size,
                           double startSize)
    : list(kind), current(size), start((size > 0.0) ? size : startSize) {
  if (menu == nullptr) return;

  // A group whose sizes differ has no current size to show: nothing is
  // checked, nothing disabled, Custom is plain.
  const bool varies = (current <= 0.0);

  bool listed = varies;
  for (const double entry : sizes(list))
    if (sameSize(entry, current)) listed = true;

  QActionGroup *group = new QActionGroup(menu);
  group->setExclusive(true);

  // Always enabled: it opens the dialog rather than re-applying a size.
  customAct = menu->addAction(
      listed ? QObject::tr("&Custom...")
             : QObject::tr("&Custom (%1)...").arg(current, 0, 'f', 3));
  customAct->setCheckable(true);
  customAct->setChecked(!listed);
  group->addAction(customAct);

  // A mixed group gets Custom alone -- see List::Mixed.
  if (list == List::Mixed) return;

  menu->addSeparator();

  for (const double entry : sizes(list)) {
    QAction *act = menu->addAction(QStringLiteral("%1").arg(entry, 0, 'f', 3));
    const bool isCurrent = sameSize(entry, current);
    act->setCheckable(true);
    act->setChecked(isCurrent);
    act->setEnabled(!isCurrent);
    act->setData(entry);
    group->addAction(act);
    sizeActs.append(act);
  }
}

bool FontSizeMenu::owns(const QAction *act) const {
  if (act == nullptr) return false;
  if (act == customAct) return true;

  for (const QAction *entry : sizeActs)
    if (entry == act) return true;
  return false;
}

bool FontSizeMenu::chosenSize(const QAction *act, QWidget *parent,
                              double &size) const {
  if (!owns(act)) return false;

  if (act == customAct) {
    if (!askSize(parent, list, start, size)) return false;
    return current <= 0.0 || !sameSize(size, current);
  }

  size = act->data().toDouble();
  return current <= 0.0 || !sameSize(size, current);
}

bool FontSizeMenu::askSize(QWidget *parent, List kind, double size,
                           double &result) {
  QDialog dlg(parent);
  dlg.setWindowTitle(QObject::tr("Font Size"));

  SizeSpin *spin = new SizeSpin(sizes(kind), &dlg);
  spin->setDecimals(3);

  // A size outside the usual range, as a file may carry, widens it
  // rather than being pulled into it.
  spin->setRange(std::min(kMinSize, size), std::max(kMaxSize, size));
  spin->setValue(size);
  spin->setAccelerated(false);

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  dlghelp::addHelp(&dlg, buttons, QStringLiteral("font.size"));
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg,
                   &QDialog::reject);

  QVBoxLayout *layout = new QVBoxLayout(&dlg);
  layout->addWidget(spin);
  layout->addWidget(buttons);

  spin->setFocus();
  spin->selectAll();

  if (dlg.exec() != QDialog::Accepted) return false;

  result = spin->value();
  return true;
}
