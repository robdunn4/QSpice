<h1><img src="images/Editor_Blue_512.png" alt="QSchEdit icon" width="64" height="64" align="middle">&nbsp; The QSchEdit Project</h1>

QSchEdit is an alternate editor for QSpice schematics (`.qsch`) and symbols (`.qsym`). It reads and writes QSpice's own files and uses QSpice itself to netlist and simulate. It adds a more flexible editing interface on top.

The QSchEdit Project is a sub-project of The QParser2 Project. Its companion, The QSchView Project, is a read-only viewer, printer, and exporter.

> [!WARNING]
> **An early preview, not a release.** QSchEdit is raw and lightly tested. Files and features will change without warning. Because it writes QSpice files a bug could damage one. Keep backups and check important changes in QSpice. It is posted for early review and is not yet ready for real work.

**Independent and open source.** QSchEdit is independently developed, owned, and licensed by Robert Dunn. It is not made, endorsed, or supported by Skyworks or Qorvo. It is open source under the GNU General Public License version 3 (GPL-3.0) unless otherwise indicated.

<hr>

<p align="center">
  <a href="images/Main_Window.png"><img src="images/Main_Window.png" alt="A schematic open in QSchEdit after a simulation" height="160"></a>
  <a href="images/Dark_Theme.png"><img src="images/Dark_Theme.png" alt="The same schematic in the Dark theme" height="160"></a>
  <a href="images/BOM_Grouped.png"><img src="images/BOM_Grouped.png" alt="The grouped Interactive BOM" height="160"></a>
</p>
<p align="center">
  <a href="images/Symbol_Editor.png"><img src="images/Symbol_Editor.png" alt="Editing a symbol" height="160"></a>
  <a href="images/Auto_Symbol.png"><img src="images/Auto_Symbol.png" alt="Making a symbol for a SPICE model dropped on a schematic" height="160"></a>
  <a href="images/DLL_Ports.png"><img src="images/DLL_Ports.png" alt="A C-Block's port directions and the ports not yet set" height="160"></a>
</p>
<p align="center">
  <a href="images/Print_Preview.png"><img src="images/Print_Preview.png" alt="The Print dialog tiling a schematic over four pages" height="160"></a>
  <a href="images/Keyboard_Cheatsheet.png"><img src="images/Keyboard_Cheatsheet.png" alt="The Keyboard Cheatsheet in a browser" height="160"></a>
</p>

<hr>

<p align="center"><em>Click an image to see it full size.</em></p>

## Goals

- **Compatibility:** 100% compatibility with QSpice's schematic and symbol file formats. A file saved by QSchEdit should open in QSpice and the reverse.
- **QSpice underneath:** QSchEdit does not netlist or simulate by itself. It runs QSpice's own programs so a simulation gives the same results as in QSpice.
- **A better editor on top:** A more flexible way of working especially for C-Block (DLL) components, hierarchical designs, and printing.

## Highlights

**Editing**

- **Select, then act:** Build a selection by adding to it and removing from it before moving, copying, or deleting it. Wires on the moved parts stretch to follow.
- **Align and distribute:** Line up the selected components or space them evenly from the Edit menu or the Arrange toolbar.
- **Copy and paste with QSpice:** Parts copied in QSpice paste into QSchEdit and the reverse. Reference designators are renumbered only when they clash.
- **Symbols from SPICE models:** Paste or drop a `.model` or `.subckt` and QSchEdit offers to make a symbol for it like QSpice's Autogenerate Symbol.
- **Pictures:** Paste, drop, or insert pictures. SVG pictures stay vector drawings. BMP and TIFF pictures become much smaller PNGs. Tools > Compress Images shrinks the pictures already in a file.
- **Symbol editor:** The same tools and Symbol Properties for symbols. The Symbol & IP Browser previews each symbol and has a filter box for finding one by name.

**Working with the design**

- **Interactive BOM:** Every part in a table (grouped or not) with bulk editing of values. Save it as CSV or HTML.
- **Parent and child schematics:** Create a child schematic from a block and find the existing schematics that use one as a block.
- **C-Blocks:** Your choice of editor and compiler plus code generated from templates you can change. Ports not yet given a direction or type are marked on the schematic and checked before a run.
- **Simulation:** Run QSpice's simulator from the window and see its output in the Output pane. Fast Math is a setting that a schematic's own `.options fastmath` overrides. Options set more than once with different values are reported.
- **The netlist window** colors the netlist as QSpice does.
- **What's under the pointer:** The status bar names the wire and its net, the component and its description, or the pin and its net. After a simulation, operating-point values show in a tooltip.

**Your way of working**

- **Themes:** Light, Dark, and Print themes with their own colors and line widths. The screen can follow Windows' light or dark mode. QSchEdit's colors are its own. QSpice's settings are never changed.
- **Keyboard and mouse:** Your own shortcuts for any command (see [Your own keyboard](#your-own-keyboard)). Choose how the wheel zooms and scrolls, which way a selection band selects what it touches, and more.
- **Printing, PDF, and SVG:** The same as in QSchView. Print tiled or fit to a page with headers, footers, and a preview.
- **Help built in:** F1 opens the help page for the window, pane, or dialog in use. Help > Save Diagnostic Report gathers what's needed to report a problem.

See [Features](Features.md) for the full list and [Quick Start and Navigation](QuickStart_Navigation.md) for the mouse and keyboard.

## Your own keyboard

Every menu command can have shortcuts of your choosing: Up to two in schematics and two in symbols, set in Preferences > Keyboard Shortcuts. QSchEdit warns when a key is already in use or would stop a menu opening. Reset puts a command's keys back as shipped.

Help > Keyboard Cheatsheet shows the shortcuts in effect as a page in your browser, ready to print. A dot marks each one you have changed.

<p align="center">
  <a href="images/Keyboard_Cheatsheet.png"><img src="images/Keyboard_Cheatsheet.png" alt="The Keyboard Cheatsheet in a browser, grouped by menu" width="720"></a>
</p>

## Requirements

- 64-bit Windows 10 or later.
- QSpice installed (for its symbols and to netlist and simulate).

## Installing

1. Make an empty folder for QSchEdit (for example `C:\QSpiceTools\QSchEdit`).
2. Download the zip for the latest version from the [binaries](binaries) folder into that folder. Extract it and keep any sub-folders as they are.
3. Run `QSchEdit.exe`.

QSchEdit keeps its settings in `Documents\QSchEdit\Preferences` rather than beside the program. Its own folder need not be writable. The first time it starts, it takes your user symbol folders from QSpice. After that its settings are its own.

QSchEdit does not write to the Windows Registry. To remove it, delete its folder. To remove its settings too, delete `Documents\QSchEdit\Preferences`.

## Building from source

The [sources](sources) folder holds QSchEdit's sources and the shared libraries it uses. Building them needs Microsoft Visual Studio 2026 and Qt 6. QSchEdit is built with Qt 6.11.2 and MSVC for x64.

## License

QSchEdit is licensed under the [GNU General Public License version 3 (GPL-3.0)](https://www.gnu.org/licenses/gpl-3.0.html) unless otherwise indicated.

QSchEdit uses the Qt framework. Qt has its own licenses. The Qt libraries in the binaries zip are the unmodified open-source Qt 6.11.2 libraries used under the [GNU Lesser General Public License version 3 (LGPL-3.0)](https://www.gnu.org/licenses/lgpl-3.0.html). Qt sources and licensing details are available from [The Qt Company](https://www.qt.io/download-open-source). See also [Qt Licensing](https://doc.qt.io/qt-6/licensing.html).

## Support

QSchEdit is supported by its author rather than by Skyworks or Qorvo. Post questions and problem reports to @RDunn on the official [QSpice forum](https://forum.qorvo.com/c/qspice/9). Please include the QSchEdit version (Help > About) and the file involved if you can. Help > Save Diagnostic Report packages both, with the log of what QSchEdit was doing.

## Trademarks

QSPICE® is a registered trademark of Qorvo US, Inc., now part of Skyworks Solutions, Inc. Qorvo® and Skyworks® are trademarks of their owners. Other names are the trademarks of their owners.
