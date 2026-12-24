#pragma once

#include <QByteArray>
#include <QList>
#include <QPointF>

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
// uses these; the clipboard uses them by way of copyToClpbrd()/clipboardTree().
QByteArray payloadFor(const NodePtr &component);
ItemTree   treeFromPayload(const QByteArray &data);

// Whether the clipboard holds something this module can paste.
bool canPaste();

// Serializes the given items -- each must be a top-level element with a
// document-tree node -- onto the system clipboard, replacing whatever
// was there. Does not modify or take ownership of items.
//
// The payload is placed both under a private MIME type and as plain
// text, so it survives a round trip through applications that only
// handle text.
void copyToClpbrd(const QList<QGraphicsItem *> &items);

// The parsed clipboard content, as a tree whose root's children are the
// copied elements. Empty when there is nothing pastable.
ItemTree clipboardTree();

} // namespace SchClpbrd
