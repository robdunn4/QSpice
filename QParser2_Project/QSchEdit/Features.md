<h1><img src="images/Editor_Blue_512.png" alt="QSchEdit icon" width="64" height="64" align="middle">&nbsp; QSchEdit Features</h1>

QSchEdit is an early preview: Everything here may change and some of it is unfinished. See the [readme](readme.md) for the project's goals and status.

## Compatibility

- **QSpice's own files:** Reads and writes `.qsch` and `.qsym` files in QSpice's format and encoding.
- **QSpice underneath:** Netlists with QSpice's QUX.exe and simulates with QSPICE64.exe or QSPICE80.exe. It then runs QPOST and opens QSpice's waveform viewer.
- **Problems shown, not hidden:** Records out of place in a file are reported when it is opened. Malformed Programmable Attributes are shown as errors rather than quietly accepted.

## Selecting and editing

- **Select, then act:** Build a selection with clicks and rubber bands (adding and removing) before moving, copying, or deleting it.
- **Rubber band by direction:** Drag down to take everything touched; drag up to take only what is fully enclosed.
- **Undo and redo restore the selection** as well as the drawing.
- **Tools end cleanly:** A right-click, a click outside the drawing, or opening a menu ends a placement or tool.
- **Labels edited upright:** Attribute labels are edited horizontally even on rotated or mirrored parts.
- **Attribute Order:** Reorder a component's attributes in schematics as well as symbols.
- **The micro sign:** A typed `u` after a number becomes `µ` as it does in QSpice.
- **Revert** can itself be undone.

## Interactive BOM

- **Every part in a table:** RefID, Value, Type, Symbol, DNS, Jumper, other attributes, and library.
- **Grouping:** Identical parts on one line that expands to show each part. RefIDs are shortened to ranges such as R3-R5.
- **Bulk editing:** Values edited, pasted into many cells, and checked before an Apply sends them to the schematic as one undo step.
- **Filtering and sorting:** Wildcards or regular expressions in one column or all. Stable multi-key sorting.
- **Linked to the schematic:** Double-click a RefID to select its parts there and zoom to them.
- **Output:** Copy, CSV for spreadsheets, or text.

## Hierarchy

- **Parent schematics found:** Open Parent Schematic lists the existing schematics that use the current one as a block and still offers to create a new one.
- **Choose the kind first:** Add Hierarchical Entry asks for the kind of block (schematic, DLL, or other) before placing it.
- **Unsaved children included:** Netlisting and simulating can include unsaved changes in child schematics open in other windows. They are either saved first or used from temporary copies.

## C-Blocks (DLL components)

- **Your editor:** Visual Studio Code, Visual Studio, or another editor chosen in Preferences.
- **Your compiler:** Microsoft Visual C++, MinGW/GNU, or Digital Mars.
- **Code generation:** A C-Block's starting source written from templates you can read, change, and add to.
- **Stale DLL check:** Before a simulation QSchEdit offers to recompile any C-Block whose source is newer than its DLL.

## Symbols

- **Programmable Attributes:** Easier to set up in a symbol.
- **Symbol editor:** Pin Order, Associated Pin, and the Hierarchical Block toggle.

## Preferences

- **Keyboard shortcuts:** Every menu command's key can be changed. Schematics and symbols have separate sets.
- **Colors and graphic defaults:** QSchEdit starts with QSpice's settings and follows them, but any can be overridden.
- **QSpice's settings left alone:** QSchEdit shadows QSpice's registry settings. It does not change them or write to the registry at all.
- **Portable:** Settings are kept in files beside the program.

## Several windows

- **One document per window** as in QSpice.
- **Already open:** Opening a file that is open in another window brings that window forward.
- **Shared settings:** Changes to keys and colors in one window apply in all of them.

## Printing and export

- **Printing:** A live preview, fit to one page or print to scale across several, headers and footers, and saved defaults.
- **PDF:** Written directly without a printer.
- **SVG:** Layered for Inkscape or another editor with arcs and curves that stay smooth at any zoom.

## Not yet

- **The symbol editor is incomplete.**
- **Keyboard customization is only partly finished.**
- **Renumbering references** and printing the BOM are planned.
