#pragma once

// The editor's modal TOOLS -- the things that are armed and then
// construct new elements, as opposed to the gestures that manipulate
// existing ones.
//
// A tool is modal in a way nothing else in this editor is: while one is
// armed, selection is suspended, clicks build geometry rather than
// picking things, and Escape belongs to the tool. That is deliberately
// separate from SchViewInteract::Target, which describes what the user
// has SELECTED. Mixing the two would put "am I in a tool?" checks
// through every selection path, which is exactly the guard-proliferation
// Target was introduced to stop.
//
// Only Wire exists so far. Lines, arcs, rectangles and symbol placement
// follow the same shape -- arm, collect points, preview, commit -- and
// should become members here rather than parallel mechanisms.
enum class SchTool {
  None,
  Wire,

  // Graphical annotation. Each collects a fixed number of points by
  // clicking, previewing the real element as it goes -- the preview IS
  // the finished element with provisional geometry, so what is on
  // screen while placing is exactly what gets committed.
  Line,
  Box,
  Ellipse,
  Coil,
  Zigzag,
  Arc3P,
  Arc4P,  // four clicks: two box corners, then the start and end rays
  BusTap, // drops a fixed-size tap per click; Ctrl+R/Ctrl+M turn it
  Triangle,

  // Text drops: one click places a record and opens the editor on it.
  // The two differ ONLY by the comment flag -- QSpice lists the
  // directive with the placement tools and the comment among the
  // graphical annotations, but they are the same operation on the same
  // record type.
  Text,
  Comment
};

// How many clicks a tool needs. Wire is open-ended (segments chain
// until the tool is disarmed) and is not listed here.
// Line is NOT here: like Wire, it is open-ended -- each click ends one
// segment and begins the next, until the tool is disarmed.
inline int schToolPointCount(SchTool tool) {
  switch (tool) {
  case SchTool::Box:
  case SchTool::Ellipse:
  case SchTool::Coil:
  case SchTool::Zigzag:
    return 2;

  case SchTool::Arc3P:
  case SchTool::Triangle:
    return 3;

  case SchTool::Arc4P:
    return 4;

  default:
    return 0;
  }
}
