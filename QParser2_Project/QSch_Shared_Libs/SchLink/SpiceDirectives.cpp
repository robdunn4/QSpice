#include "SpiceDirectives.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>

namespace sch::link::directives {

namespace {

// `line` up to a ";" comment that is not inside double quotes.
QString withoutComment(const QString &line) {
  bool quoted = false;
  for (qsizetype i = 0; i < line.size(); ++i) {
    const QChar c = line.at(i);
    if (c == QLatin1Char('"')) quoted = !quoted;
    if (c == QLatin1Char(';') && !quoted) return line.left(i);
  }
  return line;
}

// `text` split at spaces, except inside double quotes.
QStringList words(const QString &text) {
  QStringList result;
  QString     word;
  bool        quoted = false;
  for (const QChar c : text) {
    if (c == QLatin1Char('"')) quoted = !quoted;
    if (c.isSpace() && !quoted) {
      if (!word.isEmpty()) result.append(word);
      word.clear();
      continue;
    }
    word.append(c);
  }
  if (!word.isEmpty()) result.append(word);
  return result;
}

} // namespace

QString keyword(const QString &statement) {
  static const QRegularExpression space(QStringLiteral("\\s"));
  const qsizetype                 end = statement.indexOf(space);
  return (end < 0 ? statement : statement.left(end)).toUpper();
}

namespace {

// A dot keyword: What the parser does with it, and its color in the
// netlist window.
struct KeywordInfo {
  KeywordKind kind  = KeywordKind::Other;
  LineColor   color = LineColor::Plain;
};

// The table, upper case.  The colors are QSpice's as seen in its netlist
// window (Robert, 2026-12-23); a keyword not listed is plain.  Aliases
// QSpice was not seen to color are not guessed at.
const QHash<QString, KeywordInfo> &keywordTable() {
  using K                                        = KeywordKind;
  using C                                        = LineColor;
  static const QHash<QString, KeywordInfo> table = {
      // Analyses and simulator options: Red.
      {QStringLiteral(".OP"), {K::Other, C::Analysis}},
      {QStringLiteral(".AC"), {K::Other, C::Analysis}},
      {QStringLiteral(".DC"), {K::Other, C::Analysis}},
      {QStringLiteral(".NOISE"), {K::Other, C::Analysis}},
      {QStringLiteral(".TRAN"), {K::Other, C::Analysis}},
      {QStringLiteral(".OPTION"), {K::Option, C::Analysis}},
      {QStringLiteral(".OPTIONS"), {K::Option, C::Analysis}},
      {QStringLiteral(".OPT"), {K::Option, C::Analysis}},
      {QStringLiteral(".OPTS"), {K::Option, C::Analysis}},
      // Other directives: Blue.
      {QStringLiteral(".LIBPATH"), {K::Other, C::Directive}},
      {QStringLiteral(".SUBCKT"), {K::Subckt, C::Directive}},
      {QStringLiteral(".ENDS"), {K::Ends, C::Directive}},
      {QStringLiteral(".END"), {K::Other, C::Directive}},
      {QStringLiteral(".FOUR"), {K::Other, C::Directive}},
      {QStringLiteral(".MEAS"), {K::Other, C::Directive}},
      {QStringLiteral(".STEP"), {K::Other, C::Directive}},
      {QStringLiteral(".PARAM"), {K::Other, C::Directive}},
      {QStringLiteral(".FUNC"), {K::Other, C::Directive}},
      {QStringLiteral(".INCLUDE"), {K::Other, C::Directive}},
      {QStringLiteral(".INC"), {K::Other, C::Directive}},
      {QStringLiteral(".LIB"), {K::Other, C::Directive}},
      {QStringLiteral(".IC"), {K::Other, C::Directive}},
      {QStringLiteral(".NODESET"), {K::Other, C::Directive}},
      {QStringLiteral(".SAVE"), {K::Other, C::Directive}},
      {QStringLiteral(".TEMP"), {K::Other, C::Directive}},
      {QStringLiteral(".GLOBAL"), {K::Other, C::Directive}},
      // Models: Navy.
      {QStringLiteral(".MODEL"), {K::Other, C::Model}},
  };
  return table;
}

} // namespace

KeywordKind keywordKind(const QString &word) {
  return keywordTable().value(word).kind;
}

LineColor lineColor(const QString &word) {
  return keywordTable().value(word).color;
}

QStringList topLevelStatements(const QString &netlist) {
  // Logical lines first: A "+" line continues the one before it.
  QStringList logical;
  QStringList lines = netlist.split(QLatin1Char('\n'));
  if (!lines.isEmpty()) lines.removeFirst(); // the title line

  for (const QString &raw : lines) {
    const QString line = withoutComment(raw).trimmed();
    if (line.isEmpty() || line.startsWith(QLatin1Char('*'))) continue;

    if (line.startsWith(QLatin1Char('+'))) {
      if (!logical.isEmpty())
        logical.last() += QLatin1Char(' ') + line.mid(1).trimmed();
      continue;
    }
    logical.append(line);
  }

  // Then only those outside every .subckt ... .ends block.  Blocks may
  // nest.
  QStringList result;
  int         depth = 0;
  for (const QString &statement : logical) {
    const KeywordKind kind = keywordKind(keyword(statement));
    if (kind == KeywordKind::Subckt) {
      ++depth;
      continue;
    }
    if (kind == KeywordKind::Ends) {
      if (depth > 0) --depth;
      continue;
    }
    if (depth == 0) result.append(statement);
  }
  return result;
}

QList<Option> options(const QStringList &statements) {
  // "NAME = VALUE" read as "NAME=VALUE".
  static const QRegularExpression equals(QStringLiteral("\\s*=\\s*"));

  QList<Option> result;
  for (const QString &statement : statements) {
    const QString word = keyword(statement);
    if (keywordKind(word) != KeywordKind::Option) continue;

    QString rest = statement.mid(word.size()).trimmed();
    rest.replace(equals, QStringLiteral("="));

    for (const QString &item : words(rest)) {
      const qsizetype at = item.indexOf(QLatin1Char('='));
      Option          option;
      option.name  = (at < 0 ? item : item.left(at)).toUpper();
      option.value = at < 0 ? QString() : item.mid(at + 1);
      if (!option.name.isEmpty()) result.append(option);
    }
  }
  return result;
}

std::optional<QString> lastValue(const QList<Option> &options,
                                 const QString       &name) {
  for (qsizetype i = options.size() - 1; i >= 0; --i)
    if (options.at(i).name == name) return options.at(i).value;
  return std::nullopt;
}

QList<Conflict> conflicts(const QList<Option> &options) {
  QList<Conflict>             result;
  QStringList                 names; // in first-appearance order
  QHash<QString, QStringList> values;
  for (const Option &option : options) {
    if (!values.contains(option.name)) names.append(option.name);
    values[option.name].append(option.value);
  }

  for (const QString &name : names) {
    const QStringList &given = values[name];
    for (const QString &value : given) {
      if (value.compare(given.first(), Qt::CaseInsensitive) == 0) continue;
      result.append(Conflict{name, given});
      break;
    }
  }
  return result;
}

QString conflictSummary() {
  return QCoreApplication::translate(
      "SpiceDirectives",
      "Multiple inconsistent .options are set. See Messages tab.");
}

QString conflictLine(const Conflict &conflict) {
  return QCoreApplication::translate("SpiceDirectives", "%1: %2.")
      .arg(conflict.name, conflict.values.join(QCoreApplication::translate(
                              "SpiceDirectives", ", then ")));
}

std::optional<bool> boolValue(const QString &text) {
  const QString word = text.trimmed().toLower();
  if (word == QLatin1String("true") || word == QLatin1String("1")) return true;
  if (word == QLatin1String("false") || word == QLatin1String("0"))
    return false;
  return std::nullopt;
}

} // namespace sch::link::directives
