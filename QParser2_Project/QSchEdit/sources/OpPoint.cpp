#include "OpPoint.h"

#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QtEndian>

// Inside the block too: they bring in Qt headers of their own.
#include <SchStringDecode.h>

#include "StdValueDlg.h"

#include <cmath>
#include <cstring>
#include <functional>

namespace {

// Aliases naming aliases: deep enough for any real file, shallow enough
// that one naming itself fails rather than recursing forever.
constexpr int kMaxDepth = 8;

// A recursive-descent reader of an alias's formula:
//
//     expr    := term (('+' | '-') term)*
//     term    := factor (('*' | '/') factor)*
//     factor  := ('+' | '-') factor | '(' expr ')' | number | NAME '(' args ')'
//
// A NAME(args) is handed to `resolve` as written, "V(n01,0)".
class Formula {
public:
  using Resolve = std::function<bool(const QString     &name,
                                     const QStringList &args, double &value)>;

  Formula(const QString &text, Resolve resolve)
      : src(text), resolveFn(std::move(resolve)) {}

  bool evaluate(double &value) {
    if (!expr(value)) return false;
    skipSpace();
    return pos == src.size(); // nothing left over
  }

protected:
  void skipSpace() {
    while (pos < src.size() && src.at(pos).isSpace()) ++pos;
  }

  bool peek(QChar ch) {
    skipSpace();
    return pos < src.size() && src.at(pos) == ch;
  }

  bool expr(double &value) {
    if (!term(value)) return false;

    for (;;) {
      if (peek(QLatin1Char('+'))) {
        ++pos;
        double rhs = 0.0;
        if (!term(rhs)) return false;
        value += rhs;
        continue;
      }
      if (peek(QLatin1Char('-'))) {
        ++pos;
        double rhs = 0.0;
        if (!term(rhs)) return false;
        value -= rhs;
        continue;
      }
      return true;
    }
  }

  bool term(double &value) {
    if (!factor(value)) return false;

    for (;;) {
      if (peek(QLatin1Char('*'))) {
        ++pos;
        double rhs = 0.0;
        if (!factor(rhs)) return false;
        value *= rhs;
        continue;
      }
      if (peek(QLatin1Char('/'))) {
        ++pos;
        double rhs = 0.0;
        if (!factor(rhs) || rhs == 0.0) return false;
        value /= rhs;
        continue;
      }
      return true;
    }
  }

  bool factor(double &value) {
    skipSpace();
    if (pos >= src.size()) return false;

    const QChar ch = src.at(pos);

    if (ch == QLatin1Char('+') || ch == QLatin1Char('-')) {
      ++pos;
      if (!factor(value)) return false;
      if (ch == QLatin1Char('-')) value = -value;
      return true;
    }

    if (ch == QLatin1Char('(')) {
      ++pos;
      if (!expr(value)) return false;
      if (!peek(QLatin1Char(')'))) return false;
      ++pos;
      return true;
    }

    if (ch.isDigit() || ch == QLatin1Char('.')) return number(value);
    if (ch.isLetter() || ch == QLatin1Char('_')) return call(value);

    return false;
  }

  // Digits, an exponent, then letters: a scale factor and a unit --
  // "0.0001mho", "4.7k", "1e-3". The units QSpice writes are dropped
  // first, so the m of "mho" is not taken for milli.
  bool number(double &value) {
    const qsizetype start = pos;

    while (pos < src.size() &&
           (src.at(pos).isDigit() || src.at(pos) == QLatin1Char('.')))
      ++pos;

    if (pos < src.size() &&
        (src.at(pos) == QLatin1Char('e') || src.at(pos) == QLatin1Char('E'))) {
      qsizetype at = pos + 1;
      if (at < src.size() &&
          (src.at(at) == QLatin1Char('+') || src.at(at) == QLatin1Char('-')))
        ++at;
      if (at < src.size() && src.at(at).isDigit()) {
        pos = at;
        while (pos < src.size() && src.at(pos).isDigit()) ++pos;
      }
    }

    const QString digits = src.mid(start, pos - start);

    const qsizetype lettersAt = pos;
    while (pos < src.size() && src.at(pos).isLetter()) ++pos;
    QString letters = src.mid(lettersAt, pos - lettersAt);

    for (const char *unit : {"mho", "ohm"}) {
      if (letters.endsWith(QLatin1String(unit), Qt::CaseInsensitive)) {
        letters.chop(3);
        break;
      }
    }

    return StdValueDlg::parseValue(digits + letters, value);
  }

  // NAME(args), the args as written, split at top-level commas.
  bool call(double &value) {
    const qsizetype start = pos;
    while (pos < src.size() &&
           (src.at(pos).isLetterOrNumber() || src.at(pos) == QLatin1Char('_')))
      ++pos;
    const QString name = src.mid(start, pos - start);

    if (!peek(QLatin1Char('(')))
      return false; // a bare name: a parameter, not known here
    ++pos;

    QStringList args;
    QString     current;
    int         depth = 0;

    while (pos < src.size()) {
      const QChar ch = src.at(pos++);

      if (ch == QLatin1Char('(')) ++depth;

      if (ch == QLatin1Char(')')) {
        if (depth == 0) {
          args.append(current.trimmed());
          return resolveFn(name, args, value);
        }
        --depth;
      }

      if (ch == QLatin1Char(',') && depth == 0) {
        args.append(current.trimmed());
        current.clear();
        continue;
      }

      current += ch;
    }

    return false; // no closing parenthesis
  }

  QString   src;
  qsizetype pos = 0;
  Resolve   resolveFn;
};

QString unitFor(const QString &type) {
  if (type.compare(QStringLiteral("voltage"), Qt::CaseInsensitive) == 0)
    return QStringLiteral("V");
  if (type.compare(QStringLiteral("current"), Qt::CaseInsensitive) == 0)
    return QStringLiteral("A");
  return QString();
}

// An alias's unit, from its name: V(...) a voltage, I...(...) a current.
QString unitForName(const QString &name) {
  if (name.startsWith(QLatin1Char('V'), Qt::CaseInsensitive))
    return QStringLiteral("V");
  if (name.startsWith(QLatin1Char('I'), Qt::CaseInsensitive))
    return QStringLiteral("A");
  return QString();
}

} // namespace

QString OpPoint::key(const QString &name) {
  QString k = name.toLower();
  k.remove(QLatin1Char(' '));
  k.remove(QLatin1Char('\t'));
  return k;
}

bool OpPoint::load(const QString &path, QString &error) {
  values.clear();
  names.clear();
  units.clear();
  aliases.clear();

  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    error = file.errorString();
    return false;
  }

  const QByteArray bytes = file.readAll();
  file.close();

  // The header is text up to "Binary:" and its line end.
  const qsizetype marker = bytes.indexOf("Binary:");
  if (marker < 0) {
    error = QStringLiteral(
        "no \"Binary:\" section (an ASCII raw file is not read)");
    return false;
  }

  qsizetype dataAt = marker + 7;
  if (dataAt < bytes.size() && bytes.at(dataAt) == '\r') ++dataAt;
  if (dataAt < bytes.size() && bytes.at(dataAt) == '\n') ++dataAt;

  const QString     header = sch::core::decodeCp1252(bytes.left(marker));
  const QStringList lines  = header.split(QLatin1Char('\n'));

  int         count       = -1;
  bool        complexData = false;
  bool        inVariables = false;
  QStringList variables;
  QStringList types;

  for (const QString &raw : lines) {
    const QString line = QString(raw).remove(QLatin1Char('\r'));

    if (inVariables) {
      // "\t<index>\t<name>\t<type>"
      const QStringList parts =
          line.split(QLatin1Char('\t'), Qt::SkipEmptyParts);
      if (parts.size() >= 3) {
        variables.append(parts.at(1).trimmed());
        types.append(parts.at(2).trimmed());
      }
      continue;
    }

    if (line.startsWith(QStringLiteral("Variables:"))) {
      inVariables = true;
      continue;
    }

    if (line.startsWith(QStringLiteral("No. Variables:"))) {
      count = line.mid(14).trimmed().toInt();
      continue;
    }

    if (line.startsWith(QStringLiteral("Flags:"))) {
      complexData =
          line.contains(QStringLiteral("complex"), Qt::CaseInsensitive);
      continue;
    }

    // ".alias I(R1) (0.0001mho*V(n01,0))": the name, then the formula.
    if (line.startsWith(QStringLiteral(".alias"), Qt::CaseInsensitive)) {
      const QString   rest  = line.mid(6).trimmed();
      const qsizetype close = rest.indexOf(QLatin1Char(')'));
      if (close < 0) continue;

      const QString name    = rest.left(close + 1).trimmed();
      const QString formula = rest.mid(close + 1).trimmed();
      if (name.isEmpty() || formula.isEmpty()) continue;

      aliases.insert(key(name), formula);
      names.insert(key(name), name);
      units.insert(key(name), unitForName(name));
    }
  }

  if (count <= 0 || variables.size() != count) {
    error = QStringLiteral("the header lists %1 variable(s) of %2")
                .arg(variables.size())
                .arg(count);
    return false;
  }

  // The FIRST point only: the operating point has just one.
  const qsizetype stride = complexData ? 16 : 8;
  if (bytes.size() - dataAt < stride * count) {
    error = QStringLiteral("the data is shorter than one point");
    return false;
  }

  for (int i = 0; i < count; ++i) {
    const double value =
        qFromLittleEndian<double>(bytes.constData() + dataAt + stride * i);

    const QString k = key(variables.at(i));
    values.insert(k, value);
    names.insert(k, variables.at(i));
    units.insert(k, unitFor(types.at(i)));
    aliases.remove(k); // a stored value beats a formula of the same name
  }

  return true;
}

bool OpPoint::lookup(const QString &expression, double &value, QString &name,
                     QString &unit) const {
  const QString k = key(expression);
  if (!names.contains(k)) return false;

  name = names.value(k);
  unit = units.value(k);

  if (values.contains(k)) {
    value = values.value(k);
    return true;
  }

  return evaluate(aliases.value(k), value, 0);
}

bool OpPoint::evaluate(const QString &text, double &value, int depth) const {
  if (depth > kMaxDepth) return false;

  const Formula::Resolve resolve = [this, depth](const QString     &fn,
                                                 const QStringList &args,
                                                 double            &result) {
    // V(a,b): the difference -- QSpice writes "V(n01,0)".
    const bool isV = fn.compare(QStringLiteral("V"), Qt::CaseInsensitive) == 0;

    if (isV && args.size() == 2) {
      double a = 0.0;
      double b = 0.0;

      // A node's voltage; node 0 is ground.
      const std::function<bool(const QString &, double &)> node =
          [this, depth](const QString &n, double &v) {
            if (n.trimmed() == QLatin1String("0")) {
              v = 0.0;
              return true;
            }
            return evaluate(QStringLiteral("V(%1)").arg(n), v, depth + 1);
          };

      if (!node(args.at(0), a) || !node(args.at(1), b)) return false;
      result = a - b;
      return true;
    }

    if (isV && args.size() == 1 && args.at(0).trimmed() == QLatin1String("0")) {
      result = 0.0;
      return true;
    }

    const QString k =
        key(QStringLiteral("%1(%2)").arg(fn, args.join(QLatin1Char(','))));

    if (values.contains(k)) {
      result = values.value(k);
      return true;
    }

    if (aliases.contains(k))
      return evaluate(aliases.value(k), result, depth + 1);

    return false;
  };

  Formula formula(text, resolve);
  return formula.evaluate(value);
}

QString OpPoint::format(double value, const QString &unit) {
  if (value == 0.0 || !std::isfinite(value)) return QStringLiteral("0") + unit;

  struct Scale {
    int         exponent;
    const char *letter;
  };
  static const Scale kScales[] = {
      {12, "T"}, {9, "G"},         {6, "Meg"}, {3, "K"},   {0, ""},
      {-3, "m"}, {-6, "\xC2\xB5"}, {-9, "n"},  {-12, "p"}, {-15, "f"}};

  const double magnitude = std::fabs(value);

  // Below a femto, no letter helps: "1.11022e-33A".
  if (magnitude < 1e-15 * (1.0 - 5e-7))
    return QString::number(value, 'g', 6) + unit;

  int exponent = -15;
  for (const Scale &scale : kScales) {
    if (magnitude >= std::pow(10.0, scale.exponent) * (1.0 - 5e-7)) {
      exponent = scale.exponent;
      break;
    }
  }

  const char *letter = "f";
  for (const Scale &scale : kScales)
    if (scale.exponent == exponent) letter = scale.letter;

  const double mantissa = value / std::pow(10.0, exponent);
  return QString::number(mantissa, 'g', 6) + QString::fromUtf8(letter) + unit;
}

const OpPoint *OpPointCache::get(const QString &path) {
  if (path.isEmpty()) return nullptr;

  const QFileInfo info(path);
  if (!info.exists()) {
    loadedPath.clear();
    loadedOk = false;
    return nullptr;
  }

  const bool same = loadedPath == path && loadedTime == info.lastModified() &&
                    loadedSize == info.size();

  if (!same) {
    loadedPath = path;
    loadedTime = info.lastModified();
    loadedSize = info.size();

    QString error;
    loadedOk = data.load(path, error);
  }

  return loadedOk ? &data : nullptr;
}
