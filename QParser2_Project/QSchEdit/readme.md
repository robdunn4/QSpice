<h1><img src="images/Editor_Blue_512.png" alt="QSchEdit icon" width="64" height="64" align="middle">&nbsp; The QSchEdit Project</h1>

QSchEdit is an alternate editor for QSpice schematics (`.qsch`) and symbols (`.qsym`). It reads and writes QSpice's own files and uses QSpice itself to netlist and simulate. It adds a more flexible editing interface on top.

The QSchEdit Project is a sub-project of The QParser2 Project. Its companion, The QSchView Project, is a read-only viewer, printer, and exporter.

> [!WARNING]
> **An early preview, not a release.** QSchEdit is raw and lightly tested. Files and features will change without warning. Because it writes QSpice files a bug could damage one. Keep backups and check important changes in QSpice. It is posted for early review and is not yet ready for real work.

**Independent and open source.** QSchEdit is independently developed, owned, and licensed by Robert Dunn. It is not made, endorsed, or supported by Skyworks or Qorvo. It is open source under the GNU General Public License version 3 (GPL-3.0) unless otherwise indicated.

<hr>

<p align="center">
  <a href="images/Main_Window.png"><img src="images/Main_Window.png" alt="A schematic open in QSchEdit" height="160"></a>
  <a href="images/BOM_Grouped.png"><img src="images/BOM_Grouped.png" alt="The grouped Interactive BOM" height="160"></a>
  <a href="images/Selection.png"><img src="images/Selection.png" alt="A selection being built before it is moved" height="160"></a>
  <a href="images/Print_Preview.png"><img src="images/Print_Preview.png" alt="The Print dialog's preview" height="160"></a>
</p>

<hr>

<p align="center"><em>Click an image to see it full size.</em></p>

## Goals

- **Compatibility:** 100% compatibility with QSpice's schematic and symbol file formats. A file saved by QSchEdit should open in QSpice and the reverse.
- **QSpice underneath:** QSchEdit does not netlist or simulate by itself. It runs QSpice's own programs so a simulation gives the same results as in QSpice.
- **A better editor on top:** A more flexible way of working especially for C-Block (DLL) components, hierarchical designs, and printing.

## Highlights

- **Select, then act:** Build a selection by adding to it and removing from it before moving, copying, or deleting it.
- **Interactive BOM:** Every part in a table (grouped or not) with bulk editing of values.
- **Parent and child schematics:** Create a child schematic from a block and find the existing schematics that use one as a block.
- **C-Blocks:** Your choice of editor and compiler plus code generated from templates you can change.
- **Your own settings:** Keyboard shortcuts, colors, and graphic defaults. QSpice's registry settings are shadowed and never changed.
- **Printing, PDF, and SVG:** The same as in QSchView.

See [Features](Features.md) for the full list and [Quick Start and Navigation](QuickStart_Navigation.md) for the mouse and keyboard.

## Requirements

- 64-bit Windows 10 or later.
- QSpice installed (for its symbols and to netlist and simulate).

## Installing

1. Make an empty folder for QSchEdit somewhere you can write to (for example `C:\QSpiceTools\QSchEdit`). Avoid `C:\Program Files` because QSchEdit writes its settings beside the program.
2. Download the zip for the latest version from the [binaries](binaries) folder into that folder. Extract it and keep any sub-folders as they are.
3. Run `QSchEdit.exe`.

QSchEdit does not write to the Windows Registry. Delete its folder to remove it.

## Building from source

The [sources](sources) folder holds QSchEdit's sources and the shared libraries it uses. Building them needs Microsoft Visual Studio 2026 and Qt 6. QSchEdit is built with Qt 6.11.2 and MSVC for x64.

## License

QSchEdit is licensed under the [GNU General Public License version 3 (GPL-3.0)](https://www.gnu.org/licenses/gpl-3.0.html) unless otherwise indicated.

QSchEdit uses the Qt framework. Qt has its own licenses. The Qt libraries in the binaries zip are the unmodified open-source Qt 6.11.2 libraries used under the [GNU Lesser General Public License version 3 (LGPL-3.0)](https://www.gnu.org/licenses/lgpl-3.0.html). Qt sources and licensing details are available from [The Qt Company](https://www.qt.io/download-open-source). See also [Qt Licensing](https://doc.qt.io/qt-6/licensing.html).

## Support

QSchEdit is supported by its author rather than by Skyworks or Qorvo. Post questions and problem reports to @RDunn on the official [QSpice forum](https://forum.qorvo.com/c/qspice/9). Please include the QSchEdit version (Help > About) and the file involved if you can.

## Trademarks

QSPICE® is a registered trademark of Qorvo US, Inc., now part of Skyworks Solutions, Inc. Qorvo® and Skyworks® are trademarks of their owners. Other names are the trademarks of their owners.
