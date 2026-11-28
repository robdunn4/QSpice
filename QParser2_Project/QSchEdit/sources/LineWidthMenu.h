#pragma once

#include <QString>

#include <functional>

class QMenu;

// The Line Width and Line Style submenus' entries as EXAMPLES. For width: each
// row is a short line drawn at that width in the current line style, as
// QSpice's own list shows them, rather than the numbers 1-7.
//
// Rows, top to bottom: Default (width 0 -- drawn at CADlineWidth from the
// registry, which may be a half step such as 2.5, and labeled ON the
// line, the line left out behind the text), then widths 1 to 7. The
// row matching `currentWidth` is ticked; none is when it is -1 (a mixed
// selection). Every example is the same length: a pattern runs on to the
// right end and is cut there.
//
// `lineType` is the style to draw them in (0 solid ... 4 dash-dot-dot);
// -1 (mixed) draws solid. `apply` is called with the chosen width.
//
// The rows are widget actions, so this handles what QMenu does for
// ordinary entries: hover and keyboard highlight, Enter/Space/click to
// choose, and closing the whole menu chain afterwards.
namespace LineWidthMenu {

void addSamples(QMenu *menu, int currentWidth, int lineType,
                const QString &defaultLabel, std::function<void(int)> apply);

// The Line Style submenu the same way: the five styles QSpice offers (0
// solid, 1 dash, 2 dot, 3 dash-dot, 4 dash-dot-dot -- Windows' pen styles),
// each an example drawn at `lineWidth` (-1, mixed: Default). The row
// matching `currentType` is ticked; none when -1. `apply` is called with
// the chosen style.
void addStyleSamples(QMenu *menu, int currentType, int lineWidth,
                     std::function<void(int)> apply);

// How many line styles there are.
inline constexpr int kStyleCount = 5;

} // namespace LineWidthMenu
