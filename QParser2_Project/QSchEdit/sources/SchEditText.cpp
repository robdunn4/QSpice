#include "SchEditText.h"

#include <QBrush>
#include <QClipboard>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QPen>
#include <QTransform>
#include <QtGlobal>

#include <algorithm>
#include <cmath>

#include <SchMicro.h>
#include <SchTextLayout.h>

#include "SchEditAnchor.h"
#include "SchEditTextCtx.h"

// SchRender names used in this file.
using sch::render::drawOverbars;
using sch::render::fontAtPixelSize;
using sch::render::fontPixelSize;
using sch::render::joinOverbars;
using sch::render::layoutTextBlock;
using sch::render::OverbarText;
using sch::render::SchRawText;
using sch::render::SchTextEditInfo;
using sch::render::splitOverbars;
using sch::render::TextBlockLayout;
using sch::render::textBoxPadding;

namespace {

constexpr double kZValue = 1000.0;

const QColor kBoxOutlineColor(0, 120, 215);
// Opaque-ish rather than fully opaque: the box reads as an overlay, but
// still hides grid dots/wires running under the text being edited.
const QColor kBoxFillColor(255, 255, 255, 200);
const QColor kSelFillColor(0, 120, 215, 90);

// A locked prefix's text: readable, but plainly not part of what is
// being edited.
const QColor kLockedTextColor(128, 128, 128);

bool isWordChar(QChar c) {
  return c.isLetterOrNumber() || c == QLatin1Char('_');
}

// Qt 6's size() returns qsizetype (64-bit even on this 32-bit build),
// while every caret index here is a plain int -- these keep the casts
// in one place instead of scattering static_cast<int> through the
// indexing code.
int strLen(const QString &str) { return static_cast<int>(str.size()); }

template <typename T> int listLen(const T &list) {
  return static_cast<int>(list.size());
}

} // namespace

SchEditText::SchEditText(const SchEditTextCtx *ctx, const SchTextEditInfo &info,
                         QGraphicsItem *parent)
    : QGraphicsItem(parent), ctx(ctx), text_(info.text), color(info.color),
      anchor(info.anchor), fontPixelSize(info.fontPixelSize),
      alignH(info.alignH), alignV(info.alignV) {
  // The schematic's own font, as the element draws with -- see
  // fontAtPixelSize(). (It was the application's default family until
  // 2026-10-04.)
  if (fontPixelSize > 0.0) font = fontAtPixelSize(fontPixelSize);

  // pos() is the element's own anchor point, and the (1,-1) scale
  // counteracts SchView's view-level Y-flip -- see the coordinate-frame
  // note in the header. Everything below works in the resulting local,
  // anchor-relative, Y-down frame.
  setPos(anchor.x, anchor.y);
  setTransform(QTransform::fromScale(1.0, -1.0));
  setZValue(kZValue);

  // Overbars as BARS, unless Raw Attributes is on -- then the markers
  // are characters like any other. The locked prefix is counted in raw
  // characters, so it is recounted in displayed ones.
  barMode = !SchRawText::enabled;

  int locked = qBound(0, info.lockedPrefix, strLen(text_));
  if (barMode) {
    const OverbarText split = splitOverbars(text_);
    locked                  = strLen(splitOverbars(text_.left(locked)).text);
    text_                   = split.text;
    bars                    = split.bars;
  } else {
    bars = QList<bool>(text_.size(), false);
  }

  lockLen   = qBound(0, locked, strLen(text_));
  caret     = strLen(text_);
  selAnchor = caret;

  rebuildAnchors();

  history.append(captureState()); // the state undo/Escape returns to
}

SchEditText::~SchEditText() = default;

void SchEditText::setFontPixelSize(double pixelSize) {
  if (pixelSize <= 0.0) return;

  prepareGeometryChange();

  fontPixelSize = pixelSize;
  font          = fontAtPixelSize(pixelSize);

  // The caret and selection are indices into the text, so they survive
  // a font change untouched; only the geometry has to be redone --
  // which is exactly what setCenteredBox() does after its own change.
  afterGeometryChange();
  update();
}

void SchEditText::setShownAlign(int shownH, int shownV) {
  prepareGeometryChange();
  shownBox    = true;
  shownAlignH = shownH;
  shownAlignV = shownV;
  afterGeometryChange();
}

SchTextEditInfo SchEditText::editedInfo() const {
  // RAW, markers restored, and the locked prefix counted in raw
  // characters again.
  SchTextEditInfo info;
  info.text          = barMode ? joinOverbars(text_, bars) : text_;
  info.anchor        = anchor;
  info.color         = color;
  info.fontPixelSize = fontPixelSize;
  info.alignH        = alignH;
  info.alignV        = alignV;
  info.lockedPrefix =
      barMode ? strLen(joinOverbars(text_.left(lockLen), bars.mid(0, lockLen)))
              : lockLen;
  return info;
}

int SchEditText::editable(int index) const {
  return qBound(lockLen, index, strLen(text_));
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

QStringList SchEditText::textLines() const {
  QStringList lines = text_.split(QLatin1Char('\n'));
  if (lines.isEmpty()) lines.append(QString());
  return lines;
}

SchEditText::Layout SchEditText::layout() const {
  const QFontMetricsF fm(font);

  // All of the actual arithmetic lives in layoutTextBlock() so that the
  // items rendering this same text lay it out identically -- see the
  // note there. The minimum width keeps an empty buffer's box wide
  // enough to hold a caret instead of collapsing to nothing.
  // A label's box hangs by the alignment it shows (setShownAlign()), not
  // its record's, until the anchor is changed.
  const int boxAlignH = shownBox ? shownAlignH : alignH;
  const int boxAlignV = shownBox ? shownAlignV : alignV;

  const TextBlockLayout block = layoutTextBlock(
      fm, text_, boxAlignH, boxAlignV, fm.horizontalAdvance(QChar(u'n')));

  Layout lay;
  lay.box        = block.box;
  lay.lineHeight = block.lineHeight;
  lay.padding    = textBoxPadding(fm);
  for (int i = 0; i < listLen(block.lines); ++i) {
    LineLayout line;
    line.text     = block.lines[i];
    line.rect     = block.lineRects[i];
    line.baseline = block.baselines[i];
    lay.lines.append(line);
  }

  return lay;
}

QRectF SchEditText::boundingRect() const {
  const Layout lay = layout();
  // Slack for the outline, the caret at the far right edge, and Qt's
  // dirty-region repainting -- the same reasoning as toGenerousRect()'s
  // margin, but proportional to the font here since this box is always
  // text-sized.
  const double margin = lay.lineHeight * 0.25 + 1.0;
  return lay.outerBox().adjusted(-margin, -margin, margin, margin);
}

bool SchEditText::containsScenePos(const QPointF &scenePos) const {
  return boxRect().contains(mapFromScene(scenePos));
}

// ---------------------------------------------------------------------------
// Caret <-> geometry
// ---------------------------------------------------------------------------

int SchEditText::lineStartIndex(int line) const {
  const QStringList lines = textLines();
  int               index = 0;
  for (int i = 0; i < line && i < listLen(lines); ++i)
    index += strLen(lines[i]) + 1; // +1 for the newline itself
  return index;
}

int SchEditText::lineOfIndex(int index) const {
  index    = qBound(0, index, strLen(text_));
  int line = 0;
  for (int i = 0; i < index; ++i)
    if (text_.at(i) == QLatin1Char('\n')) ++line;
  return line;
}

int SchEditText::indexAt(const QPointF &scenePos) const {
  const Layout  lay   = layout();
  const QPointF local = mapFromScene(scenePos);

  int line = 0;
  if (lay.lineHeight > 0.0)
    line = static_cast<int>(
        std::floor((local.y() - lay.box.top()) / lay.lineHeight));
  line = qBound(0, line, listLen(lay.lines) - 1);

  const QFontMetricsF fm(font);
  const QString      &str = lay.lines[line].text;

  // Land on whichever character boundary the click is nearer to, so
  // clicking the right half of a glyph puts the caret after it (normal
  // text-editor behavior), not before it.
  int col = strLen(str);
  for (int i = 0; i < strLen(str); ++i) {
    const double left =
        lay.lines[line].rect.left() + fm.horizontalAdvance(str, i);
    const double right =
        lay.lines[line].rect.left() + fm.horizontalAdvance(str, i + 1);
    if (local.x() < (left + right) / 2.0) {
      col = i;
      break;
    }
  }

  return lineStartIndex(line) + col;
}

QPointF SchEditText::caretTopFor(int index) const {
  const Layout   lay  = layout();
  const int      line = qBound(0, lineOfIndex(index), listLen(lay.lines) - 1);
  const QString &str  = lay.lines[line].text;
  const int      col  = qBound(0, index - lineStartIndex(line), strLen(str));

  const QFontMetricsF fm(font);
  return QPointF(lay.lines[line].rect.left() + fm.horizontalAdvance(str, col),
                 lay.lines[line].rect.top());
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void SchEditText::paint(QPainter *painter, const QStyleOptionGraphicsItem *,
                        QWidget *) {
  const Layout lay = layout();

  QPen boxPen(kBoxOutlineColor);
  boxPen.setCosmetic(true); // constant 1px outline at any zoom
  painter->setPen(boxPen);
  // The visible frame carries padding so the text isn't flush against
  // it; the tight box underneath is what alignment and the anchor
  // points act on.
  painter->setBrush(kBoxFillColor);
  painter->drawRect(lay.outerBox());

  const QFontMetricsF fm(font);

  // Selection highlight, drawn under the text, clipped to each line's
  // own span of the selected range.
  if (hasSel()) {
    painter->setPen(Qt::NoPen);
    painter->setBrush(kSelFillColor);

    for (int i = 0; i < listLen(lay.lines); ++i) {
      const QString &str       = lay.lines[i].text;
      const int      lineStart = lineStartIndex(i);
      const int      startCol  = qBound(0, selStart() - lineStart, strLen(str));
      const int      endCol    = qBound(0, selEnd() - lineStart, strLen(str));
      if (startCol >= endCol) continue;

      const double lineLeft = lay.lines[i].rect.left();
      const double left     = lineLeft + fm.horizontalAdvance(str, startCol);
      const double right    = lineLeft + fm.horizontalAdvance(str, endCol);
      painter->drawRect(QRectF(left, lay.lines[i].rect.top(), right - left,
                               lay.lines[i].rect.height()));
    }
  }

  painter->setFont(font);
  painter->setPen(color);
  for (int i = 0; i < listLen(lay.lines); ++i) {
    const LineLayout &line = lay.lines[i];

    // Drawn from the baseline, not by handing the rect to drawText()
    // with Qt::AlignTop: that flag positions text by the font's own
    // ascent, which at our calibrated sizes is much taller than the
    // visible text -- it was what left a wide empty band above the
    // first line and pushed the last line's descenders out below the
    // box. Point-form drawText() also can't clip, so no flag is needed
    // to prevent truncation.
    //
    // A locked prefix is all on the first line -- a name has no line
    // break in it -- and is drawn dimmed, the rest after it.
    if (i == 0 && lockLen > 0) {
      const QString locked = line.text.left(lockLen);
      painter->setPen(kLockedTextColor);
      painter->drawText(QPointF(line.rect.left(), line.baseline), locked);
      painter->setPen(color);
      painter->drawText(
          QPointF(line.rect.left() + fm.horizontalAdvance(line.text, lockLen),
                  line.baseline),
          line.text.mid(lockLen));
    } else {
      painter->drawText(QPointF(line.rect.left(), line.baseline), line.text);
    }

    // The line's bars, as the element draws them: drawOverbars() takes
    // the RAW line, rebuilt here from the line's own flags.
    if (!barMode) continue;

    const QList<bool> lineBars = bars.mid(lineStartIndex(i), strLen(line.text));
    if (!lineBars.contains(true)) continue;

    drawOverbars(painter, fm, joinOverbars(line.text, lineBars), line.text,
                 line.rect.left(), line.baseline);
  }

  // Caret. Not blinking -- a blink timer would mean making this a
  // QObject (and therefore moc), which the whole design deliberately
  // avoids; a steady caret is unambiguous and costs nothing.
  const int caretLine = qBound(0, lineOfIndex(caret), listLen(lay.lines) - 1);
  const QPointF top   = caretTopFor(caret);
  QPen          caretPen(Qt::black);
  caretPen.setCosmetic(true);
  painter->setPen(caretPen);
  painter->drawLine(
      top, QPointF(top.x(), top.y() + lay.lines[caretLine].rect.height()));
}

// ---------------------------------------------------------------------------
// Editing
// ---------------------------------------------------------------------------

void SchEditText::replaceSel(const QString &inserted, ChangeKind kind,
                             bool discrete) {
  // Before the text changes, not after -- the box is sized from the
  // text, so this IS a geometry change. See SchItemBase.h.
  prepareGeometryChange();

  // Never into the locked prefix -- the caret and selection keep out of
  // it already; this is the last line of defence.
  const int start = editable(selStart());
  const int end   = editable(selEnd());

  // Markers in what goes in become bars; everything else goes in
  // unbarred. In Raw mode the markers are ordinary characters.
  OverbarText in;
  if (barMode) {
    in = splitOverbars(inserted);

    // Nothing left of it -- a lone marker typed: nothing to bar, and
    // not a reason to delete the selection either.
    if (in.text.isEmpty() && !inserted.isEmpty()) return;
  } else {
    in.text = inserted;
    in.bars = QList<bool>(inserted.size(), false);
  }

  text_.replace(start, end - start, in.text);
  bars.remove(start, end - start);
  for (int i = 0; i < strLen(in.text); ++i) bars.insert(start + i, in.bars[i]);

  caret     = start + strLen(in.text);
  selAnchor = caret;

  afterGeometryChange();
  recordChange(kind, discrete);
}

QString SchEditText::invertCase(const QString &text, int start, int end) {
  QString out = text;

  const int last = qMin(end, static_cast<int>(out.size()));
  for (int i = qMax(start, 0); i < last; ++i) {
    const QChar c = out.at(i);
    if (c.isLower()) out[i] = c.toUpper();
    else if (c.isUpper()) out[i] = c.toLower();
  }

  return out;
}

bool SchEditText::invertCaseInSel() {
  if (!hasSel()) return false;

  const QString inverted =
      invertCase(text_, editable(selStart()), editable(selEnd()));
  if (inverted == text_) return false;

  // Before the text changes -- the box is sized from it. See replaceSel().
  // The length is unchanged, so the selection stays on the same
  // characters as it is.
  prepareGeometryChange();
  text_ = inverted;
  afterGeometryChange();

  // A discrete step, as Invert OverBar is.
  recordChange(ChangeKind::Clipboard, /*discrete=*/true);
  return true;
}

bool SchEditText::invertOverbarsInSel() {
  if (!barMode || !hasSel()) return false;

  // Each selected character's bar flipped -- never a line break's. The
  // text, its width and the selection are all unchanged: a bar takes no
  // room.
  bool changed = false;
  for (int i = editable(selStart()); i < editable(selEnd()); ++i) {
    if (text_.at(i) == QLatin1Char('\n')) continue;
    bars[i] = !bars[i];
    changed = true;
  }

  if (!changed) return false;

  update();

  // A discrete step: one menu action, not something typing continues.
  recordChange(ChangeKind::Clipboard, /*discrete=*/true);
  return true;
}

SchEditText::EditState SchEditText::captureState() const {
  EditState state;
  state.text      = text_;
  state.bars      = bars;
  state.caret     = caret;
  state.selAnchor = selAnchor;
  state.anchor    = anchor;
  state.alignH    = alignH;
  state.alignV    = alignV;
  state.shown     = shownBox;
  return state;
}

void SchEditText::applyState(const EditState &state) {
  prepareGeometryChange();

  text_     = state.text;
  bars      = state.bars;
  caret     = state.caret;
  selAnchor = state.selAnchor;
  anchor    = state.anchor;
  alignH    = state.alignH;
  alignV    = state.alignV;

  // Hung by the label's shown alignment, if that is how this state had it.
  shownBox = state.shown;

  setPos(anchor.x, anchor.y);
  afterGeometryChange();
}

void SchEditText::recordChange(ChangeKind kind, bool discrete) {
  const EditState state = captureState();

  // Still inside a run of the same kind of change: overwrite the run's
  // entry rather than adding one, so the whole run undoes as a unit.
  if (groupOpen && !discrete && kind == groupKind) {
    history[historyNdx] = state;
    return;
  }

  // Any new change discards whatever was redoable, exactly as a normal
  // editor does -- there's no redoing a future you've diverged from.
  while (history.size() > historyNdx + 1) history.removeLast();

  history.append(state);
  ++historyNdx;

  if (history.size() > kMaxHistory) {
    history.removeFirst();
    --historyNdx;
  }

  groupKind = kind;
  groupOpen = !discrete;
}

void SchEditText::undoEdit() {
  if (!canUndoEdit()) return;

  --historyNdx;
  applyState(history[historyNdx]);
  endChangeGroup(); // typing after an undo starts its own step
}

void SchEditText::redoEdit() {
  if (!canRedoEdit()) return;

  ++historyNdx;
  applyState(history[historyNdx]);
  endChangeGroup();
}

void SchEditText::moveCaret(int index, bool extendSel) {
  caret = editable(index);
  if (!extendSel) selAnchor = caret;

  // Not a change in its own right, but it ends the current run: text
  // typed after moving the caret is a separate edit from text typed
  // before it.
  endChangeGroup();

  update(); // caret/selection only -- the box itself hasn't moved
}

bool SchEditText::clipboardHasText() {
  const QClipboard *clipboard = QGuiApplication::clipboard();
  return clipboard != nullptr && !clipboard->text().isEmpty();
}

void SchEditText::copyToClipboard() const {
  if (!hasSel()) return;

  QClipboard *clipboard = QGuiApplication::clipboard();
  if (clipboard == nullptr) return;

  // RAW, markers included, so a paste here -- into any text -- brings
  // the bars back. See replaceSel().
  const int start = selStart();
  const int count = selEnd() - selStart();
  clipboard->setText(
      barMode ? joinOverbars(text_.mid(start, count), bars.mid(start, count))
              : text_.mid(start, count));
}

void SchEditText::cutToClipboard() {
  if (!hasSel()) return;
  copyToClipboard();
  replaceSel(QString(), ChangeKind::Clipboard, /*discrete=*/true);
}

QString SchEditText::noSpaces(const QString &text) const {
  if (ctx == nullptr || !ctx->spacesToUnderscores()) return text;

  // Every kind of space: a tab or a non-breaking space pasted from
  // elsewhere would break the name just as a plain one would.
  QString out = text;
  for (QChar &ch : out)
    if (ch.isSpace()) ch = QLatin1Char('_');
  return out;
}

QString SchEditText::microTyped(const QString &typed) {
  if (!microLive || typed.size() != 1) return typed;

  const int     start  = editable(selStart());
  const int     end    = editable(selEnd());
  const QString before = text_.left(start) + typed;

  // The u typed.
  if (typed.at(0) == QLatin1Char('u') || typed.at(0) == QLatin1Char('U')) {
    const qsizetype at = before.size() - 1;
    if (onDirectiveLine(before, at) && sch::core::isMicroU(before, at))
      return QString(QChar(sch::core::kMicroSign));
    return typed;
  }

  // A digit or a point typed in front of a u: the u, as the text will be.
  if (end >= strLen(text_)) return typed;
  const QChar next = text_.at(end);
  if (next != QLatin1Char('u') && next != QLatin1Char('U')) return typed;

  const QString   after = before + text_.mid(end);
  const qsizetype at    = before.size();
  if (onDirectiveLine(after, at) && sch::core::isMicroU(after, at))
    text_[end] = QChar(sch::core::kMicroSign); // same length: bars unchanged
  return typed;
}

bool SchEditText::onDirectiveLine(const QString &text, qsizetype pos) const {
  const qsizetype lineStart =
      (pos > 0) ? text.lastIndexOf(QLatin1Char('\n'), pos - 1) + 1 : 0;
  for (qsizetype i = lineStart; i < text.size(); ++i) {
    const QChar ch = text.at(i);
    if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t')) continue;
    return ch == QLatin1Char('.');
  }
  return false;
}

void SchEditText::pasteFromClipboard() {
  const QClipboard *clipboard = QGuiApplication::clipboard();
  if (clipboard == nullptr) return;

  QString pasted = clipboard->text();
  if (pasted.isEmpty()) return;

  // Normalize whatever line endings the source used before deciding
  // what to do with them -- text copied from a Windows editor arrives
  // as CRLF, and a stray CR left in the buffer would be stored in the
  // file and rendered as a glyph.
  pasted.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
  pasted.replace(QLatin1Char('\r'), QLatin1Char('\n'));

  // Pasting multi-line text into a single-line element flattens to
  // spaces rather than silently truncating at the first break: losing
  // the layout is recoverable, losing the content isn't.
  if (ctx == nullptr || !ctx->allowsMultiLine())
    pasted.replace(QLatin1Char('\n'), QLatin1Char(' '));

  pasted = noSpaces(pasted);

  replaceSel(pasted, ChangeKind::Clipboard, /*discrete=*/true);
}

void SchEditText::selectAll() {
  selAnchor = lockLen;
  caret     = strLen(text_);
  endChangeGroup();
  update();
}

int SchEditText::prevWordBoundary(int index) const {
  int i = qBound(0, index, strLen(text_));
  while (i > 0 && !isWordChar(text_.at(i - 1))) --i;
  while (i > 0 && isWordChar(text_.at(i - 1))) --i;
  return i;
}

int SchEditText::nextWordBoundary(int index) const {
  int i = qBound(0, index, strLen(text_));
  while (i < strLen(text_) && !isWordChar(text_.at(i))) ++i;
  while (i < strLen(text_) && isWordChar(text_.at(i))) ++i;
  return i;
}

void SchEditText::afterGeometryChange() {
  rebuildAnchors();
  update();
}

int SchEditText::anchorAlignH(int index) {
  switch (index % 3) {
  case 0:
    return sch::core::kAlignHWest;
  case 1:
    return sch::core::kAlignHCenter;
  default:
    return sch::core::kAlignHEast;
  }
}

int SchEditText::anchorAlignV(int index) {
  switch (index / 3) {
  case 0:
    return sch::core::kAlignVNorth;
  case 1:
    return sch::core::kAlignVCenter;
  default:
    return sch::core::kAlignVSouth;
  }
}

namespace {
// The anchor grid's middle point: row 1, column 1 of 3 x 3.
constexpr int kCenterAnchor = 4;
} // namespace

QPointF SchEditText::anchorLocalPos(int index, const QRectF &box) const {
  double x = box.center().x(); // CENTER_H
  if (anchorAlignH(index) == sch::core::kAlignHWest) x = box.left();
  else if (anchorAlignH(index) == sch::core::kAlignHEast) x = box.right();

  // Local Y is DOWN here (the item's own (1,-1) scale), so NORTH is the
  // box's smaller-Y edge -- the same convention alignedRectForSize()
  // documents and uses.
  double y = box.center().y(); // CENTER_V
  if (anchorAlignV(index) == sch::core::kAlignVNorth) y = box.top();
  else if (anchorAlignV(index) == sch::core::kAlignVSouth) y = box.bottom();

  return QPointF(x, y);
}

int SchEditText::activeAnchorIndex() const {
  int col = 1; // CENTER_H, and the fallback for any unrecognized value
  if (alignH == sch::core::kAlignHWest) col = 0;
  else if (alignH == sch::core::kAlignHEast) col = 2;

  int row = 1; // CENTER_V
  if (alignV == sch::core::kAlignVNorth) row = 0;
  else if (alignV == sch::core::kAlignVSouth) row = 2;

  return row * 3 + col;
}

void SchEditText::reanchorTo(int index, bool confirmed) {
  if (index < 0 || index > 8) return;
  if (index == activeAnchorIndex()) return;

  // A pin label's CENTER hides it: asked about first, through the owner
  // (centerAnchorCb), which calls back here with `confirmed` once the
  // user agrees. Until then nothing changes.
  if (index == kCenterAnchor && !confirmed && ctx != nullptr &&
      ctx->centerAnchorHides()) {
    if (centerAnchorCb) centerAnchorCb();
    return;
  }

  // As QSpice does it: the ANCHOR POINT stays where it is and the TEXT
  // moves, to hang from it by the new alignment. Only the alignment is
  // edited -- an attribute's position and a pin label's offset are left
  // exactly as they were.
  //
  // Same ordering rule as replaceSel(): the alignment change relocates
  // the box within the item, so prepareGeometryChange() comes first.
  prepareGeometryChange();

  alignH = anchorAlignH(index);
  alignV = anchorAlignV(index);

  // A label's box now hangs from its true anchor by the new alignment.
  if (shownBox && hasLabelAnchor) {
    shownBox = false;
    anchor   = labelAnchor;
  }

  setPos(anchor.x, anchor.y);
  afterGeometryChange();
  recordChange(ChangeKind::Reanchor, /*discrete=*/true);
}

void SchEditText::acceptCenterAnchor() {
  reanchorTo(kCenterAnchor, /*confirmed=*/true);
}

void SchEditText::setLabelAnchor(const Point &sceneAnchor) {
  labelAnchor    = sceneAnchor;
  hasLabelAnchor = true;
}

bool SchEditText::handleAnchorClick(SchEditAnchor *clicked) {
  const int index = static_cast<int>(anchors.indexOf(clicked));
  if (index < 0) return false;

  // A single-anchor context has exactly one decoration and it's already
  // active, so this is a no-op there -- but still reports true, so the
  // click doesn't fall through and end the edit.
  reanchorTo(index);
  return true;
}

void SchEditText::rebuildAnchors() {
  // Anchor points sit on the TIGHT text box, not on the padded frame
  // drawn around it, so they read as slightly inset from the visible
  // box corners. That's deliberate: alignment in the file positions the
  // TEXT against pt1, so a decoration on a padded corner would claim
  // the anchor is somewhere the text will never actually be placed --
  // and reanchoring through it would walk the element by one padding
  // width every time. The active ring marks the real anchor point.
  //
  // Contexts that show the full grid get all nine points (4 corners, 4
  // edge midpoints, center); the rest get only the active one. The
  // active point always sits at the item's origin by construction --
  // it IS the alignment point -- while the other eight are box-relative
  // and therefore move every time the text grows or shrinks, which is
  // why this runs from afterGeometryChange().
  const bool fullGrid = (ctx != nullptr) && ctx->showsFullAnchorGrid();
  const int  wanted   = fullGrid ? 9 : 1;

  while (listLen(anchors) > wanted) delete anchors.takeLast();
  while (listLen(anchors) < wanted) anchors.append(new SchEditAnchor(this));

  if (!fullGrid) {
    anchors[0]->setActive(true);
    anchors[0]->setPos(0.0, 0.0);
    return;
  }

  const QRectF box    = layout().box;
  const int    active = activeAnchorIndex();

  for (int i = 0; i < wanted; ++i) {
    anchors[i]->setActive(i == active);
    anchors[i]->setPos(anchorLocalPos(i, box));
  }
}

// ---------------------------------------------------------------------------
// Keyboard
// ---------------------------------------------------------------------------

bool SchEditText::ownsKey(int key, Qt::KeyboardModifiers mods) {
  mods &= Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier |
          Qt::ShiftModifier;

  // Plain keys, with Shift or not: Typing, Enter, and moving the caret.
  if (!(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
    return true;

  if (mods == Qt::ControlModifier &&
      (key == Qt::Key_A || key == Qt::Key_M || key == Qt::Key_X ||
       key == Qt::Key_C || key == Qt::Key_V))
    return true;

  // By word, or to the start or end of the text.  Shift selects.
  if (mods != Qt::ControlModifier &&
      mods != (Qt::ControlModifier | Qt::ShiftModifier))
    return false;
  return key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Home ||
         key == Qt::Key_End;
}

SchEditText::KeyResult SchEditText::handleKeyPress(QKeyEvent *event) {
  const int                   key   = event->key();
  const Qt::KeyboardModifiers mods  = event->modifiers();
  const bool                  shift = mods.testFlag(Qt::ShiftModifier);
  const bool                  ctrl  = mods.testFlag(Qt::ControlModifier);

  if (key == Qt::Key_Escape) return KeyResult::Cancel;

  if (key == Qt::Key_Return || key == Qt::Key_Enter) {
    // Plain Enter always commits. Shift+Enter inserts a newline where
    // the context allows multi-line text, and does NOTHING where it
    // doesn't -- deliberately not falling through to commit, so a
    // stray Shift can't silently end an edit.
    if (!shift) return KeyResult::Commit;
    if (ctx != nullptr && ctx->allowsMultiLine())
      replaceSel(QStringLiteral("\n"), ChangeKind::Typing);
    return KeyResult::Handled;
  }

  // Ctrl+M: a line break, as QSpice's own editor takes it -- the same
  // rule as Shift+Enter.  MainWin keeps the keys of ownsKey() from
  // firing as shortcuts while text is being edited.
  if (ctrl && key == Qt::Key_M) {
    if (ctx != nullptr && ctx->allowsMultiLine())
      replaceSel(QStringLiteral("\n"), ChangeKind::Typing);
    return KeyResult::Handled;
  }

  if (ctrl && key == Qt::Key_A) {
    selectAll();
    return KeyResult::Handled;
  }

  // Ctrl+X, Ctrl+C, and Ctrl+V are the editor's own (ownsKey()), so
  // they come here whatever keys the Edit menu's commands have.  Those
  // commands, by their own keys, reach the editor too.
  if (ctrl && key == Qt::Key_X) {
    cutToClipboard();
    return KeyResult::Handled;
  }
  if (ctrl && key == Qt::Key_C) {
    copyToClipboard();
    return KeyResult::Handled;
  }
  if (ctrl && key == Qt::Key_V) {
    pasteFromClipboard();
    return KeyResult::Handled;
  }

  switch (key) {
  case Qt::Key_Left:
    // Without Shift, an existing selection collapses to its near end
    // rather than the caret stepping one further -- standard text-
    // editor behavior.
    if (!shift && hasSel()) moveCaret(selStart(), false);
    else moveCaret(ctrl ? prevWordBoundary(caret) : caret - 1, shift);
    return KeyResult::Handled;

  case Qt::Key_Right:
    if (!shift && hasSel()) moveCaret(selEnd(), false);
    else moveCaret(ctrl ? nextWordBoundary(caret) : caret + 1, shift);
    return KeyResult::Handled;

  case Qt::Key_Up:
  case Qt::Key_Down: {
    const QStringList lines = textLines();
    const int         line  = lineOfIndex(caret);
    const int         col   = caret - lineStartIndex(line);
    const int         targetLine =
        qBound(0, line + (key == Qt::Key_Up ? -1 : 1), listLen(lines) - 1);
    moveCaret(lineStartIndex(targetLine) + qMin(col, strLen(lines[targetLine])),
              shift);
    return KeyResult::Handled;
  }

  case Qt::Key_Home:
    moveCaret(ctrl ? 0 : lineStartIndex(lineOfIndex(caret)), shift);
    return KeyResult::Handled;

  case Qt::Key_End: {
    if (ctrl) {
      moveCaret(strLen(text_), shift);
      return KeyResult::Handled;
    }
    const int line = lineOfIndex(caret);
    moveCaret(lineStartIndex(line) + strLen(textLines()[line]), shift);
    return KeyResult::Handled;
  }

  case Qt::Key_Backspace:
    if (hasSel()) replaceSel(QString(), ChangeKind::Deleting);
    else if (caret > lockLen) {
      selAnchor = caret - 1;
      replaceSel(QString(), ChangeKind::Deleting);
    }
    return KeyResult::Handled;

  case Qt::Key_Delete:
    if (hasSel()) replaceSel(QString(), ChangeKind::Deleting);
    else if (caret < strLen(text_)) {
      selAnchor = caret + 1;
      replaceSel(QString(), ChangeKind::Deleting);
    }
    return KeyResult::Handled;

  default:
    break;
  }

  // Anything that produces a printable character types it. isPrint()
  // excludes control characters, so Ctrl-chords (Ctrl+C's \x03, and so
  // on) fall through to Ignored rather than inserting garbage -- and so
  // does Tab, which is reserved for the eventual move-between-sub-
  // elements behavior rather than being inserted as literal text.
  const QString typed = event->text();
  if (!typed.isEmpty() && typed.at(0).isPrint()) {
    replaceSel(microTyped(noSpaces(typed)), ChangeKind::Typing);
    return KeyResult::Handled;
  }

  return KeyResult::Ignored;
}

// ---------------------------------------------------------------------------
// Mouse
// ---------------------------------------------------------------------------

void SchEditText::beginMouseSelect(const QPointF &scenePos) {
  mouseSelecting = true;
  endChangeGroup();
  moveCaret(indexAt(scenePos), false);
}

void SchEditText::updtMouseSelect(const QPointF &scenePos) {
  if (!mouseSelecting) return;
  moveCaret(indexAt(scenePos), true);
}

void SchEditText::endMouseSelect() { mouseSelecting = false; }

void SchEditText::selectWordAt(const QPointF &scenePos) {
  // The press that preceded this double-click already started a
  // drag-selection; end it here, so a small mouse wobble before the
  // button comes up doesn't immediately undo the word selection.
  mouseSelecting = false;

  const int index = indexAt(scenePos);

  int start = editable(index);
  while (start > lockLen && isWordChar(text_.at(start - 1))) --start;
  int end = editable(index);
  while (end < strLen(text_) && isWordChar(text_.at(end))) ++end;

  // Clicking somewhere with no word under it (whitespace, punctuation)
  // just places the caret rather than selecting nothing at all.
  selAnchor = start;
  caret     = end;
  endChangeGroup();
  update();
}
