<h1><img src="images/Editor_Blue_512.png" alt="QSchEdit icon" width="64" height="64" align="middle">&nbsp; QSchEdit Features</h1>

QSchEdit is an early preview: everything here may change, and some of it is unfinished. See the [readme](readme.md) for the project's goals and status.

## Compatibility

- **QSpice's own files:** reads and writes `.qsch` and `.qsym` files in QSpice's format and encoding.
- **QSpice underneath:** netlists with QSpice's QUX.exe and simulates with QSPICE64.exe or QSPICE80.exe, then runs QPOST and opens QSpice's waveform viewer.
- **Problems shown, not hidden:** records out of place in a file are reported when it is opened, and malformed Programmable Attributes are shown as errors rather than quietly accepted.

## Selecting and editing

- **Select, then act:** a click, a rubber band, or both, adding to the selection and removing from it, before moving, copying, or deleting.
- **Rubber band by direction:** drag down to take everything touched; drag up to take only what is fully enclosed.
- **Undo and redo restore the selection** as well as the drawing.
- **Tools end cleanly:** a right-click, a click outside the drawing, or opening a menu ends a placement or tool.
- **Labels edited upright:** attribute labels are edited horizontally, even on rotated or mirrored parts.
- **Attribute Order:** reorder a component's attributes, in schematics as well as symbols.
- **The micro sign:** a typed `u` after a number becomes `µ`, as QSpice does it.
- **Revert** can itself be undone.

## Interactive BOM

- **Every part in a table:** RefID, Value, Type, Symbol, DNS, Jumper, other attributes, and library.
- **Grouping:** identical parts on one line, expanded to show each part; RefIDs shortened as R3-R5.
- **Bulk editing:** values edited, pasted into many cells, and checked before an Apply sends them to the schematic as one undo step.
- **Filtering and sorting:** wildcards or regular expressions, in one column or all; stable, multi-key sorting.
- **Linked to the schematic:** double-click a RefID to select its parts there and zoom to them.
- **Output:** copy, CSV for spreadsheets, or text.

## Hierarchy

- **Parent schematics found:** Open Parent Schematic lists the existing schematics that use the current one as a block, and still offers to create a new one.
- **Choose the kind first:** Add Hierarchical Entry asks for the kind of block (schematic, DLL, or other) before placing it.
- **Unsaved children included:** netlisting and simulating can include unsaved changes in child schematics open in other windows, saved first or from temporary copies.

## C-Blocks (DLL components)

- **Your editor:** Visual Studio Code, Visual Studio, or another, chosen in Preferences.
- **Your compiler:** Microsoft Visual C++, MinGW/GNU, or Digital Mars.
- **Code generation:** a C-Block's starting source written from templates you can read, change, and add to.
- **Stale DLL check:** before a simulation, an offer to recompile any C-Block whose source is newer than its DLL.

## Symbols

- **Programmable Attributes:** easier to set up in a symbol.
- **Symbol editor:** Pin Order, Associated Pin, and the Hierarchical Block toggle.

## Preferences

- **Keyboard shortcuts:** every menu command's key can be changed, with separate sets for schematics and symbols.
- **Colors and graphic defaults:** QSchEdit starts with QSpice's settings and follows them, but any can be overridden.
- **QSpice's settings left alone:** QSchEdit shadows QSpice's registry settings; it does not change them, or write to the registry at all.
- **Portable:** settings are kept in files beside the program.

## Several windows

- **One document per window,** as in QSpice.
- **Already open:** opening a file that is open in another window brings that window forward.
- **Shared settings:** changes to keys and colors in one window apply in all of them.

## Printing and export

- **Printing:** a live preview; fit to a page or print to scale across several; headers and footers; saved defaults.
- **PDF:** without a printer.
- **SVG:** layered, for Inkscape or another editor, with arcs and curves that stay smooth at any zoom.

## Not yet

- **The symbol editor is incomplete.**
- **Keyboard customization is only partly finished.**
- **Renumbering references** and printing the BOM are planned.
