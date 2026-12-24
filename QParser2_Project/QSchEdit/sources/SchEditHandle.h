#pragma once
#include <QGraphicsItem>

// Small, UI-only square shown during live-edit mode at one of the
// being-edited item's control points. Not model-backed and not part of
// the schematic itself -- purely a visual affordance the user drags to
// reshape the real item.
//
// Deliberately NOT draggable via QGraphicsItem's own ItemIsMovable
// mechanism: SchViewInteract drives the drag manually instead (mouse
// press/move/release, exactly like its existing move-drag and
// rubber-band logic), because that's what makes an Escape-to-cancel
// mid-drag possible -- Qt's built-in item-move mechanism has no
// equivalent "cancel and snap back" hook. SchEditHandle itself is
// therefore a dumb, static square; SchViewInteract calls setPos()
// directly as the user drags and as part of an Escape-triggered revert.
//
// Uses ItemIgnoresTransformations so the handle renders at a constant
// on-screen pixel size regardless of the view's current zoom level --
// scene units vary far too much in scale (from a handful of units for
// a small pin marker to thousands for a full schematic) for a
// fixed-scene-unit size to ever look right at every zoom level.
class SchEditHandle : public QGraphicsItem {
public:
  explicit SchEditHandle(QGraphicsItem *parent = nullptr);

  QRectF boundingRect() const override;
  void   paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;

  // Half-width of the square, in device pixels (thanks to
  // ItemIgnoresTransformations, this item's own coordinate system IS
  // device pixels regardless of view zoom).
  static constexpr double kHalfSize = 5.0;
};
