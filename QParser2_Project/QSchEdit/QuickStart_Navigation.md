<h1><img src="images/Editor_Blue_512.png" alt="QSchEdit icon" width="64" height="64" align="middle">&nbsp; QSchEdit Quick Start and Navigation</h1>

The mouse and the keyboard, in brief. The keys are the defaults: change them in Preferences > Keyboard Shortcuts, where schematics and symbols each have their own set. See the [readme](readme.md) for everything else.

## Moving around

| Do this | To |
|---|---|
| Turn the mouse wheel | Zoom in or out about the pointer |
| Drag with the middle button | Pan |
| Ctrl+0 | Zoom to fit |
| Ctrl++ / Ctrl+- | Zoom in / out |
| Ctrl+G | Show or hide the grid |

## Selecting

QSchEdit selects first and acts second: selected items stay where they are until you move, copy, or delete them.

| Do this | To |
|---|---|
| Click an item | Select it alone. Click the same spot again to step through overlapping items |
| Click empty space | Clear the selection |
| Shift+click | Add an item to the selection |
| Alt+Shift+click | Remove an item from the selection |
| Drag **down** from empty space | Select everything the rectangle touches |
| Drag **up** from empty space | Select only what the rectangle fully encloses |
| Shift+drag / Alt+Shift+drag | Add or remove a rectangle's items |
| Alt+click | Pick from a list of everything under the pointer |

## Moving and changing

| Do this | To |
|---|---|
| Drag a selected item | Move the whole selection |
| Hold Shift while dragging | Move on the fine grid |
| Ctrl+drag on a wire | Add a corner to it |
| Double-click a text or label | Edit it in place |
| Right-click | Open the menu for what is under the pointer |
| Delete | Delete the selection |
| Ctrl+R / Ctrl+Shift+R | Rotate counterclockwise / clockwise |
| Ctrl+M | Mirror |
| ; | Switch a selected text between directive and comment |
| Ctrl+Z / Ctrl+Y | Undo / redo (the selection comes back too) |
| Ctrl+X / Ctrl+C / Ctrl+V | Cut / copy / paste |

## Placing

| Do this | To |
|---|---|
| A letter key, such as R, C, L, or V | Place that built-in component, as in QSpice |
| W | Draw wires |
| N | Add a net name |
| T or . | Add text (a SPICE directive) |
| Ctrl+H | Add a hierarchical entry |
| Ctrl+L / Ctrl+B / Ctrl+A / Ctrl+Shift+A / Ctrl+3 | Draw a line / box / arc / 4-point arc / triangle |
| Right-click, a click outside the drawing, or opening a menu | End the placement or tool |

**Drawing wires:** each click places a corner. **Escape** ends the wire and keeps the tool for the next one; with no wire started, it ends the tool. **Backspace** takes back the last corner.

**In the symbol editor,** also: **P** for a pin, **E** for an ellipse, and **Z** for a zigzag.

## Editing text

| Do this | To |
|---|---|
| Enter | Finish the edit |
| Shift+Enter or Ctrl+M | Start a new line, where the text allows one |
| Escape | Abandon the edit |
| Ctrl+Z / Ctrl+Y | Undo / redo within the edit |

## Files, simulation, and windows

| Do this | To |
|---|---|
| Ctrl+S / Ctrl+Shift+S | Save / save as |
| Ctrl+P | Print, with a preview |
| F5 | Run the simulation |
| F6 | Recompute the operating point |
| Ctrl+Shift+B | Open the Interactive BOM, or switch between it and the schematic |

## In the Interactive BOM

| Do this | To |
|---|---|
| Click the triangle | Show or hide a group's parts |
| Double-click a RefID | Select its parts in the schematic and zoom to them |
| Double-click a Value, F2, or type | Edit the value |
| Ctrl+C / Ctrl+V | Copy one cell / paste it into every selected Value cell |
| Ctrl+Z / Ctrl+Y | Undo / redo edits not yet applied |
| Apply / Discard | Send the edits to the schematic / drop them |
| Ctrl+F | Go to the filter |
| Click a column heading | Sort by it; click again to reverse |
