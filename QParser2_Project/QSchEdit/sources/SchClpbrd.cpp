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
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QGraphicsItem>
#include <QImageReader>
#include <QMimeData>
#include <QObject>
#include <QString>
#include <QUrl>

#include <algorithm>
#include <string>

#include <ItemTreeIO.h>
#include <SchItemBase.h>

#include "ModelText.h"
#include "Version.h"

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

// The text after an optional file header and any leading blank lines:
// Where the first record should start.  Index into `text`.
//
// The header is FILE_ID's four bytes, which Windows-1252 decodes to the
// same four code points.
qsizetype recordsStart(const QString &text) {
  qsizetype at = 0;
  if (text.size() >= 4) {
    bool header = true;
    for (int i = 0; i < 4; ++i) {
      if (text.at(i).unicode() == ItemTreeIO::FILE_ID[i]) continue;
      header = false;
      break;
    }
    if (header) at = 4;
  }

  while (at < text.size() && text.at(at).isSpace()) ++at;
  return at;
}

// The type of the first record in `text`, starting at `at`: QPI::UNKNOWN
// if the text does not start with a record.
//
// Sniffed rather than parsed: canPaste() is called every time the edit
// actions are re-enabled, which is often, and parsing a large clipboard
// each time would be wasteful.
QPI firstRecordType(const QString &text, qsizetype at) {
  if (at >= text.size() || text.at(at) != QChar(0x00AB)) // «
    return QPI::UNKNOWN;

  // The first line only: a container's opener («schematic, «component
  // ...) ends there, and its type must not run on into the next record.
  QString         head = text.mid(at + 1, 64);
  const qsizetype eol  = head.indexOf(QLatin1Char('\n'));
  if (eol >= 0) head.truncate(eol);
  if (head.endsWith(QLatin1Char('\r'))) head.chop(1);
  return ItemTypes::splitTypeAndArgs(head.toStdString()).first;
}

// Whether a file is a picture, by its signature (QImageReader looks at
// the bytes, not the name).  An SVG by its name too, as Insert Image
// takes one.
bool isPictureFile(const QString &path) {
  if (path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) return true;
  return !QImageReader::imageFormat(path).isEmpty();
}

} // namespace

FilesUse filesUse(const QStringList &paths) {
  if (paths.isEmpty()) return FilesUse::None;

  // Model text first: Its test is the stricter.  A loose picture format
  // could take a text file for one of its own.
  if (paths.size() == 1) {
    const QString &path = paths.first();
    if (ModelText::isModelFile(path)) return FilesUse::ModelText;
    if (isPictureFile(path)) return FilesUse::Picture;
    return FilesUse::None;
  }

  for (const QString &path : paths)
    if (!ModelText::isModelFile(path)) return FilesUse::None;
  return FilesUse::ModelTexts;
}

bool canPaste() {
  const QMimeData *mimeData = QApplication::clipboard()->mimeData();
  if (mimeData == nullptr) return false;

  if (mimeData->hasFormat(QString::fromLatin1(kMimeType))) return true;
  if (mimeData->hasImage()) return true;
  if (mimeData->hasFormat(QString::fromLatin1(kSvgMimeType))) return true;

  // A Debug build offers Paste for any text and any file, so what cannot
  // be pasted reaches the dialog that shows it and Inspect Clipboard.  A
  // Release build offers it only for what can be pasted:  Records, a
  // picture, or picture files (Robert, 2026-12-11); and SPICE model text
  // or files of it (2026-12-12).  Files only as a drop takes them
  // (filesUse(), 2026-12-13).
  if (mimeData->hasUrls()) {
    QStringList paths;
    for (const QUrl &url : mimeData->urls())
      if (url.isLocalFile()) paths.append(url.toLocalFile());
    if (!paths.isEmpty() &&
        (Version::kIsDebugBuild || filesUse(paths) != FilesUse::None))
      return true;
  }

  if (!mimeData->hasText()) return false;
  const QString text = mimeData->text();
  if (Version::kIsDebugBuild) return !text.trimmed().isEmpty();

  // Records, by their first one.  Records that then fail to parse still
  // get the dialog saying why.  Or model text, which Paste offers to make
  // a symbol from.
  return firstRecordType(text, recordsStart(text)) != QPI::UNKNOWN ||
         ModelText::isModelText(text);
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

namespace {

// A failed read, logged with what may explain it, and made into
// Unreadable content for Paste to show.
ClipContent unreadable(const QMimeData *mimeData, const QString &text,
                       const ItemTreeIO::ParseResult &result, int lineShift) {
  ClipContent content;
  content.kind = ClipContent::Kind::Unreadable;
  content.text = text;

  const QString error = QString::fromStdString(result.error);
  const int     line  = (result.line > 0) ? result.line + lineShift : 0;
  content.line        = std::max(line, 0);
  content.problem =
      (content.line > 0)
          ? QObject::tr("Line %1: %2").arg(content.line).arg(error)
          : error;

  // The owner lookup costs three Win32 calls, so only on failure.
  const QString owner = clipboardOwnerName();
  qWarning().noquote()
      << "Clipboard paste failed:" << content.problem
      << "-- owner:" << (owner.isEmpty() ? QStringLiteral("(unknown)") : owner)
      << "-- formats:" << mimeData->formats().join(QStringLiteral(", "))
      << "-- first bytes:" << text.left(80);
  return content;
}

} // namespace

void copySymbolToClpbrd(const NodePtr &symbol) {
  if (symbol == nullptr) return;

  // Cloned, as copyToClpbrd() clones: the clipboard must not share nodes
  // with the document.
  ItemTree wrapped;
  wrapped.setRoot(ItemBase::makeItem(QPI::SCH));
  if (wrapped.root() == nullptr) return;
  wrapped.root()->addLast(cloneSubtree(symbol));

  ItemTree alone;
  alone.setRoot(cloneSubtree(symbol));
  if (alone.empty()) return;

  // The writer always starts with the file header; QSpice's text has
  // none.
  QByteArray       text = toBytes(ItemTreeIO::writeString(alone));
  const QByteArray header(reinterpret_cast<const char *>(ItemTreeIO::FILE_ID),
                          4);
  if (text.startsWith(header)) text.remove(0, header.size());

  QMimeData *mimeData = new QMimeData();
  mimeData->setData(QString::fromLatin1(kMimeType),
                    toBytes(ItemTreeIO::writeString(wrapped)));
  mimeData->setText(sch::core::decodeCp1252(text));
  QApplication::clipboard()->setMimeData(mimeData);
}

NodePtr wholeSymbol(const ItemTree &tree) {
  if (tree.empty()) return nullptr;

  const std::vector<NodePtr> &children = tree.root()->children();
  if (children.size() != 1) return nullptr;

  const NodePtr &only = children.front();
  if (only == nullptr || only->item() == nullptr) return nullptr;
  return (only->item()->getEnumID() == QPI::SYM) ? only : nullptr;
}

NodePtr componentSymbol(const ItemTree &tree) {
  if (tree.empty()) return nullptr;

  const std::vector<NodePtr> &children = tree.root()->children();
  if (children.size() != 1) return nullptr;

  const NodePtr &comp = children.front();
  if (comp == nullptr || comp->item() == nullptr ||
      comp->item()->getEnumID() != QPI::COMP)
    return nullptr;

  const std::vector<NodePtr> &inside = comp->children();
  if (inside.size() != 1) return nullptr;

  const NodePtr &only = inside.front();
  if (only == nullptr || only->item() == nullptr) return nullptr;
  return (only->item()->getEnumID() == QPI::SYM) ? only : nullptr;
}

ClipContent readClipboard() {
  ClipContent      content;
  const QMimeData *mimeData = QApplication::clipboard()->mimeData();
  if (mimeData == nullptr) return content;

  // QSchEdit's own: A whole document, header and root included, so read
  // strictly.
  if (mimeData->hasFormat(QString::fromLatin1(kMimeType))) {
    const QByteArray data = mimeData->data(QString::fromLatin1(kMimeType));
    const ItemTreeIO::ParseResult result = ItemTreeIO::readString(
        std::string_view(data.constData(), static_cast<size_t>(data.size())));
    if (!result.ok)
      return unreadable(mimeData, sch::core::decodeCp1252(data), result, 0);

    content.kind = ClipContent::Kind::Records;
    content.tree = result.tree;
    return content;
  }

  const QString   text  = mimeData->hasText() ? mimeData->text() : QString();
  const qsizetype start = recordsStart(text);
  const QPI       first = firstRecordType(text, start);

  if (first != QPI::UNKNOWN) {
    // Windows-1252, so the bytes are the bytes QSpice wrote.  All 256
    // round-trip through decodeCp1252()/encodeCp1252().  From the first
    // record on: The header, if any, is not needed and would be in the
    // way of the wrapper.
    QByteArray data = sch::core::encodeCp1252(text.mid(start));

    // QSpice's loose records, wrapped in the «schematic» root they lack.
    // The wrapper's line is taken off the line numbers in messages.
    const bool wrapped = (first != QPI::SCH);
    if (wrapped) {
      const char open  = static_cast<char>(ItemTreeIO::BEGIN_NODE);
      const char close = static_cast<char>(ItemTreeIO::END_NODE);
      data = open + QByteArray("schematic\n") + data + '\n' + close + '\n';
    }

    const ItemTreeIO::ParseResult result = ItemTreeIO::readString(
        std::string_view(data.constData(), static_cast<size_t>(data.size())),
        false);
    // Line numbers in the text as the user has it: less the wrapper's
    // line, plus the blank lines skipped before the first record.
    const int skipped =
        static_cast<int>(text.left(start).count(QLatin1Char('\n')));
    if (!result.ok)
      return unreadable(mimeData, text, result, skipped - (wrapped ? 1 : 0));

    content.kind = ClipContent::Kind::Records;
    content.tree = result.tree;
    return content;
  }

  // An image beats text that is not records: Office and browsers often
  // put both.
  // Files copied in File Explorer: pictures placed as Insert Image places
  // them, their bytes as they are -- whichever of them are pictures is
  // the caller's to find out (SchItemRect::loadImageFile()).
  if (mimeData->hasUrls()) {
    for (const QUrl &url : mimeData->urls())
      if (url.isLocalFile()) content.files.append(url.toLocalFile());
    if (!content.files.isEmpty()) {
      content.kind = ClipContent::Kind::Image;
      return content;
    }
  }

  // An SVG -- drawing programs such as Inkscape copy one -- beats a
  // bitmap, which such programs often offer beside it.
  if (mimeData->hasFormat(QString::fromLatin1(kSvgMimeType))) {
    content.svg = mimeData->data(QString::fromLatin1(kSvgMimeType));
    if (mimeData->hasImage())
      content.image = qvariant_cast<QImage>(mimeData->imageData());
    content.kind = ClipContent::Kind::Image;
    return content;
  }

  if (mimeData->hasImage()) {
    content.image = qvariant_cast<QImage>(mimeData->imageData());
    content.kind  = ClipContent::Kind::Image;

    // The picture's own file bytes, where the program that copied it
    // offers them beside the bitmap (browsers often do): kept as they
    // are, as Insert Image keeps a file's -- a JPEG stays a JPEG.
    for (const char *format : kEncodedImageFormats) {
      const QString name = QString::fromLatin1(format);
      if (!mimeData->hasFormat(name)) continue;

      const QByteArray bytes = mimeData->data(name);
      if (bytes.isEmpty() || QImage::fromData(bytes).isNull()) continue;
      content.encoded = bytes;
      break;
    }
    return content;
  }

  if (text.trimmed().isEmpty()) return content;

  // Text, but not records: Paste shows it.
  content.kind = ClipContent::Kind::Unreadable;
  content.text = text;
  return content;
}

} // namespace SchClpbrd
