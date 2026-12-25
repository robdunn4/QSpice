#include "SchItemRect.h"

#include "SchBoxFrame.h"
#include "SchPen.h"

#include <QBuffer>
#include <QByteArray>
#include <QDebug>
#include <QFile>
#include <QImageReader>
#include <QObject>
#include <QPaintEngine>
#include <QPainter>
#include <QPen>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>
#include <utility>

#include "RenderStyle.h"
#include "SchColorDecode.h"

namespace sch::render {

SchItemRect::SchItemRect(ItemRectPtr item, QGraphicsItem *parent)
    : SchItemBase(parent), item_(std::move(item)) {
  // Only truly top-level items are independently selectable/movable --
  // children of a SchItemComp (the leaf elements making up a symbol's
  // geometry) act as part of their parent component, not as independent
  // objects. Matches standard EDA convention: clicking or rubber-band-
  // selecting any part of a placed component selects/moves the whole
  // component, not one internal element.
  const bool topLevel = (parent == nullptr);
  setFlag(QGraphicsItem::ItemIsSelectable, topLevel);
  setFlag(QGraphicsItem::ItemIsMovable, topLevel);

  refreshDrawZ();
}

Rect SchItemRect::getRect() const noexcept {
  // The bounds of the shape AS DRAWN, which an odd rotation code tilts
  // -- so not simply the two corner points. Selection and repaint both
  // read this, and a shape drawn outside its own bounds smears when
  // dragged.
  const SchBoxFrame::Frame frame = boxFrame();

  if (!frame.tilted())
    return Rect(item_->pt1.getValue(), item_->pt2.getValue());

  const QRectF bounds = frame.sceneBounds();

  return Rect(Point(static_cast<int>(std::lround(bounds.left())),
                    static_cast<int>(std::lround(bounds.top()))),
              Point(static_cast<int>(std::lround(bounds.right())),
                    static_cast<int>(std::lround(bounds.bottom()))));
}

Point SchItemRect::getPosition() const noexcept {
  return item_->pt1.getValue();
}

void SchItemRect::moveTo(Point p) noexcept {
  prepareGeometryChange();
  const Point delta = p - getPosition();
  item_->pt1.setValue(item_->pt1.getValue() + delta);
  item_->pt2.setValue(item_->pt2.getValue() + delta);
}

QList<Point> SchItemRect::controlPoints() const {
  return {item_->pt1.getValue(), item_->pt2.getValue()};
}

void SchItemRect::setControlPoint(int index, Point p) {
  prepareGeometryChange();
  if (index == 0) item_->pt1.setValue(p);
  else if (index == 1) item_->pt2.setValue(p);
}

void SchItemRect::paint(QPainter *painter, const QStyleOptionGraphicsItem *,
                        QWidget *) {
  // Hidden with its pin (SchItemBase::hiddenByPin()).
  if (hiddenByPin()) return;

  // A hierarchical block is colored entirely from QSpice's
  // preferences, NOT from the record. CONFIRMED: the X1 block's rect
  // carries 0x4000000 for both line and fill -- the same fill value the
  // AnalogLatch body uses for yellow -- yet QSpice draws it gray with a
  // blue border. What distinguishes them is P9 (isHierarchicalBlock),
  // which ItemRect.h flags and which is 1 there and 0 on the latch.
  const bool hierarchical = item_->isHierarchicalBlock.getValue() != 0;

  const QColor lineColor = hierarchical
                               ? RenderStyle::current().hierarchicalBlock
                               : SchColorDecode::fromArgColor(
                                     item_->lineColor.getValue(),
                                     RenderStyle::current().graphicAnnotation);

  QPen pen =
      SchPen::forElement(painter, tint(lineColor), item_->lineWidth.getValue(),
                         item_->lineType.getValue());
  painter->setPen(pen);

  // An unstuffed component is drawn as an OUTLINE: its fills go
  // transparent rather than gray. A solid gray body would hide the
  // symbol's own shape, which is the thing the user still has to
  // recognize -- the graying says "not fitted", not "not there".
  //
  // An IMAGE fill draws the picture instead -- and NO outline: QSpice
  // draws none, whatever the record's line color, width and style say
  // (Robert, 2026.12.10).  Those stay in the record, unused.
  const bool withImage = !hierarchical && hasImage();

  if (isUnstuffed() || withImage) {
    painter->setBrush(Qt::NoBrush);
  } else {
    const QColor fill =
        hierarchical ? RenderStyle::current().hierarchicalFill
                     : SchColorDecode::fromArgFill(item_->fillColor.getValue(),
                                                   lineColor);
    painter->setBrush(tint(fill));
  }

  // elementRect(), NOT boundingRect(). This is the element's own
  // geometry; boundingRect() is the REPAINT region and carries
  // SchItemBase::kPaintSlack plus the children's extent.
  //
  // CONFIRMED regression: drawing boundingRect() here inflated every
  // rect and ellipse by a slack width on each side -- invisible on
  // large shapes, glaring on the thin 4-unit bars inside the V symbol,
  // which came out roughly ten times too thick. It also painted right
  // at the edge of the reported bounds, so the cosmetic pen spilled
  // past them and the drag smearing came straight back.
  // Drawn in the shape's OWN frame, which an odd rotation code tilts
  // 45 degrees -- see SchBoxFrame. An even code gives the identity
  // transform and the ordinary upright shape.
  const SchBoxFrame::Frame frame = boxFrame();

  painter->save();
  painter->translate(frame.center);
  painter->rotate(frame.degrees());

  if (withImage) drawImage(painter, frame.localRect());
  else painter->drawRect(frame.localRect());

  painter->restore();
}

SchItemBase::DrawKind SchItemRect::drawKind() const {
  return hasImage() ? DrawKind::ImageRect : DrawKind::Rect;
}

bool SchItemRect::hasImage() const {
  const int mode = SchColorDecode::colorMode(item_->fillColor.getValue());
  if (mode < 0x05 || mode > 0x0B) return false;
  return !item_->imageData.getValue().empty();
}

const QImage &SchItemRect::image() const {
  if (imageDecoded) return imageCache;
  imageDecoded = true;

  // Hex digits -> the image file's own bytes; the format is whatever
  // they say (BMP from a QSpice paste, PNG, JPEG...).
  const QByteArray bytes = imageBytes();
  imageCache             = QImage::fromData(bytes);

  // An SVG of QSchEdit's riding in the PNG: drawn instead, as vectors.
  const QByteArray svg = svgInPng(bytes);
  if (!svg.isEmpty()) {
    std::shared_ptr<QSvgRenderer> renderer =
        std::make_shared<QSvgRenderer>(svg);
    if (renderer->isValid()) svgCache = renderer;
  }

  if (imageCache.isNull() && svgCache == nullptr)
    qWarning() << "Rect image: could not decode" << bytes.size()
               << "bytes of image data";

  return imageCache;
}

QByteArray SchItemRect::imageBytes() const {
  return QByteArray::fromHex(
      QByteArray::fromStdString(item_->imageData.getValue()));
}

QSize SchItemRect::pictureSize() const {
  // From what image() has decoded already: A corner drag asks on every
  // move of the pointer.
  const QImage &img = image();
  if (svgCache != nullptr) {
    QSize size = svgCache->defaultSize();
    if (size.isEmpty()) size = svgCache->viewBoxF().size().toSize();
    if (!size.isEmpty()) return size;
  }
  return img.size();
}

QSize SchItemRect::shownSize() const {
  const QRectF rect = boxFrame().localRect();
  return QSize(
      std::max(1, static_cast<int>(std::lround(std::abs(rect.width())))),
      std::max(1, static_cast<int>(std::lround(std::abs(rect.height())))));
}

void SchItemRect::setImage(const QByteArray &fileBytes, Point pt2) {
  prepareGeometryChange();
  item_->imageData = ArgImage(fileBytes.toHex().toStdString());
  item_->pt2.setValue(pt2);

  imageCache    = QImage();
  svgCache      = nullptr;
  imageDecoded  = false;
  composedCache = QImage();
  refreshDrawZ(); // a picture or not decides where it draws
  update();
}

void SchItemRect::drawImage(QPainter *painter, const QRectF &rect) const {
  const QImage &img = image();
  if ((img.isNull() && svgCache == nullptr) || rect.isEmpty()) return;

  painter->save();

  // Faded with its pin, as the colors are (SchItemBase::tint()).
  if (fadedByPin()) painter->setOpacity(painter->opacity() * 0.35);

  // Image rows run DOWN; the view shows scene Y running UP. Flipped
  // about the rect's horizontal center line, the picture is upright.
  painter->translate(0.0, rect.top() + rect.bottom());
  painter->scale(1.0, -1.0);

  // QSpice's raster ops combine the picture with its CANVAS color only,
  // not with what is drawn beneath.  The result covers what is beneath
  // (Robert's ImageTests3, 2026-12-11).  So the result is worked out here
  // as a picture of its own and drawn as one: The same on screen, in
  // print, and in export.  0x05 SRCCOPY draws the picture as it is with
  // its transparency honored.
  const int mode = SchColorDecode::colorMode(item_->fillColor.getValue());
  if (mode >= 0x06 && mode <= 0x0B) {
    const QColor canvas =
        opCanvas.isValid() ? opCanvas : RenderStyle::current().background;
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(rect, composed(mode, canvas));
  } else if (svgCache != nullptr) {
    // The SVG, where there is one: vectors, at any zoom and in print.
    svgCache->render(painter, rect);
  } else {
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(rect, img);
  }

  painter->restore();
}

const QImage &SchItemRect::composed(int mode, const QColor &canvas) const {
  // An SVG drawn for it at the size shown -- four pixels per unit, as
  // print needs -- else the picture's own pixels.
  const QSize source =
      svgCache != nullptr
          ? QSize(std::min(kSvgMaxPixels, shownSize().width() * 4),
                  std::min(kSvgMaxPixels, shownSize().height() * 4))
          : imageCache.size();
  if (!composedCache.isNull() && composedMode == mode &&
      composedCanvas == canvas.rgb() && composedCache.size() == source)
    return composedCache;

  QImage picture;
  if (svgCache != nullptr) {
    picture = QImage(source, QImage::Format_ARGB32_Premultiplied);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHint(QPainter::Antialiasing);
    svgCache->render(&painter, QRectF(QPointF(0.0, 0.0), QSizeF(source)));
  } else {
    picture = imageCache;
  }

  // QSpice draws the colors stored, ignoring alpha: Not premultiplied,
  // so a clear pixel keeps its own color.
  picture      = picture.convertToFormat(QImage::Format_ARGB32);
  const QRgb d = canvas.rgb() & 0x00FFFFFFU;
  for (int y = 0; y < picture.height(); ++y) {
    QRgb *line = reinterpret_cast<QRgb *>(picture.scanLine(y));
    for (int x = 0; x < picture.width(); ++x) {
      const QRgb s   = line[x] & 0x00FFFFFFU;
      QRgb       out = s;
      switch (mode) {
      case 0x06:
        out = s | d;
        break; // SRCPAINT
      case 0x07:
        out = s & d;
        break; // SRCAND
      case 0x08:
        out = s ^ d;
        break; // SRCINVERT
      case 0x09:
        out = s & ~d;
        break; // SRCERASE
      case 0x0A:
        out = ~(s | d);
        break; // NOTSRCERASE
      case 0x0B:
        out = ~s | d;
        break; // MERGEPAINT
      default:
        break;
      }
      line[x] = 0xFF000000U | (out & 0x00FFFFFFU);
    }
  }

  composedCache  = picture;
  composedMode   = mode;
  composedCanvas = canvas.rgb();
  return composedCache;
}

ItemRectPtr SchItemRect::makeImageRecord(const QByteArray &fileBytes,
                                         QSize             pixels) {
  ItemRectPtr rec = ItemRect::makePtr();
  rec->imageData  = ArgImage(fileBytes.toHex().toStdString());

  rec->pt1.setValue(Point(0, 0));
  rec->pt2.setValue(
      Point(std::max(1, pixels.width()), std::max(1, pixels.height())));

  // As QSpice's own image rect: image fill SRCCOPY, a dotted outline in
  // the solid fill color.
  rec->lineColor.setValue(0x04000000);
  rec->lineType.setValue(2);
  rec->fillColor.setValue(0x05000000);
  return rec;
}

ItemRectPtr SchItemRect::makeImageRecord(const QImage &image) {
  QByteArray png;
  SchItemRect::writePng(image, png);

  // QSpice ignores transparency: Blended with its canvas color so it
  // shows the canvas where the picture is clear.
  if (hasTransparency(image)) {
    const QByteArray blended = blendedPng(png, matteColor());
    if (!blended.isEmpty()) png = blended;
  }
  return makeImageRecord(png, image.size());
}

bool SchItemRect::looksLikeSvg(const QByteArray &bytes) {
  // XML, perhaps after a byte-order mark, with an <svg element early on.
  const QByteArray head = bytes.left(4096).trimmed();
  if (!head.startsWith('<') && !head.startsWith("\xEF\xBB\xBF<")) return false;
  return head.contains("<svg");
}

bool SchItemRect::loadImageFile(const QString &path, QByteArray &fileBytes,
                                QSize &pixels, QString &error) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    error = file.errorString();
    return false;
  }
  const QByteArray bytes = file.readAll();

  if (path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive) ||
      looksLikeSvg(bytes)) {
    fileBytes = pngFromSvg(bytes, pixels);
    if (!fileBytes.isEmpty()) return true;
    error = QObject::tr("The SVG could not be drawn.");
    return false;
  }

  // Kept as they are, as QSpice keeps an imported picture: a JPEG stays
  // a JPEG.  Read only to check it is a picture, and for its size.
  const QImage image = QImage::fromData(bytes);
  if (image.isNull()) {
    error = QObject::tr("It is not a picture QSchEdit can read.");
    return false;
  }
  fileBytes = bytes;
  pixels    = image.size();

  // A PNG of QSchEdit's carrying an SVG: placed at the SVG's size, not
  // the larger one it was drawn at.
  const QByteArray svg = svgInPng(bytes);
  if (!svg.isEmpty()) {
    const QSize own = svgSize(svg);
    if (!own.isEmpty()) pixels = own;
  }

  // One whose SVG cannot be used -- not zlib data, or no SVG that can be
  // drawn -- is a plain PNG everywhere.  Said once, here, as it is placed
  // (Robert, 2026-12-18).
  if (hasSvgChunk(bytes) && (svg.isEmpty() || svgSize(svg).isEmpty()))
    qWarning().noquote() << "Picture" << path
                         << (svg.isEmpty()
                                 ? "carries an SVG that cannot be uncompressed;"
                                 : "carries an SVG that cannot be drawn;")
                         << "placed as a plain PNG";
  return true;
}

namespace {

// PNG's CRC-32, over a chunk's type and data.
quint32 pngCrc(const QByteArray &bytes) {
  static quint32 table[256] = {0};
  static bool    ready      = false;
  if (!ready) {
    for (quint32 n = 0; n < 256; ++n) {
      quint32 c = n;
      for (int k = 0; k < 8; ++k)
        c = (c & 1U) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
      table[n] = c;
    }
    ready = true;
  }

  quint32 crc = 0xFFFFFFFFU;
  for (const char ch : bytes)
    crc = table[(crc ^ static_cast<quint8>(ch)) & 0xFFU] ^ (crc >> 8);
  return crc ^ 0xFFFFFFFFU;
}

void appendBigEndian(QByteArray &out, quint32 value) {
  out.append(static_cast<char>((value >> 24) & 0xFFU));
  out.append(static_cast<char>((value >> 16) & 0xFFU));
  out.append(static_cast<char>((value >> 8) & 0xFFU));
  out.append(static_cast<char>(value & 0xFFU));
}

quint32 readBigEndian(const QByteArray &bytes, qsizetype at) {
  return (static_cast<quint32>(static_cast<quint8>(bytes.at(at))) << 24) |
         (static_cast<quint32>(static_cast<quint8>(bytes.at(at + 1))) << 16) |
         (static_cast<quint32>(static_cast<quint8>(bytes.at(at + 2))) << 8) |
         static_cast<quint32>(static_cast<quint8>(bytes.at(at + 3)));
}

const QByteArray kPngSignature("\x89PNG\r\n\x1a\n", 8);

} // namespace

namespace {

// A text chunk (tEXt or zTXt) in a PNG with this keyword: Its data after
// the keyword's zero byte, and the whole chunk's size (length, type,
// data, and CRC).  False if there is none.
bool findTextChunk(const QByteArray &png, const QByteArray &type,
                   const char *keyword, QByteArray &data, qsizetype &chunkSize,
                   qsizetype *offset = nullptr) {
  if (!png.startsWith(kPngSignature)) return false;

  const QByteArray key = QByteArray(keyword) + '\0';
  qsizetype        at  = 8;
  while (at + 12 <= png.size()) {
    const qsizetype  length    = readBigEndian(png, at);
    const QByteArray chunkType = png.mid(at + 4, 4);
    if (length < 0 || at + 12 + length > png.size()) break;
    if (chunkType == "IDAT" || chunkType == "IEND") break; // text comes first

    const QByteArray body = png.mid(at + 8, length);
    if (chunkType == type && body.startsWith(key)) {
      data      = body.mid(key.size());
      chunkSize = 12 + length;
      if (offset != nullptr) *offset = at;
      return true;
    }
    at += 12 + length;
  }
  return false;
}

// `png` with a chunk of `type` and `data` inserted right after IHDR,
// which PNG requires to come first.
QByteArray withChunk(QByteArray png, const QByteArray &type,
                     const QByteArray &data) {
  const QByteArray chunk = type + data;

  QByteArray framed;
  appendBigEndian(framed, static_cast<quint32>(data.size()));
  framed.append(chunk);
  appendBigEndian(framed, pngCrc(chunk));

  const qsizetype afterIhdr = 8 + 12 + readBigEndian(png, 8);
  png.insert(afterIhdr, framed);
  return png;
}

// The matte chunk's text: "#rrggbb".
QByteArray matteText(const QColor &matte) {
  return matte.name(QColor::HexRgb).toLatin1();
}

// `image` as PNG bytes with the matte recorded; empty on failure.
QByteArray savePng(const QImage &image, const QColor &matte) {
  QByteArray png;
  if (!SchItemRect::writePng(image, png) || !png.startsWith(kPngSignature))
    return QByteArray();
  return withChunk(png, "tEXt",
                   QByteArray(SchItemRect::kMatteChunkKey) + '\0' +
                       matteText(matte));
}

// At most kSvgMaxPixels on the longer side, proportions kept.
QSize capped(QSize size) {
  size = QSize(std::max(1, size.width()), std::max(1, size.height()));
  const int longer = std::max(size.width(), size.height());
  if (longer <= SchItemRect::kSvgMaxPixels) return size;

  const double scale = static_cast<double>(SchItemRect::kSvgMaxPixels) / longer;
  return QSize(
      std::max(1, static_cast<int>(std::lround(size.width() * scale))),
      std::max(1, static_cast<int>(std::lround(size.height() * scale))));
}

QColor &matteStore() {
  static QColor color = RenderStyle().background;
  return color;
}

} // namespace

QColor SchItemRect::matteColor() { return matteStore(); }

void SchItemRect::setMatteColor(const QColor &color) {
  if (color.isValid()) matteStore() = color;
}

namespace {

// Whether the <svg> element's width or height is given as 0 (any unit).
bool declaresZeroSize(const QByteArray &svg) {
  static const QRegularExpression kNumber(
      QStringLiteral("^\\s*[+]?(\\d*\\.?\\d+(?:[eE][-+]?\\d+)?)"));
  QXmlStreamReader xml(svg);
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml.name() != QLatin1String("svg")) return false;
    for (const char *name : {"width", "height"}) {
      const QString value =
          xml.attributes().value(QLatin1String(name)).toString();
      const QRegularExpressionMatch match = kNumber.match(value);
      if (match.hasMatch() && match.captured(1).toDouble() == 0.0) return true;
    }
    return false;
  }
  return false;
}

} // namespace

QSize SchItemRect::svgSize(const QByteArray &svg) {
  if (declaresZeroSize(svg)) return QSize();
  QSvgRenderer renderer(svg);
  if (!renderer.isValid()) return QSize();

  QSize size = renderer.defaultSize();
  if (size.isEmpty()) size = renderer.viewBoxF().size().toSize();
  return size;
}

QSize SchItemRect::pictureOwnSize(const QByteArray &bytes) {
  const QByteArray svg = svgInPng(bytes);
  if (!svg.isEmpty()) {
    const QSize own = svgSize(svg);
    if (!own.isEmpty()) return own;
  }

  // From the header, without decoding the whole picture.
  QBuffer buffer;
  buffer.setData(bytes);
  buffer.open(QIODevice::ReadOnly);
  return QImageReader(&buffer).size();
}

QSize SchItemRect::pngSize(const QByteArray &png) {
  if (!png.startsWith(kPngSignature) || png.size() < 24) return QSize();
  return QSize(static_cast<int>(readBigEndian(png, 16)),
               static_cast<int>(readBigEndian(png, 20)));
}

QColor SchItemRect::matteOf(const QByteArray &png) {
  QByteArray data;
  qsizetype  chunkSize = 0;
  if (!findTextChunk(png, "tEXt", kMatteChunkKey, data, chunkSize))
    return QColor();
  return QColor(QString::fromLatin1(data));
}

QImage SchItemRect::blendWithMatte(const QImage &image, const QColor &matte) {
  // Not premultiplied so a clear pixel's color is kept as written.
  QImage    out = image.convertToFormat(QImage::Format_ARGB32);
  const int mr  = matte.red();
  const int mg  = matte.green();
  const int mb  = matte.blue();

  for (int y = 0; y < out.height(); ++y) {
    QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
    for (int x = 0; x < out.width(); ++x) {
      const int a = qAlpha(line[x]);
      if (a == 255) continue;
      const int r = (qRed(line[x]) * a + mr * (255 - a) + 127) / 255;
      const int g = (qGreen(line[x]) * a + mg * (255 - a) + 127) / 255;
      const int b = (qBlue(line[x]) * a + mb * (255 - a) + 127) / 255;
      line[x]     = qRgba(r, g, b, a);
    }
  }
  return out;
}

QByteArray SchItemRect::blendedPng(const QByteArray &bytes,
                                   const QColor     &matte) {
  const QImage image = QImage::fromData(bytes);
  if (image.isNull()) return QByteArray();
  return savePng(blendWithMatte(image, matte), matte);
}

bool SchItemRect::hasTransparency(const QImage &image) {
  if (!image.hasAlphaChannel()) return false;

  const QImage argb = image.convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < argb.height(); ++y) {
    const QRgb *line = reinterpret_cast<const QRgb *>(argb.constScanLine(y));
    for (int x = 0; x < argb.width(); ++x)
      if (qAlpha(line[x]) != 255) return true;
  }
  return false;
}

QByteArray SchItemRect::toPng(const QByteArray &bytes) {
  if (!needsPng(bytes)) return QByteArray();
  const QImage image = QImage::fromData(bytes);
  if (image.isNull()) return QByteArray();

  QByteArray png;
  if (!writePng(image, png)) return QByteArray();
  return png;
}

bool SchItemRect::writePng(const QImage &image, QByteArray &png) {
  png.clear();
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);

  // Qt's PNG quality runs from 100, least compressed, to 0, most.
  constexpr int kSmallest = 0;
  return image.save(&buffer, "PNG", kSmallest);
}

QByteArray SchItemRect::recompressedPng(const QByteArray &png) {
  if (!png.startsWith(kPngSignature)) return QByteArray();
  const QImage image = QImage::fromData(png, "PNG");
  if (image.isNull()) return QByteArray();

  QByteArray out;
  if (!writePng(image, out) || !out.startsWith(kPngSignature))
    return QByteArray();

  // Our own records, which Qt does not carry across.
  const QColor matte = matteOf(png);
  if (matte.isValid())
    out = withChunk(out, "tEXt",
                    QByteArray(kMatteChunkKey) + '\0' + matteText(matte));

  QByteArray svgData;
  qsizetype  svgChunk = 0;
  if (findTextChunk(png, "zTXt", kSvgChunkKey, svgData, svgChunk))
    out = withChunk(out, "zTXt", QByteArray(kSvgChunkKey) + '\0' + svgData);

  if (out.size() >= png.size()) return QByteArray();
  return out;
}

QByteArray SchItemRect::withoutSvg(const QByteArray &png) {
  QByteArray data;
  qsizetype  chunkSize = 0;
  qsizetype  offset    = 0;
  if (!findTextChunk(png, "zTXt", kSvgChunkKey, data, chunkSize, &offset))
    return QByteArray();

  QByteArray out = png;
  out.remove(offset, chunkSize);
  return out;
}

QByteArray SchItemRect::pngFromSvg(const QByteArray &svg, QSize &pixels) {
  const QSize size = svgSize(svg);
  if (size.isEmpty()) return QByteArray();
  pixels = size;
  return pngFromSvg(svg, size, matteColor());
}

QByteArray SchItemRect::pngFromSvg(const QByteArray &svg, QSize drawn,
                                   const QColor &matte) {
  QSvgRenderer renderer(svg);
  if (!renderer.isValid()) return QByteArray();

  // Stretched to the picture's shape as QSchEdit draws it.
  const QSize size = capped(drawn);
  QImage      image(size, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter, QRectF(QPointF(0.0, 0.0), QSizeF(size)));
  }

  QByteArray png = savePng(blendWithMatte(image, matte), matte);
  if (png.isEmpty()) return QByteArray();

  // The zTXt chunk: keyword, a zero byte, compression method 0 (zlib),
  // then the zlib stream -- qCompress()'s, less its 4-byte length.
  QByteArray data(kSvgChunkKey);
  data.append('\0');
  data.append('\0');
  data.append(qCompress(svg, 9).mid(4));
  return withChunk(png, "zTXt", data);
}

bool SchItemRect::hasSvgChunk(const QByteArray &png) {
  QByteArray data;
  qsizetype  chunkSize = 0;
  return findTextChunk(png, "zTXt", kSvgChunkKey, data, chunkSize);
}

QByteArray SchItemRect::svgInPng(const QByteArray &png) {
  QByteArray data;
  qsizetype  chunkSize = 0;
  if (!findTextChunk(png, "zTXt", kSvgChunkKey, data, chunkSize) ||
      data.isEmpty() || data.at(0) != '\0')
    return QByteArray();

  // qUncompress() wants the expected length first; a guess, which it
  // grows past if the SVG is bigger.
  const QByteArray stream = data.mid(1);
  QByteArray       sized;
  appendBigEndian(sized, static_cast<quint32>(std::min<qsizetype>(
                             stream.size() * 20, 64 * 1024 * 1024)));
  return qUncompress(sized + stream);
}

QByteArray SchItemRect::svgPngFor(const QByteArray &bytes, QSize shown) {
  const QByteArray svg = svgInPng(bytes);
  if (svg.isEmpty()) return QByteArray();

  const QSize  target = capped(shown);
  const QColor matte  = matteColor();
  const QColor had    = matteOf(bytes);
  if (pngSize(bytes) == target && had.isValid() && had.rgb() == matte.rgb())
    return QByteArray();
  return pngFromSvg(svg, target, matte);
}

bool SchItemRect::refreshSvgPng(ItemRect &record) {
  const QByteArray bytes = QByteArray::fromHex(
      QByteArray::fromStdString(record.imageData.getValue()));

  const Point              p1 = record.pt1.getValue();
  const Point              p2 = record.pt2.getValue();
  const SchBoxFrame::Frame frame =
      SchBoxFrame::frameFor(p1.x, p1.y, p2.x, p2.y, record.rotate.getValue());
  const QRectF rect = frame.localRect();
  const QSize  shown(
      std::max(1, static_cast<int>(std::lround(std::abs(rect.width())))),
      std::max(1, static_cast<int>(std::lround(std::abs(rect.height())))));

  const QByteArray fresh = svgPngFor(bytes, shown);
  if (fresh.isEmpty()) return false;
  record.imageData = ArgImage(fresh.toHex().toStdString());
  return true;
}

bool SchItemRect::convertToPng(ItemRect &record) {
  const QByteArray bytes = QByteArray::fromHex(
      QByteArray::fromStdString(record.imageData.getValue()));
  const QByteArray png = toPng(bytes);
  if (png.isEmpty()) return false;
  record.imageData = ArgImage(png.toHex().toStdString());
  return true;
}

SchItemRect::PictureFixes SchItemRect::fixPictures(const NodePtr &root,
                                                   bool           convert) {
  PictureFixes fixes;
  if (root == nullptr) return fixes;

  if (ItemRectPtr record = std::dynamic_pointer_cast<ItemRect>(root->item())) {
    const std::string &hex = record->imageData.getValue();
    if (!hex.empty()) {
      const QByteArray bytes =
          QByteArray::fromHex(QByteArray::fromStdString(hex));
      const Point   at = record->pt1.getValue();
      const QString where =
          QStringLiteral("Picture at (%1,%2):").arg(at.x).arg(at.y);
      const QByteArray svg = svgInPng(bytes);
      if (QImage::fromData(bytes).isNull()) {
        qWarning().noquote()
            << where
            << QStringLiteral("Its picture data cannot be read (%1 characters)")
                   .arg(hex.size());
        ++fixes.unreadable;
      } else if (hasSvgChunk(bytes) &&
                 (svg.isEmpty() || svgSize(svg).isEmpty())) {
        qWarning().noquote()
            << where << "Its SVG cannot be used; drawn from its PNG";
        ++fixes.unreadable;
      }
    }

    const qsizetype before = record->imageData.getValue().size() / 2;
    if (convert && convertToPng(*record)) {
      ++fixes.converted;
      fixes.bytesSaved += before - static_cast<qsizetype>(
                                       record->imageData.getValue().size() / 2);
    }
    if (refreshSvgPng(*record)) ++fixes.svgRedrawn;
  }

  for (const NodePtr &child : root->children()) {
    const PictureFixes more = fixPictures(child, convert);
    fixes.svgRedrawn += more.svgRedrawn;
    fixes.converted += more.converted;
    fixes.bytesSaved += more.bytesSaved;
    fixes.unreadable += more.unreadable;
  }
  return fixes;
}

SchItemRect::ImageInfo SchItemRect::imageInfo(const QByteArray &bytes) {
  ImageInfo info;
  info.bytes = bytes.size();

  QBuffer buffer;
  buffer.setData(bytes);
  buffer.open(QIODevice::ReadOnly);
  info.format =
      QString::fromLatin1(QImageReader::imageFormat(&buffer)).toUpper();

  const QImage image = QImage::fromData(bytes);
  if (!image.isNull()) {
    info.pixels      = image.size();
    info.depth       = image.depth();
    info.transparent = hasTransparency(image);
  }
  info.matte = matteOf(bytes);

  QByteArray data;
  qsizetype  chunkSize = 0;
  if (findTextChunk(bytes, "zTXt", kSvgChunkKey, data, chunkSize)) {
    const QByteArray svg = svgInPng(bytes);
    info.svgBytes        = svg.size();
    info.svgStoredBytes  = chunkSize;
    info.svgSize         = svgSize(svg);
  }
  return info;
}

QPainterPath SchItemRect::outlinePath() const {
  const SchBoxFrame::Frame frame = boxFrame();

  QPainterPath local;
  local.addRect(frame.localRect());
  return frame.toItem(local);
}

bool SchItemRect::interiorHollow() const {
  // A hierarchical block is filled from the preferences, not the record
  // -- see paint().
  if (item_->isHierarchicalBlock.getValue() == 0)
    return SchItemBase::interiorHollow();
  if (isUnstuffed()) return true;

  const QColor fill = RenderStyle::current().hierarchicalFill;
  return fill.alpha() == 0 ||
         fill.rgb() == RenderStyle::current().background.rgb();
}

} // namespace sch::render
