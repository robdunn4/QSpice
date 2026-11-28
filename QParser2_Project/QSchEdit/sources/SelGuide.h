#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// Selection guides: the parts in the LIBRARY a component's «library»
// record names -- one of the catalogs QSpice keeps beside QUX.exe
// (Diode.txt, Zener.txt, NPN.txt, PMOS.txt ...), any other file, or the
// library text embedded in the record itself. QSpice offers a guide
// only for a named file; embedded text is ours (Robert, 2026-11-14).
//
// What a library holds, as read from QSpice's own (2026-10-18):
//
//   * comment             a line starting with '*'
//   .model NAME TYPE ...  one part; continued on lines starting with '+'
//   ... ; comment         a ';' ends the useful part of a line
//
// Every part names its maker -- mfg="ON Semiconductor", mfg=Qorvo,
// MFG=InterFET, Mfg=onsemi: any case, quoted or not -- and carries a
// few RATINGS that are not SPICE parameters at all (Vrev, Iave; Vz, Iz,
// Zz; BVceo, Ic; Vds, Ids, Ron, Qg), which the guides show as columns.
// A part with no maker (".model PMOS PMOS") is the generic part.
//
// A D, Q, M or J part is offered the library's .models of its kind --
// see partFits(). Not an X part: a subcircuit symbol is drawn for one
// subcircuit's ports, and another could silently miswire it (Robert,
// 2026-11-15). No dialogs here; no moc.
namespace SelGuide {

// One part.
struct Part {
  QString name; // the model name -- what OK writes as the value
  QString type; // the model type, upper case: D, NPN, PNP, VDMOS, NJF, PJF, ...
  bool    pchan = false; // VDMOS ... pchan
  QString maker;         // mfg=, unquoted; empty for the generic part
  QString text;          // the .model statement as written, '+' lines included

  // Every name=value on the statement, names lower-cased, values as
  // written (unquoted).
  QHash<QString, QString> params;

  // A rating as a number (scale factors understood); false if absent or
  // not a plain value.
  bool number(const QString &param, double &value) const;
};

// One file.
struct PartSet {
  QString     name; // the file's base name: "Zener", "NPN", "SiCdiode"
  QString     path;
  QList<Part> parts; // in file order
  QStringList urls;  // web addresses found in its comments
};

// Remembers QUX.exe's folder: where a library named without a path is
// looked for -- only there, as QSpice does. Returns problems, for the
// log.
QStringList load(const QString &folder);

// Whether a component of symbol type `symType` can have a guide: D, QN,
// QP, MN, MP, JN, JP (models) and X (subcircuits).
bool hasGuide(const QString &symType);

// Whether `part` is of the kind a component of symbol type `symType`
// takes:
//
//   D        D
//   QN / QP  NPN / PNP
//   MN / MP  NMOS, or VDMOS without / with pchan / PMOS, VDMOS pchan
//   JN / JP  NJF / PJF
bool partFits(const QString &symType, const Part &part);

// The library a «library» record holds -- `record` its decoded text:
// embedded text ("|.model ..."), or a file name, found
//
//   1. as written, if absolute;
//   2. in `schematicDir`, the schematic's folder (empty if unsaved);
//   3. in QUX.exe's folder.
//
// QSpice's guide looks only in its own folder; the schematic's comes
// first here as in simulation, where a local copy hides QSpice's
// (Robert). Into `set`; false with `problem` in QSpice's words when it
// cannot be read or offers no part for `symType`.
bool readLibrary(const QString &record, const QString &symType,
                 const QString &schematicDir, PartSet &set, QString &problem);

// --- How a guide shows a set.

struct Column {
  QString header;         // "Vz[V]"
  QString param;          // the rating, lower case: "vz"
  double  scale    = 1.0; // shown = value * scale ("Iz[mA]": 1e3)
  int     decimals = 0;
};

// The guide's title and columns for a set, given the parts it shows.
QString       titleFor(const QString &symType, const PartSet &set);
QList<Column> columnsFor(const QString &symType, const PartSet &set);

// Whether the guide for `symType` has a Gate Voltage field (FETs).
bool hasGateVoltage(const QString &symType);

// --- Links.

// More Info: the maker's own search for the part where known, else a
// web search for maker, part and "datasheet".
QString moreInfoUrl(const Part &part);

// Buy Now: a parts search across distributors.
QString buyNowUrl(const Part &part);

} // namespace SelGuide
