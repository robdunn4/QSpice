#pragma once
#include <QGraphicsItem>

// Anchor/alignment-point decoration shown during inline text editing:
// per spec, "a small circle, red fill, black border plus a slightly
// larger circle, black and unfilled" for the ACTIVE point. Inactive
// points draw the same red-filled circle WITHOUT the surrounding ring
// -- the ring alone marks which point is active.
//
// These are children of the SchEditText box and carry a positive
// zValue, so they paint after (and therefore over) the parent's own
// text and box -- including the center point, which sits in the middle
// of the text.
//
// Same rationale as SchEditHandle for ItemIgnoresTransformations: scene
// units span several orders of magnitude across a real schematic, so a
// fixed-scene-unit decoration size can't look right at every zoom level.
// With that flag set, this item's own coordinate system IS device
// pixels, while its POSITION still maps through the parent's transform
// -- which matters here, since the parent (SchEditText) carries a
// (1,-1) scale to counteract SchView's view-level Y-flip. Position
// follows the parent; the drawn circles stay upright and screen-sized.
class SchEditAnchor : public QGraphicsItem {
public:
  explicit SchEditAnchor(QGraphicsItem *parent = nullptr);

  bool isActive() const noexcept { return active; }
  void setActive(bool on);

  QRectF boundingRect() const override;
  void   paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

  // Device-pixel radii of the inner (filled) circle and the outer ring
  // drawn around the active point.
  static constexpr double kInnerRadius = 3.5;
  static constexpr double kOuterRadius = 6.5;

protected:
  bool active = false;
};
