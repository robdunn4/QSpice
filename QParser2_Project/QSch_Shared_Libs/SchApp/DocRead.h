#pragma once

#include <QString>

#include <ItemTreeIO.h>

namespace sch::app {

// A schematic or symbol file read as an open reads it (Robert,
// 2026-12-18): A .qsym with its four-byte file header optional -- QSpice
// writes it, but the symbol files shipped in its install folders have
// none.  Schematics are read strictly.  Saving always writes the header
// (ItemTreeIO::write()).
//
// Read as bytes through QFile, not ItemTreeIO::readFile(): A path does not
// survive the trip through std::string on Windows if it holds characters
// outside the code page.  A file that cannot be opened fails with the
// reason in `error`.
//
// A file that parses must also be what its name says (Robert,
// 2026-12-19): A .qsch's top-level record a schematic, a .qsym's a
// symbol, and every component holding its symbol.  These fail with no
// line.  Other file names are not checked.
ItemTreeIO::ParseResult readDocument(const QString &path);

} // namespace sch::app
