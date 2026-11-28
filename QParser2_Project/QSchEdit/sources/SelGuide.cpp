#include "SelGuide.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QUrl>

// Inside the block too: they bring in Qt headers of their own.
#include <SchStringDecode.h>

#include "SchLibFileDlg.h"
#include "StdValueDlg.h"

namespace SelGuide {

namespace {

// QUX.exe's folder, where a library named without a path is found.
QString installFolder;

// The file's text: UTF-8 if it is valid UTF-8, else Windows-1252 --
// QSpice's own files are 1252, with the micro sign as one byte.
QString decodeFile(const QByteArray &bytes) {
  QStringDecoder utf8(QStringDecoder::Utf8);
  QString        text = utf8(bytes);
  if (utf8.hasError()) text = sch::core::decodeCp1252(bytes);
  text.remove(QChar(0xFEFF));
  return text;
}

// A line with its ';' comment removed -- outside quotes only.
QString withoutComment(const QString &line) {
  bool quoted = false;
  for (qsizetype i = 0; i < line.size(); ++i) {
    const QChar ch = line.at(i);
    if (ch == QLatin1Char('"')) quoted = !quoted;
    if (ch == QLatin1Char(';') && !quoted) return line.left(i);
  }
  return line;
}

// One .model statement, its '+' lines already joined (with spaces) in
// `joined`, the lines as written in `asWritten`.
bool parseModel(const QString &joined, const QString &asWritten, Part &part) {
  static const QRegularExpression headRe(
      QStringLiteral(R"(^\s*\.model\s+(\S+)\s+([A-Za-z]+)\b)"),
      QRegularExpression::CaseInsensitiveOption);

  const QRegularExpressionMatch head = headRe.match(joined);
  if (!head.hasMatch()) return false;

  part.name = head.captured(1);
  part.type = head.captured(2).toUpper();
  part.text = asWritten.trimmed();

  // name=value, spaces allowed around '=' ("NBV= 8000"); a quoted value
  // may hold spaces.
  static const QRegularExpression paramRe(
      QStringLiteral(R"((\w+)\s*=\s*("[^"]*"|[^\s"]+))"));

  const QString rest = joined.mid(head.capturedEnd(0));

  QRegularExpressionMatchIterator it = paramRe.globalMatch(rest);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();

    QString value = m.captured(2);
    if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) &&
        value.endsWith(QLatin1Char('"')))
      value = value.mid(1, value.size() - 2);

    part.params.insert(m.captured(1).toLower(), value);
  }

  // Bare words after the type, before the first name=value: VDMOS's
  // "pchan".
  static const QRegularExpression pchanRe(
      QStringLiteral(R"(^\s*pchan\b)"),
      QRegularExpression::CaseInsensitiveOption);
  part.pchan = pchanRe.match(rest).hasMatch();

  part.maker = part.params.value(QStringLiteral("mfg")).trimmed();
  return true;
}

// A library's parts, from its text: its .models.
void parseText(const QString &text, PartSet &set) {
  static const QRegularExpression urlRe(QStringLiteral(R"(https?://\S+)"));

  QString joined;
  QString asWritten;

  const auto finish = [&set, &joined, &asWritten]() {
    if (joined.isEmpty()) return;

    Part part;
    if (parseModel(joined, asWritten, part)) set.parts.append(part);

    joined.clear();
    asWritten.clear();
  };

  const QStringList lines =
      text.split(QRegularExpression(QStringLiteral("\r\n|\r|\n")));
  for (const QString &raw : lines) {
    const QString trimmed = raw.trimmed();

    if (trimmed.startsWith(QLatin1Char('*'))) {
      const QRegularExpressionMatch url = urlRe.match(trimmed);
      if (url.hasMatch()) set.urls.append(url.captured(0));
      continue;
    }

    if (trimmed.startsWith(QLatin1Char('+'))) {
      if (joined.isEmpty()) continue; // a continuation of nothing
      joined += QLatin1Char(' ') + withoutComment(trimmed.mid(1));
      asWritten += QLatin1Char('\n') + raw.trimmed();
      continue;
    }

    finish();

    if (trimmed.startsWith(QStringLiteral(".model"), Qt::CaseInsensitive)) {
      joined    = withoutComment(trimmed);
      asWritten = raw.trimmed();
    }
  }

  finish();
}

} // namespace

bool Part::number(const QString &param, double &value) const {
  const QString text = params.value(param.toLower());
  if (text.isEmpty()) return false;
  return StdValueDlg::parseValue(text, value);
}

QStringList load(const QString &folder) {
  installFolder = folder;

  QStringList problems;
  if (folder.isEmpty() || !QDir(folder).exists())
    problems.append(
        QStringLiteral("Selection guides: QSpice's folder %1 not found")
            .arg(QDir::toNativeSeparators(folder)));
  return problems;
}

bool hasGuide(const QString &symType) {
  static const QStringList kTypes = {QStringLiteral("D"),  QStringLiteral("QN"),
                                     QStringLiteral("QP"), QStringLiteral("MN"),
                                     QStringLiteral("MP"), QStringLiteral("JN"),
                                     QStringLiteral("JP")};
  return kTypes.contains(symType.trimmed().toUpper());
}

bool readLibrary(const QString &record, const QString &symType,
                 const QString &schematicDir, PartSet &set, QString &problem) {
  set = PartSet();

  const QString trimmed = record.trimmed();

  // EMBEDDED: the record's own text, "\n" for each line break.
  QString what;
  if (trimmed.startsWith(QLatin1Char('|'))) {
    set.name = QObject::tr("Embedded Library");
    what     = QObject::tr("The embedded library");
    parseText(SchLibFileDlg::decodeLines(trimmed.mid(1)), set);
  } else {
    // A FILE: as written if absolute, else the schematic's folder, then
    // QUX.exe's.
    QString path = trimmed;
    if (QFileInfo(trimmed).isRelative()) {
      path = QDir(installFolder).filePath(trimmed);

      const QString local = QDir(schematicDir).filePath(trimmed);
      if (!schematicDir.isEmpty() && QFileInfo(local).isFile()) path = local;
    }
    what = QObject::tr("The library file \"%1\"").arg(trimmed);

    QFile file(path);
    if (trimmed.isEmpty() || !file.open(QIODevice::ReadOnly)) {
      problem = QObject::tr("%1 cannot be found.").arg(what);
      return false;
    }

    set.name = QFileInfo(path).completeBaseName();
    set.path = path;
    parseText(decodeFile(file.readAll()), set);
  }

  for (const Part &part : set.parts)
    if (partFits(symType, part)) return true;

  problem =
      QObject::tr("%1 does not contain any models for this part.").arg(what);
  return false;
}

bool partFits(const QString &symType, const Part &part) {
  const QString sym = symType.trimmed().toUpper();

  if (sym == QLatin1String("D")) return part.type == QLatin1String("D");
  if (sym == QLatin1String("QN")) return part.type == QLatin1String("NPN");
  if (sym == QLatin1String("QP")) return part.type == QLatin1String("PNP");
  if (sym == QLatin1String("JN")) return part.type == QLatin1String("NJF");
  if (sym == QLatin1String("JP")) return part.type == QLatin1String("PJF");

  if (sym == QLatin1String("MN"))
    return part.type == QLatin1String("NMOS") ||
           (part.type == QLatin1String("VDMOS") && !part.pchan);

  if (sym == QLatin1String("MP"))
    return part.type == QLatin1String("PMOS") ||
           (part.type == QLatin1String("VDMOS") && part.pchan);

  return false;
}

namespace {

bool setHas(const QString &symType, const PartSet &set, const QString &param) {
  for (const Part &part : set.parts)
    if (partFits(symType, part) && part.params.contains(param)) return true;
  return false;
}

} // namespace

QString titleFor(const QString &symType, const PartSet &set) {
  const QString sym = symType.trimmed().toUpper();


  if (sym.startsWith(QLatin1Char('Q')))
    return QStringLiteral("Bipolar Transistor Selection Guide");
  if (sym.startsWith(QLatin1Char('M')) || sym.startsWith(QLatin1Char('J')))
    return QStringLiteral("FET Selection Guide");

  if (setHas(symType, set, QStringLiteral("vz")))
    return QStringLiteral("Zener Diode Selection Guide");

  // "SiCdiode" -> "SiC Diode", "PINdiode" -> "PIN Diode"; "Diode" as it is.
  QString name = set.name;
  if (name.endsWith(QStringLiteral("diode"), Qt::CaseInsensitive) &&
      name.size() > 5)
    name = name.left(name.size() - 5) + QStringLiteral(" Diode");

  return name + QStringLiteral(" Selection Guide");
}

QList<Column> columnsFor(const QString &symType, const PartSet &set) {
  const QString sym = symType.trimmed().toUpper();

  // As QSpice shows them (its Zz heading says mΩ; the values are ohms).
  if (sym.startsWith(QLatin1Char('Q')))
    return {{QStringLiteral("BVceo[V]"), QStringLiteral("bvceo"), 1.0, 0},
            {QStringLiteral("Ic[A]"), QStringLiteral("ic"), 1.0, 1}};

  if (sym.startsWith(QLatin1Char('M')) || sym.startsWith(QLatin1Char('J')))
    return {{QStringLiteral("Vds[V]"), QStringLiteral("vds"), 1.0, 0},
            {QStringLiteral("Ids[A]"), QStringLiteral("ids"), 1.0, 0},
            {QStringLiteral("Rds(on)[mΩ]"), QStringLiteral("ron"), 1e3, 1},
            {QStringLiteral("Qg[nC]"), QStringLiteral("qg"), 1e9, 1}};

  if (setHas(symType, set, QStringLiteral("vz")))
    return {{QStringLiteral("Vz[V]"), QStringLiteral("vz"), 1.0, 2},
            {QStringLiteral("Iz[mA]"), QStringLiteral("iz"), 1e3, 0},
            {QStringLiteral("Zz[Ω]"), QStringLiteral("zz"), 1.0, 1}};

  return {{QStringLiteral("Vrev[V]"), QStringLiteral("vrev"), 1.0, 0},
          {QStringLiteral("Iave[A]"), QStringLiteral("iave"), 1.0, 2}};
}

bool hasGateVoltage(const QString &symType) {
  const QString sym = symType.trimmed().toUpper();
  return sym.startsWith(QLatin1Char('M')) || sym.startsWith(QLatin1Char('J'));
}

namespace {

// Makers whose own site search is known, by a lower-case fragment of
// the name as the files write it. %1 is the part number. Anything else
// gets a web search.
struct MakerSearch {
  const char *fragment;
  const char *url;
};

const MakerSearch kMakerSearches[] = {
    {"onsemi", "https://www.onsemi.com/search?q=%1"},
    {"on semiconductor", "https://www.onsemi.com/search?q=%1"},
    {"infineon", "https://www.infineon.com/search?q=%1"},
    {"nexperia", "https://www.nexperia.com/search?q=%1"},
    {"rohm", "https://www.rohm.com/search?q=%1"},
    {"diodes inc", "https://www.diodes.com/search/?q=%1"},
    {"skyworks", "https://www.skyworksinc.com/search?q=%1"},
    {"qorvo", "https://www.qorvo.com/search?q=%1"},
};

QString fill(const QString &pattern, const QString &text) {
  return pattern.arg(QString::fromLatin1(QUrl::toPercentEncoding(text)));
}

} // namespace

QString moreInfoUrl(const Part &part) {
  const QString maker = part.maker.toLower();

  for (const MakerSearch &search : kMakerSearches)
    if (maker.contains(QLatin1String(search.fragment)))
      return fill(QString::fromLatin1(search.url), part.name);

  const QString query =
      (part.maker + QLatin1Char(' ') + part.name + QStringLiteral(" datasheet"))
          .trimmed();
  return fill(QStringLiteral("https://www.google.com/search?q=%1"), query);
}

QString buyNowUrl(const Part &part) {
  return fill(QStringLiteral("https://octopart.com/search?q=%1"), part.name);
}

} // namespace SelGuide
