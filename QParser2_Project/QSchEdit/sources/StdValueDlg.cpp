#include "StdValueDlg.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFont>
#include <QFontMetrics>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QRegularExpression>
#include <QUndoStack>
#include <QVBoxLayout>

// Inside the block too: these pull in Qt headers of their own (SchItemBase
// brings QGraphicsItem), which would otherwise be first included after
// the pop and warn.
#include <ItemText.h>
#include <ItemType.h>
#include <ItemTypes.h>
#include <ProgAttr.h>
#include <SchItemBase.h>
#include <SchStringDecode.h>

#include "DlgHelp.h"
#include "SetSymFieldCmd.h"

#include <cmath>
#include <iterator>

#ifdef Q_OS_WIN
// Before windows.h, always: it defines min and max as macros otherwise.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

// The preferred numbers, as two- or three-digit mantissas (IEC 60063).
const int kE12[] = {10, 12, 15, 18, 22, 27, 33, 39, 47, 56, 68, 82};

const int kE24[] = {10, 11, 12, 13, 15, 16, 18, 20, 22, 24, 27, 30,
                    33, 36, 39, 43, 47, 51, 56, 62, 68, 75, 82, 91};

const int kE96[] = {100, 102, 105, 107, 110, 113, 115, 118, 121, 124, 127, 130,
                    133, 137, 140, 143, 147, 150, 154, 158, 162, 165, 169, 174,
                    178, 182, 187, 191, 196, 200, 205, 210, 215, 221, 226, 232,
                    237, 243, 249, 255, 261, 267, 274, 280, 287, 294, 301, 309,
                    316, 324, 332, 340, 348, 357, 365, 374, 383, 392, 402, 412,
                    422, 432, 442, 453, 464, 475, 487, 499, 511, 523, 536, 549,
                    562, 576, 590, 604, 619, 634, 649, 665, 681, 698, 715, 732,
                    750, 768, 787, 806, 825, 845, 866, 887, 909, 931, 953, 976};

// One unit prefix: its power of ten and how QSpice writes it. "M" is
// MILLI to SPICE, so mega is "Meg".
struct Prefix {
  int     power;
  QString suffix;
};

// The range offered for each kind -- the decade of its first value and
// the decade AFTER its last, in powers of ten of the base unit -- and
// the prefixes it is written with.
struct Range {
  int           firstDecade;
  int           endDecade;
  QList<Prefix> prefixes;
};

Range rangeFor(StdValueDlg::Kind kind) {
  switch (kind) {
  case StdValueDlg::Kind::Resistor:
    // 1 ohm to 10 Meg.
    return {
        0,
        7,
        {{0, QString()}, {3, QStringLiteral("K")}, {6, QStringLiteral("Meg")}}};

  case StdValueDlg::Kind::Capacitor:
    // 1p to 10m (10,000µ).
    return {-12,
            -2,
            {{-12, QStringLiteral("p")},
             {-9, QStringLiteral("n")},
             {-6, QStringLiteral("µ")},
             {-3, QStringLiteral("m")}}};

  case StdValueDlg::Kind::Inductor:
    // 1n to 1 (henry).
    return {-9,
            0,
            {{-9, QStringLiteral("n")},
             {-6, QStringLiteral("µ")},
             {-3, QStringLiteral("m")},
             {0, QString()}}};
  }

  return {0, 1, {{0, QString()}}};
}

// mantissa x 10^power, written with the largest prefix that keeps the
// number at 1 or more: "1.02K", "47µ", "100p". Done on the DIGITS,
// never through floating point, so no 4.7000000001 can appear.
QString formatValue(int mantissa, int power, const QList<Prefix> &prefixes) {
  const QString digits = QString::number(mantissa);

  // The value's decade: the power of ten of its leading digit.
  const int decade = power + static_cast<int>(digits.size()) - 1;

  Prefix prefix = prefixes.first();
  for (const Prefix &candidate : prefixes)
    if (candidate.power <= decade) prefix = candidate;

  // digits x 10^(power - prefix.power), as a decimal string.
  const int shift = power - prefix.power;

  QString number;
  if (shift >= 0) {
    number = digits + QString(shift, QLatin1Char('0'));
  } else {
    QString padded = digits;
    while (padded.size() <= -shift) padded.prepend(QLatin1Char('0'));

    const qsizetype point = padded.size() + shift;
    number = padded.left(point) + QLatin1Char('.') + padded.mid(point);

    while (number.endsWith(QLatin1Char('0'))) number.chop(1);
    if (number.endsWith(QLatin1Char('.'))) number.chop(1);
  }

  return number + prefix.suffix;
}

// Remembered for the session, per kind, so the series last chosen comes
// back; 0 means "not chosen yet", the first offered.
int lastSeries[3] = {0, 0, 0};

int &lastSeriesFor(StdValueDlg::Kind kind) {
  return lastSeries[static_cast<int>(kind)];
}

} // namespace

bool StdValueDlg::kindOf(const NodePtr &compNode, Kind &kind) {
  if (compNode == nullptr || compNode->getEnumID() != QPI::COMP) return false;

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return false;

  const NodePtr typeNode = symNode->findFirstOf(QPI::TYPE);
  if (typeNode == nullptr) return false;

  const ItemTypePtr type = std::static_pointer_cast<ItemType>(typeNode->item());
  if (type == nullptr) return false;

  // Exactly the SPICE letter: "R" is a resistor, "RX" is not anything.
  const QString letter =
      sch::core::decodeQSpiceString(type->text.getValue()).trimmed();

  if (letter.compare(QStringLiteral("R"), Qt::CaseInsensitive) == 0) {
    kind = Kind::Resistor;
    return true;
  }
  if (letter.compare(QStringLiteral("C"), Qt::CaseInsensitive) == 0) {
    kind = Kind::Capacitor;
    return true;
  }
  if (letter.compare(QStringLiteral("L"), Qt::CaseInsensitive) == 0) {
    kind = Kind::Inductor;
    return true;
  }

  return false;
}

NodePtr StdValueDlg::valueNode(const NodePtr &compNode) {
  if (compNode == nullptr) return nullptr;

  const NodePtr symNode = compNode->findFirstOf(QPI::SYM);
  if (symNode == nullptr) return nullptr;

  // Positional, as every attribute is: record 0 is the designator,
  // record 1 the value.
  int textIndex = 0;
  for (const NodePtr &child : symNode->children()) {
    if (child->getEnumID() != QPI::TEXT) continue;
    if (textIndex++ == 1) return child;
  }

  return nullptr;
}

bool StdValueDlg::editValue(QWidget *parent, QUndoStack *stack,
                            sch::render::SchItemBase *comp) {
  if (stack == nullptr || comp == nullptr) return false;

  Kind kind = Kind::Resistor;
  if (!kindOf(comp->node(), kind)) return false;

  const NodePtr node = valueNode(comp->node());
  if (node == nullptr) return false;

  const ItemTextPtr text = std::static_pointer_cast<ItemText>(node->item());
  if (text == nullptr) return false;

  // A Programmable Attribute ("Value=<10k>Resistor Value") opens the
  // dialog at its VALUE alone.
  const QString content = sch::core::decodeQSpiceString(text->text.getValue());
  const sch::progattr::ProgAttr attr = sch::progattr::parse(content);
  const QString current = attr.isProgrammable() ? attr.value : content;

  StdValueDlg dlg(kind, current, parent);
  if (dlg.exec() != QDialog::Accepted) return false;

  const QString chosen = dlg.value();
  if (chosen.isEmpty() || chosen == content) return false;

  // The pick REPLACES the attribute, Programmable or not -- as QSpice
  // does: a Programmable Attribute becomes the plain value chosen. Only
  // what the dialog opens with is the attribute's value alone.
  const QString after = chosen;

  stack->push(new SetSymFieldCmd(node, SetSymFieldCmd::Field::TextContent,
                                 content, after, comp));
  return true;
}

QStringList StdValueDlg::seriesValues(Kind kind, int series) {
  QList<int> mantissas;
  if (series == 96) mantissas = QList<int>(std::begin(kE96), std::end(kE96));
  else if (series == 24)
    mantissas = QList<int>(std::begin(kE24), std::end(kE24));
  else mantissas = QList<int>(std::begin(kE12), std::end(kE12));

  const Range range = rangeFor(kind);

  // A mantissa of n digits stands for n-1 places after the first, so
  // its decade's first value, 10 or 100, is 10^decade.
  const int places = (series == 96) ? 2 : 1;

  QStringList values;
  for (int decade = range.firstDecade; decade < range.endDecade; ++decade)
    for (const int mantissa : mantissas)
      values.append(formatValue(mantissa, decade - places, range.prefixes));

  // The top of the range, closing the last decade.
  values.append(formatValue(1, range.endDecade, range.prefixes));
  return values;
}

bool StdValueDlg::parseValue(const QString &text, double &value) {
  // A number: digits with an optional point, and an optional exponent.
  static const QRegularExpression numberRe(
      QStringLiteral(R"(^([+-]?(?:\d+(?:\.\d*)?|\.\d+))([eE][+-]?\d+)?)"));

  const QString trimmed = text.trimmed();

  const QRegularExpressionMatch match = numberRe.match(trimmed);
  if (!match.hasMatch()) return false;

  QString    number   = match.captured(1);
  const bool exponent = match.hasCaptured(2) && !match.captured(2).isEmpty();
  QString    rest     = trimmed.mid(match.capturedLength(0));

  if (exponent) number += match.captured(2);

  // The SPICE scale factor, if any, ignoring case: "Meg" before "m",
  // which is MILLI, not mega.
  struct Scale {
    const char *prefix;
    double      factor;
  };
  static const Scale kScales[] = {
      {"meg", 1e6}, {"mil", 25.4e-6}, {"t", 1e12}, {"g", 1e9},   {"k", 1e3},
      {"m", 1e-3},  {"u", 1e-6},      {"n", 1e-9}, {"p", 1e-12}, {"f", 1e-15},
  };

  double factor = 1.0;
  bool   scaled = false;

  const QString lower = rest.toLower();
  for (const Scale &scale : kScales) {
    const QString prefix = QString::fromLatin1(scale.prefix);
    if (!lower.startsWith(prefix)) continue;

    factor = scale.factor;
    rest   = rest.mid(prefix.size());
    scaled = true;
    break;
  }

  // Micro as the sign itself: the micro sign or Greek mu.
  if (!scaled && !rest.isEmpty() &&
      (rest.front() == QChar(0x00B5) || rest.front() == QChar(0x03BC))) {
    factor = 1e-6;
    rest   = rest.mid(1);
    scaled = true;
  }

  // "4k7": digits after the scale factor are the fraction, for a whole
  // number written without a point or an exponent.
  if (scaled && !exponent && !number.contains(QLatin1Char('.'))) {
    qsizetype digits = 0;
    while (digits < rest.size() && rest.at(digits).isDigit()) ++digits;

    if (digits > 0) {
      number += QLatin1Char('.') + rest.left(digits);
      rest = rest.mid(digits);
    }
  }

  // Anything left must be a unit -- letters only ("F", "Ohm", "Ω").
  // Anything else -- an expression, a parameter in braces -- is not a
  // plain value.
  for (const QChar ch : rest)
    if (!ch.isLetter()) return false;

  bool         ok    = false;
  const double plain = number.toDouble(&ok);
  if (!ok) return false;

  value = plain * factor;
  return true;
}

int StdValueDlg::closestIndex(const QStringList &values, double target) {
  if (target <= 0.0) return -1;

  // Closest by RATIO, as the series are spaced: 4.6K is nearer 4.7K than
  // 4.3K, and 1.05p as near 1p as 1.05Meg is to 1Meg.
  int    best     = -1;
  double bestDist = 0.0;

  for (int i = 0; i < values.size(); ++i) {
    double candidate = 0.0;
    if (!parseValue(values.at(i), candidate) || candidate <= 0.0) continue;

    const double dist = std::abs(std::log(candidate / target));
    if (best >= 0 && dist >= bestDist) continue;

    best     = i;
    bestDist = dist;
  }

  return best;
}

StdValueDlg::StdValueDlg(Kind kind_, const QString &current_, QWidget *parent)
    : QDialog(parent), kind(kind_), current(current_.trimmed()) {
  buildUi();
}

void StdValueDlg::buildUi() {
  switch (kind) {
  case Kind::Resistor:
    setWindowTitle(tr("Standard Resistor Values"));
    break;
  case Kind::Capacitor:
    setWindowTitle(tr("Standard Capacitor Values"));
    break;
  case Kind::Inductor:
    setWindowTitle(tr("Inductor Selection Guide"));
    break;
  }

  setWindowFlag(Qt::WindowContextHelpButtonHint, false);

  QVBoxLayout *layout = new QVBoxLayout(this);

  // The value as it is now -- what Cancel keeps.
  QLabel *currentLabel = new QLabel(this);
  currentLabel->setTextFormat(Qt::PlainText);
  currentLabel->setText(
      tr("Current value:  %1").arg(current.isEmpty() ? tr("(none)") : current));
  currentLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(currentLabel);

  valueCombo = new QComboBox(this);
  valueCombo->setEditable(true);
  valueCombo->setInsertPolicy(QComboBox::NoInsert);
  valueCombo->setMaxVisibleItems(16);
  valueCombo->setMinimumContentsLength(10);

  // The field takes the dialog's width, so widening the dialog widens it.
  valueCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  layout->addWidget(valueCombo);

  QVBoxLayout *radios = new QVBoxLayout();
  radios->setContentsMargins(24, 4, 24, 4);

  if (kind == Kind::Resistor) {
    e96Radio = new QRadioButton(tr("1% Values (E96)"), this);
    radios->addWidget(e96Radio);
  }
  e24Radio = new QRadioButton(tr("5% Values (E24)"), this);
  e12Radio = new QRadioButton(tr("10% Values (E12)"), this);
  radios->addWidget(e24Radio);
  radios->addWidget(e12Radio);
  layout->addLayout(radios);
  layout->addStretch(); // extra height goes here, above the buttons

  QDialogButtonBox *buttons = new QDialogButtonBox(
      QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  dlghelp::addHelp(this, buttons, QStringLiteral("std.values"));
  layout->addWidget(buttons);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  // The series last chosen for this kind, or the first offered.
  const int remembered = lastSeriesFor(kind);
  if (remembered == 12) e12Radio->setChecked(true);
  else if (remembered == 24 || e96Radio == nullptr) e24Radio->setChecked(true);
  else e96Radio->setChecked(true);

  // The series' value closest to the current one, selected so typing
  // replaces it. A value that cannot be read as a number -- "<val>", an
  // expression -- is shown as it is instead.
  fillList(current);
  valueCombo->lineEdit()->selectAll();
  valueCombo->setFocus();

  for (QRadioButton *radio : {e96Radio, e24Radio, e12Radio}) {
    if (radio == nullptr) continue;
    connect(radio, &QRadioButton::toggled, this, [this](bool on) {
      if (!on) return;
      lastSeriesFor(kind) = series();

      // Closest to the CURRENT value, so switching back and forth does
      // not drift (4.64K -> 4.7K -> 4.75K). Unless the user has picked
      // or typed a value since: then closest to that.
      double        dummy = 0.0;
      const QString shown = valueCombo->currentText().trimmed();
      fillList((userChose && parseValue(shown, dummy)) ? shown : current);
    });
  }

  // Picked from the list, or typed: what the next series change follows.
  connect(valueCombo, &QComboBox::activated, this,
          [this](int) { userChose = true; });
  connect(valueCombo->lineEdit(), &QLineEdit::textEdited, this,
          [this](const QString &) { userChose = true; });

  // Resizable, but never narrower than its contents or its TITLE -- the
  // titles are longer than the contents are wide, and Windows cuts a
  // title short with "..." rather than widening the window for it.
  const QSize hint = sizeHint();
  setMinimumSize(qMax(hint.width(), titleWidth()), hint.height());
  resize(minimumSize());
}

void StdValueDlg::fillList(const QString &nearText) {
  const QStringList values = seriesValues(kind, series());

  valueCombo->blockSignals(true);
  valueCombo->clear();
  valueCombo->addItems(values);

  double    target = 0.0;
  const int index =
      parseValue(nearText, target) ? closestIndex(values, target) : -1;

  if (index >= 0) {
    valueCombo->setCurrentIndex(index);
  } else {
    valueCombo->setCurrentIndex(-1);
    valueCombo->setEditText(nearText);
  }

  valueCombo->blockSignals(false);
  userChose = false;
}

int StdValueDlg::titleWidth() const {
  // The caption font. Windows' own when it can be had; otherwise the
  // dialog's font, which is the same family and size on Windows 10 and
  // 11 (Segoe UI 9 pt) anyway.
  QFont captionFont = font();

#ifdef Q_OS_WIN
  NONCLIENTMETRICSW ncm = {};
  ncm.cbSize            = sizeof(ncm);
  if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0)) {
    captionFont.setFamily(
        QString::fromWCharArray(ncm.lfCaptionFont.lfFaceName));

    // lfHeight is in pixels at the SYSTEM dpi, negative for a character
    // height; as points it is the same at any scale.
    const HDC screen = GetDC(nullptr);
    const int dpi    = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(nullptr, screen);

    const LONG height = ncm.lfCaptionFont.lfHeight;
    if (height != 0 && dpi > 0)
      captionFont.setPointSizeF(72.0 * std::abs(static_cast<double>(height)) /
                                dpi);
  }
#endif

  const QFontMetrics metrics(captionFont);

  // Beside the text: the window icon and its margin on the left, the
  // close button and a margin on the right -- about 32 and 46 pixels
  // at 100% on Windows 11, plus room to spare. Logical pixels, so they
  // scale with the display as the text does.
  constexpr int kCaptionExtras = 32 + 46 + 40;

  return metrics.horizontalAdvance(windowTitle()) + kCaptionExtras;
}

int StdValueDlg::series() const {
  if (e96Radio != nullptr && e96Radio->isChecked()) return 96;
  if (e12Radio != nullptr && e12Radio->isChecked()) return 12;
  return 24;
}

QString StdValueDlg::value() const {
  return valueCombo->currentText().trimmed();
}
