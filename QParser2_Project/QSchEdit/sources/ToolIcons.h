#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>

class QFont;

// The pictures for the DRAWING TOOLS and the common editing entries, in
// menus and on toolbars (Robert, 2026-11-20). Painted, as the placement
// tools' are (MainWin::createToolIcons(), PlaceIcons), so they follow the
// light or dark palette, scale to any size, and do not depend on a
// Windows icon theme -- which has none of these names.
//
// The shapes are drawn in the graphics annotation color, and a comment's
// "a" in the comment color, both from the color preferences; MainWin
// remakes them when those change. In a dark palette a color too dark to
// see on the menu is lightened (onMenu()).
//
// No Q_OBJECT, so no moc.
namespace arrange {
enum class Op;
}

namespace toolicons {

// A shape tool, as its element is drawn.
enum class Shape { Arc3P, Arc4P, Box, Coil, Ellipse, Line, Triangle, Zigzag };

// `color`, lightened where a dark menu would hide it.
QColor onMenu(const QColor &color, bool dark);

QPixmap shapeButton(Shape shape, int size, const QColor &color);

// Edit > Align and Distribute (Robert, 2026-12-24): Two or three blue boxes
// against the line they align on, or between the two lines they are distributed
// between.  The lines in `line`.
QPixmap arrangeButton(arrange::Op op, int size, const QColor &line, bool dark);

// Image: a framed picture -- a mountain and a sun.
QPixmap imageButton(int size, const QColor &frame, bool dark);

// Delete: a red X.
QPixmap deleteButton(int size, bool dark);

// Rotate: a circular arrow, counterclockwise or clockwise.
QPixmap rotateButton(int size, const QColor &color, bool clockwise);

// Mirror: a shape and its outline reflected across a dashed axis.
QPixmap mirrorButton(int size, const QColor &color);

// Font Size: a large and a small "A".
QPixmap fontSizeButton(int size, const QColor &color, const QFont &font);

// Invert OverBar: an "A" with a bar ABOVE it, as an inverted signal is
// written (Robert, 2026-12-13).  The theme's Underline icon, used before,
// drew the bar below.
QPixmap overbarButton(int size, const QColor &color, const QFont &font);

// Invert Case: "Aa".  Windows' icon theme has no such icon.
QPixmap invertCaseButton(int size, const QColor &color, const QFont &font);

// Text Color: an "A" over a colored bar.
QPixmap textColorButton(int size, const QColor &color, const QFont &font,
                        bool dark);

// File > New Schematic, New Symbol and New ASCII File, after QSpice's
// own (Robert, 2026-12-05); the Start a New File dialog shows them too.
// Schematic: three yellow boxes, outlined blue, joined by blue wires.
QPixmap newSchematicButton(int size, bool dark);

// Symbol: a blue AND gate's outline with two input pins and an output.
QPixmap newSymbolButton(int size, bool dark);

// ASCII File: a white page with a black border, a dog-ear, and three
// dashed lines of text.
QPixmap newAsciiButton(int size, bool dark);

// Font Size, Text Color, Invert OverBar, and Invert Case for the menus
// built outside MainWin -- the text and pin menus -- so every menu shows
// the same pictures. Set by MainWin; null until then.
const QIcon &fontSizeIcon();
const QIcon &textColorIcon();
const QIcon &overbarIcon();
const QIcon &invertCaseIcon();
void         setMenuIcons(const QIcon &fontSize, const QIcon &textColor,
                          const QIcon &overbar, const QIcon &invertCase);

} // namespace toolicons
