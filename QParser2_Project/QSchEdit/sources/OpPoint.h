#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>

// The DC operating point a run left beside the schematic, in
// <schematic>.qopraw -- what hovering over a wire or a component shows,
// as QSpice does.
//
// The file is a SPICE "raw" file, as the .qraw is: a text header, then
// "Binary:" and the values as 8-byte little-endian doubles (16 bytes, a
// real and an imaginary part, under "Flags: complex"). As QSpice writes
// it (2026-10-19), a .tran run included:
//
//     Plotname: Operating Point
//     Flags: real
//     No. Variables: 12
//     No. Points: 1
//     .alias I(R1) (0.0001mho*V(n01,0))
//     Variables:
//         0   V(n04)   voltage
//         ...
//         7   Ib(Q1)   current        one per pin of a multi-pin part
//         10  I(L1)    current
//     Binary:
//     <12 doubles>
//
// A resistor's current is not stored but given by an ALIAS, a formula
// over the stored values. Aliases are evaluated here: numbers with SPICE
// scale factors and units ("0.0001mho"), + - * /, parentheses, and
// NAME(args) looked up -- V(a,b) being V(a) - V(b), node 0 ground.
//
// Names are matched without regard to case or spaces: the data says
// "V(n01)" where the schematic says "N01".
//
// No Qt objects, no moc.
class OpPoint {
public:
  // Reads `path`. False, with the reason in `error`, if it is not a raw
  // file this understands; the previous contents are dropped either way.
  bool load(const QString &path, QString &error);

  bool isEmpty() const { return values.isEmpty(); }

  // The value of `expression` -- a stored variable or an alias -- and
  // its name as the file spells it, and its unit ("V", "A", or empty).
  // False if the file has no such thing or its formula cannot be
  // evaluated.
  bool lookup(const QString &expression, double &value, QString &name,
              QString &unit) const;

  // `value` in engineering notation, 6 significant digits, QSpice's
  // scale letters: "454.545mV", "1.00002pA", "10V".
  static QString format(double value, const QString &unit);

  // The name normalized for lookup: lower case, no spaces.
  static QString key(const QString &name);

protected:
  bool evaluate(const QString &text, double &value, int depth) const;

  QHash<QString, double>  values;  // by key()
  QHash<QString, QString> names;   // by key(): as written
  QHash<QString, QString> units;   // by key(): "V", "A" or ""
  QHash<QString, QString> aliases; // by key(): the formula
};

// An OpPoint kept up to date with its file: re-read only when the
// file's time or size changes, so it can be asked on every hover.
class OpPointCache {
public:
  // The data for `path`, re-read if the file changed; null if there is
  // no such file or it could not be read.
  const OpPoint *get(const QString &path);

protected:
  QString   loadedPath;
  QDateTime loadedTime;
  qint64    loadedSize = -1;
  bool      loadedOk   = false;
  OpPoint   data;
};
