#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QPointF>
#include <QString>
#include <QStringList>

#include <ItemTree.h>

class QGraphicsItem;
class QGraphicsScene;

// Clipboard support for real schematic elements.
//
// FORMAT: the clipboard carries .qsch text, produced and consumed by
// QParser2's own ItemTreeIO. That is deliberate rather than convenient
// -- a private binary format would work equally well inside this
// program, but using the file format means the clipboard is
// interchangeable with the files themselves and, very likely, with
// QSpice: copying a few components here should paste into QSpice and
// vice versa. It also means one serializer to maintain instead of two,
// and it cannot drift out of step with the file format.
//
// Replaces an earlier placeholder that serialized only plain
// QGraphicsRectItems -- the hard-coded test graphics. Once those were
// gone it silently copied NOTHING: every real element failed its
// dynamic_cast, so Copy wrote an empty payload and Paste produced
// nothing.
//
// A COMPONENT IS A SUBTREE, not a leaf: it carries its whole symbol
// (lines, pins, text). So the payload is a node tree, and paste has to
// rebuild structure, not just a flat list of items.
namespace SchClpbrd {

// Deep-copies a node and everything under it.
//
// Exposed because the built-in symbol library needs exactly the same
// thing: an element inserted from a library file must be a COPY, so the
// library's own tree is not consumed by the first insertion and can
// serve every later one.
NodePtr cloneSubtree(const NodePtr &src);

// The «symbol, if `tree` (from readClipboard()) holds a whole symbol and
// nothing else: what QSpice's Copy Symbol to Clipboard puts there.  Not
// pasted into a document -- Paste offers to open it as a new symbol.
// Null otherwise.
NodePtr wholeSymbol(const ItemTree &tree);

// The «symbol, if `tree` holds one component and nothing else, and the
// component holds only its symbol: a part copied from a schematic.
// Pasted into a symbol, it is the symbol that matters -- the component's
// position and orientation are the schematic's.  Null otherwise.
NodePtr componentSymbol(const ItemTree &tree);

// The MIME type both the clipboard and symbol DRAGS use.
//
// One format, so a symbol dragged out of the browser and a component
// copied from a schematic arrive as the same thing -- and so a drag
// could in principle come from, or go to, QSpice itself.
const char *mimeType();

// A second, marker-only MIME type a symbol-browser drag adds when what it
// carries is a schematic SNIPPET (a .sch) rather than a symbol: the
// payload alone cannot say, since a symbol travels wrapped in a schematic
// root too. The drop keeps the snippet's free designators
// (sch::core::refdes::assignKeeping()); a symbol's are renumbered.
const char *snippetMimeType();

// Serializes a component subtree as .qsch payload bytes, and parses
// such bytes back into a tree. A «schematic» ROOT -- a .sch from a
// symbol folder -- is serialized whole, all its contents together. The drag
// uses these; the clipboard uses them by way of copyToClpbrd()/readClipboard().
QByteArray payloadFor(const NodePtr &component);
ItemTree   treeFromPayload(const QByteArray &data);

// What files dropped, or copied in File Explorer and pasted, can be used
// as: By their contents, not their names (Robert, 2026-12-13).
//
//   Picture     One picture, to place
//   ModelText   One file of SPICE model text, for Autogenerate Symbol
//   ModelTexts  Several files, every one SPICE model text, each to open
//               in a text window
//   None        Anything else:  Several pictures, a mix, or a file that
//               is neither
//
// Reads the start of each file (ModelText::isModelFile()).
enum class FilesUse { None, Picture, ModelText, ModelTexts };
FilesUse filesUse(const QStringList &paths);

// Whether Paste should be offered.  A Release build offers it for what
// can be pasted:  QSchEdit's own content, records as text, SPICE model
// text, a picture, or picture files.  A Debug build offers it for any text or
// file too, so Paste can show what cannot be pasted.
bool canPaste();

// Serializes the given items -- each must be a top-level element with a
// document-tree node -- onto the system clipboard, replacing whatever
// was there. Does not modify or take ownership of items.
//
// The payload is placed both under a private MIME type and as plain
// text, so it survives a round trip through applications that only
// handle text.
void copyToClpbrd(const QList<QGraphicsItem *> &items);

// Copy Symbol to Clipboard: the whole symbol document -- `symbol`, its
// «symbol» root -- as QSpice's command of the same name puts it there.
//
//   Text       the «symbol» alone, no file header: QSpice's form, so
//              QSpice and other copies of QSchEdit read it the same way
//   Own MIME   the same, in a «schematic» with the header, as every
//              QSchEdit copy is
//
// Pasted into a schematic it becomes a part; into a symbol, see
// MainWin::onPaste().
void copySymbolToClpbrd(const NodePtr &symbol);

// What the clipboard holds, as Paste sees it.
//
// Decided by CONTENT, not by the program that put it there (see
// clipboardOwnerName() in the .cpp), in this order:
//
//   1. QSchEdit's own MIME type: Records, read strictly.
//   2. Text whose first record is a known one (after an optional file
//      header and blank lines): QSpice's own clipboard, most usefully.
//      QSpice copies loose records with no file header and no
//      «schematic» root, so the text is wrapped in one unless it
//      already starts with it.
//   3. Files copied in File Explorer (pictures, placed as Insert Image
//      places them).
//   4. An image: SVG (kSvgMimeType) if offered; else a bitmap, with its
//      own file bytes if the program offers them too.
//   5. Any other text: Unreadable, with no problem given.
struct ClipContent {
  enum class Kind { Nothing, Records, Image, Unreadable };

  Kind     kind = Kind::Nothing;
  ItemTree tree;     // Records: A tree whose root's children are the elements
  QString  problem;  // Unreadable records: The parser's complaint and line
  QString  text;     // Unreadable: The clipboard text, for showing the user
  int      line = 0; // Unreadable records: The failing line in `text`, or 0
  QImage      image;    // Image: The bitmap, if there is one
  QByteArray  svg;      // Image: The SVG, if there is one -- preferred
  QByteArray  encoded;  // Image: The bitmap's own file bytes, if offered
  QStringList files;    // Image: Files copied in File Explorer, if any
};

ClipContent readClipboard();

// The MIME type of SVG on the clipboard.
inline constexpr const char *kSvgMimeType = "image/svg+xml";

// Where a program offers a copied picture's own file bytes, in the order
// looked for: the Windows clipboard formats Qt shows by their registered
// names (PNG, JFIF for JPEG, GIF) first -- those are the copying
// program's own -- then the MIME types, image/png last, since Qt may
// make that one itself from the bitmap.
inline constexpr const char *kEncodedImageFormats[] = {
    "application/x-qt-windows-mime;value=\"PNG\"",
    "application/x-qt-windows-mime;value=\"JFIF\"",
    "application/x-qt-windows-mime;value=\"GIF\"",
    "image/jpeg",
    "image/gif",
    "image/png",
};

// The program that owns the clipboard, such as "QUX.exe", or empty where
// it cannot be found.  For diagnostics only: Paste decides by content.
QString clipboardOwnerName();

} // namespace SchClpbrd
