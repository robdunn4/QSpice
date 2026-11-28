#pragma once

#include <QCursor>
#include <QPixmap>

class QFont;

// The pictures for placing a block's port and a component's attribute:
// the menu icons for Add Port and Add New Attribute, and the pointers
// shown while placing them. Painted, as the tool buttons are, so
// they follow the light or dark palette and scale to any size.
//
// No Q_OBJECT, so no moc.
namespace placeicons {

// Add Port: a pin's square marker on a short lead, `size` pixels.
QPixmap portButton(int size, bool dark);

// Add New Attribute: an "A" in a rounded box, `size` pixels.
QPixmap attrButton(int size, bool dark, const QFont &font);

// The pointer while placing an attribute: the arrow, with the "A" box at
// its lower right. Its hot spot is the arrow's tip. `ratio`: the
// screen's device pixel ratio, so it stays sharp when scaled.
QCursor attrCursor(double ratio, const QFont &font);

// The pointer while placing a port: the arrow, with a hollow pin square
// on a short lead at its lower right. Its hot spot is the arrow's tip.
QCursor pinCursor(double ratio);

} // namespace placeicons
