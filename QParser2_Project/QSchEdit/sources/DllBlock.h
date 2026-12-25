#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <ItemTree.h>

#include "DllTools.h"

class ItemPin;

class QWidget;

namespace NetlistDeps {
struct Graph;
}

// A C++ DLL block: a component whose «type:» is QSpice's "Ø(.DLL)".
//
// Its SECOND text record is the DLL's name -- the first is the
// designator, as on every component:
//
//     «text (0,500) 1 12 0 0x1000000 -1 -1 "X1"»      designator
//     «text (0,450) 0.681 13 0 0x1000000 -1 -1 "DLL1"» the DLL
//
// and its files are <name>.cpp and <name>.dll in the folder of the
// schematic the block is drawn on. A trailing ".dll" on the name is
// allowed; a name with a folder in it is taken relative to the
// schematic's.
//
// The type is compared without regard to case: QSpice writes
// "Ø(.DLL)", its Symbol Type list shows "Ø(.dll)".
//
// Records and files only, except showCopied(); no moc.
namespace DllBlock {

// QSpice's spelling of the type, as its files hold it.
QString typeName();

bool isDllBlock(const NodePtr &compNode);

// A symbol (QPI::SYM) whose type is a DLL's: its pins are ports.
bool isDllSymbol(const NodePtr &symNode);

// A port's type as QSchEdit shows it after the pin's name (Robert,
// 2026-12-14): Its direction -- I, O, or C for DLL's GND -- a colon,
// and its data type as the uData member a C++ block reads it with (b, d,
// i, ...).  QSpice's own pane shows the same with an apostrophe.  A part
// not set is "???":  "I:???" or "???:d", and "???" alone when neither is
// set.  DLL's GND has no data type: "C".
//
// FOR LATER: Bit Vector has no uData member; QSpice's letter for it is
// not known yet, so it shows none.
QString portCode(const ItemPin &pin);

enum class State {
  NoFolder,  // the schematic was never saved: the files have no folder
  NoName,    // the block names no DLL
  NoSource,  // there is no .cpp
  NotBuilt,  // a .cpp, but no .dll
  OutOfDate, // the .dll is older than the .cpp
  UpToDate,
};

struct Info {
  QString         designator; // "X1"
  QString         dllName;    // "DLL1", as written, ".dll" removed
  DllTools::Files files;      // empty under NoFolder and NoName
  State           state = State::NoName;

  // A .cpp exists -- it can be opened and compiled.
  bool hasSource() const;

  // The .cpp is newer than the .dll, or there is no .dll.
  bool stale() const;
};

// The block `compNode`, drawn on the schematic `sheetPath` (empty if
// never saved).
Info info(const NodePtr &compNode, const QString &sheetPath);

// The state in a few words, for a menu: "DLL1.dll is up to date".
QString describe(const Info &block);

// Every DLL block in the hierarchy whose .dll is stale, each DLL once.
QList<Info> staleIn(const NetlistDeps::Graph &graph);

// The variable declarations QSpice writes for the block `designator`:
//
//     QUX.exe -DLLvariables <schematic> -stdout
//
// prints, for every DLL block on the sheet,
//
//     // Instance: X1
//     // Module  : DLL1
//        double  In  = data[0].d; // input
//        double &Out = data[1].d; // output
//
// and `text` is that block's lines without the two header lines, their
// indentation kept. A sheet with unsaved changes (`content` not empty)
// goes to QUX as a temporary copy, hidden, beside its file -- or in
// %TEMP% if it was never saved -- named after `tempPrefix` and deleted
// afterwards. Waits for QUX, up to 15 seconds. False, with the reason
// in `error`, if QUX fails or says nothing about the block.
bool portDefinitions(const QString &quxExe, const QString &schPath,
                     const QString &title, const QByteArray &content,
                     const QString &tempPrefix, const QString &designator,
                     QString &text, QString &error);

// QSpice's box after copying them: the declarations, selected, under
// the title "These variable declarations have been copied to the
// clipboard.", with OK.
void showCopied(QWidget *parent, const QString &text);

} // namespace DllBlock
