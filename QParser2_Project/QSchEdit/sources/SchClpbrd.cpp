#include "SchClpbrd.h"

#include <SchStringDecode.h>

#include <QtGlobal> // Q_OS_WIN, needed before the test below

#ifdef Q_OS_WIN
// NOMINMAX before windows.h: it otherwise defines min and max as MACROS,
// which breaks every std::min / std::max the translation unit can see --
// SchRect.h uses them, and the failure appears there rather than here.
//
// WIN32_LEAN_AND_MEAN keeps the rest of the Windows API out of a file
// that wants three clipboard calls.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h> // GetClipboardOwner, for diagnostics only
#endif

#include <ItemTypes.h>

#include <QApplication>
#include <QClipboard>
#include <QFileInfo>
#include <QGraphicsItem>
#include <QMimeData>
#include <QString>

#include <string>

#include <ItemTreeIO.h>
#include <SchItemBase.h>

// SchRender names used in this file.
using sch::render::SchItemBase;

namespace {

// Private MIME type, so Paste can be offered without parsing the
// clipboard on every enable-check. The same bytes also go out as plain
// text for interchange.
constexpr const char *kMimeType = "application/x-qspice-schematic";

// Marker only -- its data is ignored. See snippetMimeType().
constexpr const char *kSnippetMimeType = "application/x-qschedit-snippet";

// Bytes are .qsch content, which is not UTF-8 -- it carries a
// JPEG-style file signature and Latin-1 text. Latin-1 round-trips every
// byte value unchanged, which UTF-8 conversion would not.
QByteArray toBytes(const std::string &text) {
  return QByteArray(text.data(), static_cast<qsizetype>(text.size()));
}

std::string fromBytes(const QByteArray &bytes) {
  return std::string(bytes.constData(), static_cast<size_t>(bytes.size()));
}

} // namespace

namespace SchClpbrd {

// Deep-copies a node and its descendants, leaving the source untouched.
NodePtr cloneSubtree(const NodePtr &src) {
  if (!src) return nullptr;

  NodePtr copy = TreeNode::make(src->item()->clone());
  for (const NodePtr &child : src->children())
    if (const NodePtr childCopy = cloneSubtree(child)) copy->addLast(childCopy);

  return copy;
}

const char *mimeType() { return kMimeType; }

const char *snippetMimeType() { return kSnippetMimeType; }

QByteArray payloadFor(const NodePtr &component) {
  if (component == nullptr) return QByteArray();

  // CLONED: the source belongs to the symbol library, which must not be
  // consumed by a drag.
  const NodePtr copy = cloneSubtree(component);
  if (copy == nullptr) return QByteArray();

  ItemTree tree;

  // A whole schematic (a .sch from a symbol folder) IS the payload's
  // root: everything in it travels together.
  if (copy->getEnumID() == QPI::SCH) {
    tree.setRoot(copy);
    return toBytes(ItemTreeIO::writeString(tree));
  }

  tree.setRoot(ItemBase::makeItem(QPI::SCH));

  const NodePtr root = tree.root();
  if (root == nullptr) return QByteArray();

  root->addLast(copy);

  return toBytes(ItemTreeIO::writeString(tree));
}

ItemTree treeFromPayload(const QByteArray &data) {
  if (data.isEmpty()) return ItemTree();

  // Our own drag payload, written by payloadFor() -- a whole document,
  // header included.
  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(data.constData(), static_cast<size_t>(data.size())));

  return result.ok ? result.tree : ItemTree();
}

namespace {

// Whether some text looks like QSpice records.
//
// Sniffed rather than parsed: canPaste() is called every time the edit
// actions are re-enabled, which is often, and parsing a large clipboard
// each time would be wasteful. Finding the opening guillemet and asking
// ItemTypes whether a known keyword follows is enough to tell schematic
// content from arbitrary text.
bool looksLikeRecords(const QString &text) {
  // qsizetype, narrowed deliberately: an index into clipboard text is
  // never anywhere near 2^31.
  const int at = static_cast<int>(text.indexOf(QChar(0x00AB))); // «
  if (at < 0) return false;

  const std::string head = text.mid(at + 1, 64).toStdString();
  return ItemTypes::splitTypeAndArgs(head).first != QPI::UNKNOWN;
}

} // namespace

bool canPaste() {
  const QMimeData *mimeData = QApplication::clipboard()->mimeData();
  if (mimeData == nullptr) return false;

  if (mimeData->hasFormat(QString::fromLatin1(kMimeType))) return true;

  // TEXT from another application -- QSpice itself, most usefully.
  // clipboardTree() has always been able to parse it; this used to
  // refuse before it got the chance, so copying in QSpice and pasting
  // here did nothing at all.
  // Note this accepts text with NO file header and no «schematic»
  // wrapper: clipboardTree() supplies both before parsing.
  return mimeData->hasText() && looksLikeRecords(mimeData->text());
}

void copyToClpbrd(const QList<QGraphicsItem *> &items) {
  // A tree of its own, rooted at a schematic node, so the payload is a
  // well-formed document rather than a bag of records -- that is what
  // makes it readable by anything that reads .qsch.
  ItemTree tree;
  tree.setRoot(ItemBase::makeItem(QPI::SCH));

  NodePtr root = tree.root();
  if (!root) return;

  for (QGraphicsItem *item : items) {
    const SchItemBase *schItem = dynamic_cast<const SchItemBase *>(item);
    if (schItem == nullptr) continue;

    const NodePtr node = schItem->node();
    if (!node) continue;

    // Cloned, not referenced: the clipboard must survive the originals
    // being moved, edited or deleted after the copy.
    //
    // Cloned by hand rather than via ItemTree::setRoot(node) + clone():
    // setRoot(NodePtr) CLEARS the node's parent link, so handing it a
    // node that is still in the document tree detaches the original
    // element from its parent. Nothing visible would break -- the scene
    // items hold the ItemBasePtr directly -- but the document tree
    // would be quietly wrong, and Cut's undo, which reattaches through
    // the recorded parent, would fail.
    if (const NodePtr copy = cloneSubtree(node)) root->addLast(copy);
  }

  if (!root->hasChildren()) return;

  const QByteArray data = toBytes(ItemTreeIO::writeString(tree));

  QMimeData *mimeData = new QMimeData();
  mimeData->setData(QString::fromLatin1(kMimeType), data);
  // Windows-1252, as QSpice encodes everything: fromLatin1 would mangle
  // 0x80-0x9F -- the euro sign among them -- on the way out.
  mimeData->setText(sch::core::decodeCp1252(data));
  QApplication::clipboard()->setMimeData(mimeData);
}

// The process that owns the clipboard, e.g. "QUX.exe" -- empty where it
// cannot be determined.
//
// DIAGNOSTIC ONLY. It is tempting to branch on this ("if it came from
// QSpice, expect loose records"), but origin says WHO wrote the text,
// not what SHAPE it is, and the shape is what parsing needs. It is also
// unreliable in exactly the cases that matter: the owner window is gone
// once the source application exits, though its text survives, and any
// clipboard manager that re-posts the data replaces the owner. Paste
// therefore decides on CONTENT, and this only makes the log easier to
// read when something goes wrong.
namespace {

QString clipboardOwnerName() {
#ifdef Q_OS_WIN
  const HWND owner = GetClipboardOwner();
  if (owner == nullptr) return QString();

  DWORD pid = 0;
  GetWindowThreadProcessId(owner, &pid);
  if (pid == 0) return QString();

  const HANDLE process =
      OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (process == nullptr) return QString();

  wchar_t path[MAX_PATH] = {0};
  DWORD   size           = MAX_PATH;

  const bool ok = QueryFullProcessImageNameW(process, 0, path, &size) != 0;
  CloseHandle(process);

  if (!ok) return QString();

  return QFileInfo(QString::fromWCharArray(path, static_cast<int>(size)))
      .fileName();
#else
  return QString();
#endif
}

} // namespace

ItemTree clipboardTree() {
  const QMimeData *mimeData = QApplication::clipboard()->mimeData();
  if (mimeData == nullptr) return ItemTree();

  QByteArray data;
  if (mimeData->hasFormat(QString::fromLatin1(kMimeType)))
    data = mimeData->data(QString::fromLatin1(kMimeType));
  else if (mimeData->hasText())
    // Windows-1252 too, so the bytes that arrive are the bytes QSpice
    // wrote. All 256 round-trip through this pair.
    data = sch::core::encodeCp1252(mimeData->text());
  else return ItemTree();

  // A plain, STRICT read -- no wrapping, no header fabrication.
  //
  // QSpice's clipboard is loose records with neither a file header nor a
  // «schematic» root, so this FAILS for content copied from QSpice. That
  // is deliberate for now: the clipboard format in both directions is
  // still undecided, and the workarounds were hiding the question.
  ItemTreeIO::ParseResult result = ItemTreeIO::readString(
      std::string_view(data.constData(), static_cast<size_t>(data.size())));

  const bool     parsed = result.ok;
  const ItemTree tree   = parsed ? result.tree : ItemTree();

  // Only on FAILURE: a successful paste needs no commentary, and the
  // owner lookup costs three Win32 calls.
  if (!parsed) {
    const QString owner = clipboardOwnerName();

    qWarning().noquote()
        << "Clipboard paste failed. Owner:"
        << (owner.isEmpty() ? QStringLiteral("(unknown)") : owner)
        << "-- formats:" << mimeData->formats().join(QStringLiteral(", "))
        << "-- first bytes:" << sch::core::decodeCp1252(data.left(80));
  }

  return tree;
}

} // namespace SchClpbrd
