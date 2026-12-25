#pragma once
#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QSize>
#include <QString>

#include <memory>

#include <ItemRect.h>
#include <ItemTree.h>

#include "SchBoxFrame.h"
#include "SchItemBase.h"

class QSvgRenderer;

namespace sch::render {

// A «rect» record -- and, when its fill is an IMAGE mode (0x05-0x0B) and
// it carries P11, a picture: an image FILE's bytes as one unbroken run of
// hex digits.  QSpice keeps those bytes exactly as they came -- a PNG or
// JPEG file it imported stays one, byte for byte, through every save;
// a picture pasted from the clipboard it stores as a 32-bit BMP.  The
// picture is stretched to fill the rectangle, so resizing the rect
// resizes it, and its resolution is not tied to its size on the sheet.
//
// QSchEdit's vector pictures ride along in that: an SVG is stored as a
// PNG drawn from it at a generous resolution -- what QSpice shows --
// with the SVG source itself in a compressed text chunk (zTXt, keyword
// kSvgChunkKey) that every other PNG reader skips.  Where the chunk is
// found the SVG is drawn instead, as vectors: sharp at any zoom, in
// print and in SVG export.  QSpice keeps the chunk (tested 2026.12.10:
// moved, resized and saved, the bytes came back identical).

class SchItemRect : public SchItemBase {
public:
  explicit SchItemRect(ItemRectPtr item, QGraphicsItem *parent = nullptr);

  Rect  getRect() const noexcept override;
  Point getPosition() const noexcept override;
  void  moveTo(Point p) noexcept override;

  // Its pin -- see SchItemBase::onDisabledPin().
  int assocPinIndex() const override { return item_->pinNdx.getValue(); }

  DrawKind drawKind() const override;

  QList<Point> controlPoints() const override;
  void         setControlPoint(int index, Point p) override;

  // The rotate code, as the element's orientation, so the editor's
  // turns and mirrors change it as QSpice does -- see
  // SchBoxFrame::codeAfterTurn(). The corners turn rigidly.
  int  orientCode() const override { return item_->rotate.getValue(); }
  void setOrientCode(int code) override {
    prepareGeometryChange(); // an odd code tilts the box
    item_->rotate.setValue(code);
    update();
  }
  int orientAfterTurn(bool ccw) const override {
    return SchBoxFrame::codeAfterTurn(orientCode(), ccw);
  }
  int orientAfterMirror() const override {
    return SchBoxFrame::codeAfterMirror(orientCode());
  }

  int  lineWidth() const override { return item_->lineWidth.getValue(); }
  void setLineWidth(int w) override {
    prepareGeometryChange();
    item_->lineWidth.setValue(w);
    update();
  }

  int  lineType() const override { return item_->lineType.getValue(); }
  void setLineType(int t) override {
    item_->lineType.setValue(t);
    update();
  }

  int  lineColorRaw() const override { return item_->lineColor.getValue(); }
  void setLineColorRaw(int raw) override {
    item_->lineColor.setValue(raw);
    update();
  }

  int  fillColorRaw() const override { return item_->fillColor.getValue(); }
  void setFillColorRaw(int raw) override {
    item_->fillColor.setValue(raw);
    refreshDrawZ(); // a picture or a box decides where it draws
    update();
  }

  // The fill mode says "image" and there is image data to draw.
  bool hasImage() const;

  // There is image data, whatever the fill mode: a picture, perhaps with
  // a color fill chosen in its place for now (Image Properties).
  bool hasImageData() const { return !item_->imageData.getValue().empty(); }

  // The picture's own size in pixels -- its proportions, which a corner
  // drag keeps -- or empty if it cannot be decoded.  For an SVG picture,
  // the SVG's own size, not its PNG's (pictureOwnSize()).
  QSize pictureSize() const;

  // A hierarchical block's box: colored from QSpice's Hierarchical Box and
  // Fill colors, not from the record (P9).
  bool isHierarchicalBlock() const {
    return item_->isHierarchicalBlock.getValue() != 0;
  }

  // Picking: the rectangle as drawn, and whether its inside counts --
  // see SchItemBase::hitLevel().
  QPainterPath outlinePath() const override;
  bool         interiorHollow() const override;

  // A new record holding `fileBytes` -- an image file's bytes, as they
  // are -- sized one unit per pixel of `pixels`, as QSpice places a
  // picture; its bottom-left corner at the origin.  As QSpice's own:
  // image fill SRCCOPY, a dotted outline in the solid fill color.
  static ItemRectPtr makeImageRecord(const QByteArray &fileBytes, QSize pixels);

  // A bitmap with no file behind it (a paste): stored as a PNG, which
  // QSpice reads, rather than QSpice's own 32-bit BMP -- a fraction of
  // the size.
  static ItemRectPtr makeImageRecord(const QImage &image);

  // An image file read for a record: its bytes as they are, or for an
  // SVG a PNG made from it (pngFromSvg()).  `pixels` is the size to
  // place it at.  False, with `error` saying why, if it is no picture.
  static bool loadImageFile(const QString &path, QByteArray &fileBytes,
                            QSize &pixels, QString &error);

  // An SVG as QSchEdit stores it: A PNG drawn from it at its own size,
  // with the SVG in a zTXt chunk.  `pixels` gets the SVG's own size --
  // the size to place it at.  Empty if `svg` cannot be drawn.
  static QByteArray pngFromSvg(const QByteArray &svg, QSize &pixels);

  // The same, drawn at `drawn` pixels -- one per unit of the size the
  // picture is shown at (Robert, 2026-12-11), the longer side at most
  // kSvgMaxPixels.  Blended with matteColor() (blendWithMatte()).
  static QByteArray pngFromSvg(const QByteArray &svg, QSize drawn,
                               const QColor &matte);

  // An SVG's own size: Its width and height, else its view box's.  Empty
  // for an SVG whose width or height is 0, which SVG draws as nothing
  // (Robert, 2026-12-18) -- Qt would size it to its contents.
  static QSize svgSize(const QByteArray &svg);

  // The size a picture's file is placed at: An SVG picture's SVG's own
  // size, else the picture's pixels.  Empty if it cannot be read.
  static QSize pictureOwnSize(const QByteArray &bytes);

  // A PNG's width and height from its header, without decoding it.
  static QSize pngSize(const QByteArray &png);

  // The color a PNG was blended with (blendWithMatte()), from its
  // "QSchEdit-Matte" text chunk; invalid if it has none.
  static QColor matteOf(const QByteArray &png);

  // QSpice draws a picture's colors and ignores its transparency
  // (Robert's test, 2026-12-11).  Each pixel's color is blended with
  // `matte` -- in practice QSpice's canvas color -- so QSpice shows the
  // canvas where the picture is clear.  Transparency is kept for
  // everything that honors it.
  static QImage blendWithMatte(const QImage &image, const QColor &matte);

  // A picture's file as a PNG blended with `matte`, recording the color
  // in a text chunk.  Empty if it cannot be read.
  static QByteArray blendedPng(const QByteArray &bytes, const QColor &matte);

  // Whether any pixel is less than opaque.
  static bool hasTransparency(const QImage &image);

  // The color to blend with: QSpice's canvas color.  Set by the program
  // from QSpice's settings; RenderStyle's default until then.
  static QColor matteColor();
  static void   setMatteColor(const QColor &color);

  // BMP, which QSpice stores for a pasted picture, and TIFF.  Both are
  // often uncompressed: As PNG the same pixels take a fraction of the
  // bytes.  QSpice draws PNG as well (Robert, 2026-12-11).
  static bool isBmp(const QByteArray &bytes) { return bytes.startsWith("BM"); }
  static bool isTiff(const QByteArray &bytes) {
    return bytes.startsWith(QByteArray("II*\0", 4)) ||
           bytes.startsWith(QByteArray("MM\0*", 4));
  }
  static bool needsPng(const QByteArray &bytes) {
    return isBmp(bytes) || isTiff(bytes);
  }

  // A BMP or TIFF as a PNG of the same pixels (a TIFF's first page), or
  // empty if it is neither or cannot be read.
  static QByteArray toPng(const QByteArray &bytes);

  // `image` as a PNG as small as Qt can make it: Every PNG QSchEdit
  // writes is (Robert, 2026-12-15).  False if it could not be written.
  static bool writePng(const QImage &image, QByteArray &png);

  // A PNG written again as small as Qt can make it (writePng()), with the
  // SVG and matte it records kept; empty if it is not a PNG, cannot be
  // read, or comes out no smaller.
  static QByteArray recompressedPng(const QByteArray &png);

  // A PNG without the SVG it hides (svgInPng()): QSpice shows the same,
  // but QSchEdit can no longer redraw the picture sharply at a new size.
  // Empty if it hides none.
  static QByteArray withoutSvg(const QByteArray &png);

  // For a record before it is drawn (a file just opened, records just
  // pasted): An SVG picture's PNG redrawn if it no longer matches the
  // size the picture is shown at or matteColor().  QSpice keeps the SVG
  // through a resize but stretches the old PNG.  True if it changed.
  static bool refreshSvgPng(ItemRect &record);

  // A BMP or TIFF picture converted to PNG.  True if it changed.
  static bool convertToPng(ItemRect &record);

  // What fixPictures() changed.  `bytesSaved` counts the pictures' file
  // bytes.  The schematic file holds twice that as hex.
  struct PictureFixes {
    int       svgRedrawn   = 0;
    int       converted    = 0; // BMP or TIFF to PNG
    qsizetype bytesSaved   = 0;
    int       unreadable   = 0; // picture data or its SVG unusable
  };

  // Every picture under `root`, embedded symbols included: SVG pictures'
  // PNGs refreshed (refreshSvgPng()), and with `convert` BMP and TIFF
  // pictures converted (convertToPng()).  A picture whose data cannot be
  // decoded, or whose SVG cannot be used, is logged with its position and
  // counted (Robert, 2026-12-19): The document still opens.
  static PictureFixes fixPictures(const NodePtr &root, bool convert);

  // An SVG picture's file with its PNG drawn for a picture shown at
  // `shown` units; empty if `bytes` is not an SVG picture or its PNG
  // already matches.
  static QByteArray svgPngFor(const QByteArray &bytes, QSize shown);

  // The size in units this picture is shown at in its own frame.
  QSize shownSize() const;

  // What Image Properties shows about a picture's file.
  struct ImageInfo {
    QString   format;          // "PNG", "BMP", "JPEG", ...; empty: unreadable
    QSize     pixels;          // as stored
    int       depth       = 0; // bits per pixel, as decoded
    bool      transparent = false; // any pixel less than opaque
    qsizetype bytes       = 0;     // the file
    QColor    matte;               // blendWithMatte()'s color, if recorded

    // An SVG picture only (svgBytes > 0).
    qsizetype svgBytes       = 0; // the SVG itself
    qsizetype svgStoredBytes = 0; // its chunk in the PNG, compressed
    QSize     svgSize;
  };
  static ImageInfo imageInfo(const QByteArray &bytes);

  // The SVG hidden in a PNG by pngFromSvg(), or empty.
  static QByteArray svgInPng(const QByteArray &png);

  // Whether a PNG carries pngFromSvg()'s SVG chunk, readable or not.
  static bool hasSvgChunk(const QByteArray &png);

  // Whether `bytes` look like SVG (XML naming an <svg element).
  static bool looksLikeSvg(const QByteArray &bytes);

  // The canvas a raster op combines a picture with: RenderStyle's
  // background unless set.  Printing without the background sets white
  // paper while it prints.
  static inline QColor opCanvas;

  static constexpr const char *kSvgChunkKey   = "QSchEdit-SVG";
  static constexpr const char *kMatteChunkKey = "QSchEdit-Matte";
  static constexpr int         kSvgMaxPixels  = 4000;

  // The picture's file bytes, as stored.
  QByteArray imageBytes() const;

  // A new picture in place of the old: `fileBytes`, with the corner
  // opposite the first moved to `pt2`.  For Replace Image's undo command.
  void setImage(const QByteArray &fileBytes, Point pt2);

  // The frame this shape draws in -- see SchBoxFrame. An odd code tilts
  // the shape 45 degrees.
  SchBoxFrame::Frame boxFrame() const {
    const Point p1 = item_->pt1.getValue();
    const Point p2 = item_->pt2.getValue();

    return SchBoxFrame::frameFor(p1.x, p1.y, p2.x, p2.y,
                                 item_->rotate.getValue());
  }

protected:
  void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
             QWidget *widget) override;

private:
  // The record's bitmap, decoded on first use, and kept until setImage()
  // gives it new data.  With it, the SVG it hides, if any (svgInPng()).
  const QImage &image() const;

  void drawImage(QPainter *painter, const QRectF &rect) const;

  // The picture combined with `canvas` by raster op `mode` (0x06 to
  // 0x0B), opaque; kept until the picture, the mode, or the canvas
  // changes.
  const QImage &composed(int mode, const QColor &canvas) const;

  ItemRectPtr item_;

  mutable QImage                        imageCache;
  mutable std::shared_ptr<QSvgRenderer> svgCache; // null: no SVG
  mutable bool                          imageDecoded = false;
  mutable QImage                        composedCache;
  mutable int                           composedMode   = 0;
  mutable QRgb                          composedCanvas = 0;
};

} // namespace sch::render
