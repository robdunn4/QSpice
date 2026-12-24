#include "ModelText.h"

#include <QFile>
#include <QList>
#include <QRegularExpression>
#include <QStringDecoder>

#include <SchStringDecode.h>

namespace {

constexpr char16_t kBom = 0xFEFF;

// Whether a line is a comment line: '*' as its first character that is
// not a space.
bool isCommentLine(const QString &line) {
  for (const QChar ch : line) {
    if (ch.isSpace()) continue;
    return ch == QLatin1Char('*');
  }
  return false;
}

// Where a line's inline comment starts, with the spaces before it, or
// the line's length if it has none.
qsizetype inlineCommentStart(const QString &line) {
  qsizetype end = line.size();

  const qsizetype semi = line.indexOf(QLatin1Char(';'));
  if (semi >= 0) end = semi;

  const qsizetype slashes = line.indexOf(QStringLiteral("//"));
  if (slashes >= 0 && slashes < end) end = slashes;

  while (end > 0 && line.at(end - 1).isSpace()) --end;
  return end;
}

// A line without its inline comment and the spaces before it.
QString withoutInlineComment(const QString &line) {
  return line.left(inlineCommentStart(line));
}

// A line's inline comment, ';' or '//' included, or empty.
QString inlineComment(const QString &line) {
  return line.mid(inlineCommentStart(line)).trimmed();
}

// The first word of a logical line, in lower case: ".model", ".subckt"
// and the like.
QString firstWord(const QString &line) {
  const QString trimmed = line.trimmed();
  qsizetype     end     = 0;
  while (end < trimmed.size() && !trimmed.at(end).isSpace()) ++end;
  return trimmed.left(end).toLower();
}

// The words of a line, split on spaces.
QStringList words(const QString &line) {
  static const QRegularExpression spaces(QStringLiteral("\\s+"));
  return line.split(spaces, Qt::SkipEmptyParts);
}

// The lines of `text`: No byte order mark, no CR, no trailing spaces.
QStringList rawLines(const QString &text) {
  QString all = text;
  if (!all.isEmpty() && all.front() == QChar(kBom)) all.remove(0, 1);
  all.remove(QLatin1Char('\r'));

  QStringList lines = all.split(QLatin1Char('\n'));
  for (QString &line : lines)
    while (!line.isEmpty() && line.back().isSpace()) line.chop(1);
  return lines;
}

// A statement: One logical line, and the lines of the text it came from.
struct Statement {
  QString text;  // Comments removed, continuation lines joined
  int     first; // Its first line in the text
  int     last;  // Its last line, continuation lines included
};

QList<Statement> statementsOf(const QStringList &lines) {
  QList<Statement> statements;
  for (int i = 0; i < lines.size(); ++i) {
    const QString &raw = lines.at(i);
    if (isCommentLine(raw)) continue;

    const QString line = withoutInlineComment(raw);
    if (line.trimmed().isEmpty()) continue;

    // A continuation: Joined to the statement before with one space.
    const QString trimmed = line.trimmed();
    if (trimmed.startsWith(QLatin1Char('+')) && !statements.isEmpty()) {
      const QString more = trimmed.mid(1).trimmed();
      if (!more.isEmpty()) statements.last().text += QLatin1Char(' ') + more;
      statements.last().last = i;
      continue;
    }
    statements.append({line, i, i});
  }
  return statements;
}

// Where the parameters start in a .subckt header, or -1: At "params:"
// (any case) if it is there.  Otherwise at the space before the name of
// the first "name=value" so the header keeps no trailing space and the
// parameter text keeps its leading one, as QSpice splits them.
qsizetype paramsStart(const QString &header) {
  static const QRegularExpression keyword(
      QStringLiteral("(?<!\\S)params:"),
      QRegularExpression::CaseInsensitiveOption);
  const QRegularExpressionMatch match = keyword.match(header);
  if (match.hasMatch()) return match.capturedStart();

  const qsizetype equals = header.indexOf(QLatin1Char('='));
  if (equals < 0) return -1;

  // Back over the spaces before '=', then over the name.
  qsizetype at = equals;
  while (at > 0 && header.at(at - 1).isSpace()) --at;
  while (at > 0 && !header.at(at - 1).isSpace()) --at;

  // And over the spaces before the name.
  while (at > 0 && header.at(at - 1).isSpace()) --at;
  return at;
}

// A .model statement read into `model`.
void readModel(const QString &line, ModelText::Model &model) {
  // ".model NAME TYPE(...)" or ".model NAME TYPE (...)": The type is the
  // letters after the name, up to a parenthesis or a space.
  const QString   rest = line.trimmed().mid(6).trimmed(); // after ".model"
  qsizetype       at   = 0;
  const qsizetype size = rest.size();
  while (at < size && !rest.at(at).isSpace()) ++at;
  model.name = rest.left(at);

  while (at < size && rest.at(at).isSpace()) ++at;
  const qsizetype typeStart = at;
  while (at < size && !rest.at(at).isSpace() && rest.at(at) != QLatin1Char('('))
    ++at;
  model.type = rest.mid(typeStart, at - typeStart).toUpper();

  static const QRegularExpression pchan(
      QStringLiteral("\\bpchan\\b"), QRegularExpression::CaseInsensitiveOption);
  model.pChannel = pchan.match(rest.mid(at)).hasMatch();
}

// A .subckt statement read into `subckt`; returns the header without its
// parameters.
QString readSubcktHeader(const QString &line, ModelText::Subckt &subckt) {
  QString         header = line;
  const qsizetype split  = paramsStart(line);
  if (split >= 0) {
    header        = line.left(split);
    subckt.params = line.mid(split);
  }

  const QStringList parts = words(header);
  if (parts.size() >= 2) subckt.name = parts.at(1);
  for (qsizetype i = 2; i < parts.size(); ++i) subckt.pins.append(parts.at(i));
  return header;
}

// The lines `first` to `last` of the text as written, for embedding with
// their comments.  The header statement (`header`, if not null) is
// replaced by `headerText`, its inline comments after it and its comment
// lines kept.  Runs of blank lines become one.  None are left at
// either end.
QStringList asWritten(const QStringList &lines, int first, int last,
                      const Statement *header, const QString &headerText) {
  QStringList out;
  for (int i = first; i <= last; ++i) {
    if (header != nullptr && i >= header->first && i <= header->last) {
      if (i > header->first) {
        if (isCommentLine(lines.at(i))) out.append(lines.at(i));
        continue;
      }

      // Its comments, from all its lines, after it.
      QStringList comments;
      for (int j = header->first; j <= header->last; ++j) {
        if (isCommentLine(lines.at(j))) continue;
        const QString comment = inlineComment(lines.at(j));
        if (!comment.isEmpty()) comments.append(comment);
      }

      QString line = headerText;
      while (!line.isEmpty() && line.back().isSpace()) line.chop(1);
      if (!comments.isEmpty())
        line += QLatin1Char(' ') + comments.join(QLatin1Char(' '));
      out.append(line);
      continue;
    }

    const QString &line = lines.at(i);
    if (line.trimmed().isEmpty() &&
        (out.isEmpty() || out.last().trimmed().isEmpty()))
      continue;
    out.append(line);
  }

  while (!out.isEmpty() && out.last().trimmed().isEmpty()) out.removeLast();
  return out;
}

// The line after the statement before statement `at`, or 0.
int startAfter(const QList<Statement> &statements, qsizetype at) {
  return (at > 0) ? statements.at(at - 1).last + 1 : 0;
}

} // namespace

namespace ModelText {

QString decode(const QByteArray &bytes) {
  QStringDecoder utf8(QStringDecoder::Utf8);
  QString        text = utf8(bytes);
  if (utf8.hasError()) text = sch::core::decodeCp1252(bytes);

  if (!text.isEmpty() && text.front() == QChar(kBom)) text.remove(0, 1);
  return text;
}

bool looksBinary(const QByteArray &head) { return head.contains('\0'); }

bool isModelFile(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return false;

  const QByteArray head = file.read(kFileHeadBytes);
  return !looksBinary(head) && isModelText(decode(head));
}

bool isModelText(const QString &text) {
  qsizetype at = 0;
  if (!text.isEmpty() && text.front() == QChar(kBom)) at = 1;

  while (at < text.size()) {
    qsizetype end = text.indexOf(QLatin1Char('\n'), at);
    if (end < 0) end = text.size();

    const QString line = text.mid(at, end - at).trimmed();
    at                 = end + 1;
    if (line.isEmpty() || isCommentLine(line)) continue;

    const QString word = firstWord(line);
    return word == QLatin1String(".model") || word == QLatin1String(".subckt");
  }
  return false;
}

QStringList logicalLines(const QString &text) {
  QStringList lines;
  for (const Statement &statement : statementsOf(rawLines(text)))
    lines.append(statement.text);
  return lines;
}

bool hasComments(const QString &text) {
  for (const QString &line : rawLines(text)) {
    if (isCommentLine(line)) return true;
    if (!inlineComment(line).isEmpty()) return true;
  }
  return false;
}

int fixLineBreakEscapes(QStringList &lines) {
  int changed = 0;
  for (QString &line : lines) {
    if (!line.contains(QStringLiteral("\\n"))) continue;
    line.replace(QStringLiteral("\\n"), QStringLiteral("/n"));
    ++changed;
  }
  return changed;
}

Contents read(const QString &text, bool keepComments) {
  Contents               contents;
  const QStringList      lines      = rawLines(text);
  const QList<Statement> statements = statementsOf(lines);
  const qsizetype        count      = statements.size();

  // The first .model and the first .subckt, and the .ends that closes it
  // (depth counted so a nested one does not end it).
  qsizetype modelAt  = -1;
  qsizetype subcktAt = -1;
  qsizetype endsAt   = -1;
  int       depth    = 0;
  for (qsizetype i = 0; i < count; ++i) {
    const QString word = firstWord(statements.at(i).text);

    if (word == QLatin1String(".model") && modelAt < 0) modelAt = i;

    if (word == QLatin1String(".subckt")) {
      if (subcktAt < 0) {
        subcktAt = i;
        depth    = 1;
        continue;
      }
      if (depth > 0) ++depth;
    }

    if (depth > 0 && word == QLatin1String(".ends") && --depth == 0) endsAt = i;
  }

  // The header as QSpice embeds it: Without its parameters.
  QString          headerText;
  const Statement *header = nullptr;
  if (subcktAt >= 0) {
    contents.hasSubckt = true;
    header             = &statements.at(subcktAt);
    headerText         = readSubcktHeader(header->text, contents.subckt);
  }
  if (modelAt >= 0) {
    contents.hasModel = true;
    readModel(statements.at(modelAt).text, contents.model);
  }

  // Unclosed: To the end.
  const qsizetype lastOfSubckt = (endsAt >= 0) ? endsAt : count - 1;

  if (!keepComments) {
    for (qsizetype i = 0; i < count; ++i) {
      const QString line = (i == subcktAt) ? headerText : statements.at(i).text;
      contents.lines.append(line);
      if (subcktAt >= 0 && i >= subcktAt && i <= lastOfSubckt)
        contents.subckt.lines.append(line);
    }
    if (modelAt >= 0) contents.model.lines = {statements.at(modelAt).text};
    return contents;
  }

  // As written: Each from the line after the statement before it so the
  // comments above it come too.
  contents.lines = asWritten(lines, 0, static_cast<int>(lines.size()) - 1,
                             header, headerText);
  if (subcktAt >= 0)
    contents.subckt.lines =
        asWritten(lines, startAfter(statements, subcktAt),
                  statements.at(lastOfSubckt).last, header, headerText);
  if (modelAt >= 0)
    contents.model.lines =
        asWritten(lines, startAfter(statements, modelAt),
                  statements.at(modelAt).last, nullptr, QString());

  // A leading blank line, if a comment block began with one.
  for (QStringList *list :
       {&contents.lines, &contents.subckt.lines, &contents.model.lines})
    while (!list->isEmpty() && list->first().trimmed().isEmpty())
      list->removeFirst();
  return contents;
}

} // namespace ModelText
