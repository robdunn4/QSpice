<h1><img src="images/TAE_Logo_Bordered.png" alt="Logo" width="64" height="64" align="absmiddle">&nbsp; QSpice<br><sub><sub>Information, tools, components, and documentation for the <a href="#trademarks">QSpice®</a> circuit simulator</sub></sub></h1>

This repository is about how QSpice works and how to make it do more. Much of the content focuses on C-Block (DLL) components. It has tutorials (the *C-Block Basics* series), code templates, debugging aids, and setup guides for the DMC, Microsoft Visual C++, and MinGW compilers and the Visual Studio and VS Code IDEs. It also contains:

* Reusable components and symbols: GPIO pins, WAV file input and output, SPI devices, a PID controller, and potentiometers.
* Tools that work with QSpice's own files: A C-Block code generator, a color theme manager, a file parser, a schematic viewer, and an alternate schematic and symbol editor.
* Microcontroller co-simulation: [Microchip](#trademarks) PIC, AVR, and dsPIC devices running real firmware inside QSpice simulations.

Sources, documentation, and demonstration schematics are included throughout.

*This is an independent and unofficial site. See [About This Repository](#about-this-repository).*

## Contents

* [Projects and Tools](#projects-and-tools)
* [C-Block Components](#c-block-components)
* [Documentation and Setup](#documentation-and-setup)
* [Retired and On Hold](#retired-and-on-hold)
* [About This Repository](#about-this-repository)
* [Support](#support)
* [Links](#links)
* [Trademarks](#trademarks)

## Projects and Tools

<table>
<tr><th align="left">Project</th><th align="left">Description</th></tr>
<tr><td valign="top"><a href="./QMdbSim2_Project/">QMdbSim2 Project</a></td><td>Microchip microcontrollers (PIC, AVR, dsPIC) in QSpice simulations using Microchip's own simulator. Includes the QSymGen3 tool that generates device symbols, schematics, and DLL code.</td></tr>
<tr><td valign="top"><a href="./QParser2_Project/">QParser2 Project</a></td><td>A framework for reading and writing QSpice schematic and symbol files with unofficial file-format documentation. Several tools in this repository are built on it.</td></tr>
<tr><td valign="top">&emsp;<a href="./QParser2_Project/QSchEdit/">QSchEdit</a></td><td>An alternative QSpice schematic and symbol editor. This is a sub-project of The QParser2 Project. It is currently an early preview subject to major unannounced changes.</td></tr>
<tr><td valign="top">&emsp;<a href="./QParser2_Project/QSchView/">QSchView</a></td><td>A read-only QSpice schematic viewer, printer, and SVG exporter. The QSchView Project is a sub-project of The QParser2 Project.</td></tr>
<tr><td valign="top"><a href="./QCodeGen/">QCodeGen</a></td><td>An alternative to the QSpice C-Block code generator that uses user-defined templates and updates existing code without overwriting it.</td></tr>
<tr><td valign="top"><a href="./QColorPrefs/">QColorPrefs</a></td><td>A command-line utility to save, restore, and share QSpice color themes.</td></tr>
<tr><td valign="top"><a href="./QTcpServer_Project/">QTcpServer Project</a></td><td>A TCP-based client/server framework for C-Block components.</td></tr>
</table>

## C-Block Components

<table>
<tr><th align="left">Component</th><th align="left">Description</th></tr>
<tr><td valign="top"><a href="./GPIO/">GPIO Components</a></td><td>Symbols and a class for general-purpose I/O pins (microcontroller tri-state pins).</td></tr>
<tr><td valign="top"><a href="./WavIO/">WavIO Components</a></td><td>Read and write basic audio WAV files as simulation signals.</td></tr>
<tr><td valign="top"><a href="./SpiIO/">SpiIO Components</a></td><td>Custom SPI master and slave components with ADC, DAC, and potentiometer examples.</td></tr>
<tr><td valign="top"><a href="./SerialIO/">SerialIO Components</a></td><td>A proof-of-concept serial buffer. See SpiIO for the improved version.</td></tr>
<tr><td valign="top"><a href="./PID_Controller/">PID Controller Component</a></td><td>A discrete PID controller courtesy of @KSKelvin.</td></tr>
</table>

## Documentation and Setup

<table>
<tr><th align="left">Topic</th><th align="left">Description</th></tr>
<tr><td valign="top"><a href="./CBlock_Doc/">C-Block Documentation</a></td><td>The <i>C-Block Basics</i> series, C-Block templates for the DMC, MSVC, and MinGW compilers, and the DbgLog debugging class.</td></tr>
<tr><td valign="top"><a href="./QParser2_Project/Unofficial_Doc/">QSpice File Formats</a></td><td>Unofficial documentation of the schematic and symbol file formats.</td></tr>
<tr><td valign="top"><a href="./VSCode/">VS Code Configuration</a></td><td>Build tasks for developing C-Block components in VS Code with the DMC, MSVC, and MinGW compilers.</td></tr>
<tr><td valign="top"><a href="./MSVS/">Microsoft Visual Studio (MSVC) Configuration</a></td><td>A step-by-step guide to compiling and debugging C-Block components in Visual Studio.</td></tr>
<tr><td valign="top"><a href="README_DMC.md">Digital Mars (DMC) Compiler</a></td><td>Notes on the C/C++ compiler that ships with QSpice.</td></tr>
<tr><td valign="top"><a href="./Miscellany/">Miscellany</a></td><td>Odds and ends: Symbols, snippets, utilities, and tips.</td></tr>
</table>

## Retired and On Hold

<table>
<tr><th align="left">Project</th><th align="left">Status</th></tr>
<tr><td valign="top"><a href="./QMcServer_Project/">QMcServer Project</a></td><td>On hold. A proof-of-concept microcontroller simulation framework replaced by QMdbSim and QMdbSim2.</td></tr>
<tr><td valign="top"><a href="./QMdbSim_Project/">QMdbSim Project</a></td><td>Superseded by the QMdbSim2 Project.</td></tr>
</table>

## About This Repository

* This repository is not affiliated with, endorsed by, or supported by [Qorvo or Skyworks](#trademarks).
* What's here comes from public documentation, the QSpice forum, and my own experiments. Any of it could be incomplete or entirely incorrect, so use it at your own risk.
* Unless stated otherwise in a particular project, projects are open source under the [GNU General Public License v3.0](https://www.gnu.org/licenses/gpl-3.0.html).
* Some projects use other vendors' tools or libraries (named in each project's documentation). They are subject to their respective owners' license terms.

## Support

I support these projects myself on Qorvo's official [QSpice forum](https://forum.qorvo.com/c/qspice/) where you'll find me as @RDunn. Qorvo and Skyworks do not support them.

When you ask a question or report a problem, please include:

* A description of what you did, what you expected, and what happened instead.
* The project or tool name and version plus your QSpice version.
* Any error messages exactly as they appear.
* For C-Block code, the compiler you used.
* Example files that show the problem (schematics, symbols, and source code) cut down to as little as still shows it.

New forum members can't attach files at first. See [New User To Basic User (File Upload)](https://forum.qorvo.com/t/qspice-forum-new-user-to-basic-user-file-upload/24340) for how to get that permission.

## Links

**QSpice**

* [QSpice](https://www.qorvo.com/design-hub/design-tools/interactive/qspice) &mdash; Information and download.
* [Qorvo](https://www.qorvo.com/) &mdash; The Qorvo home page.
* [QSpice Forum](https://forum.qorvo.com/c/qspice/) &mdash; Qorvo's official QSpice support forum. You'll find me there as @RDunn.
* [Qorvo YouTube Channel](https://www.youtube.com/c/qorvo) &mdash; Videos including QSpice tutorials.
* [Digital Mars (DMC) Compiler](README_DMC.md) &mdash; Notes on the C/C++ compiler that ships with QSpice.

**Other Recommended Sites**

* QSpice Forum @KSKelvin's [GitHub repo](https://github.com/KSKelvin-Github/Qspice/).
* QSpice Forum @Mgyger's [GitLab repo](https://gitlab.com/mgyger/qspice-symbols/).
* QSpice Forum @physicboy's [GitHub repo](https://github.com/physicboy/QSPICE).
* Professor Marcos Alonso's [QSpice YouTube Channel](https://www.youtube.com/@MarcosAlonsoElectronics) and [GitHub repo](https://github.com/marcosalonsoelectronics/website).
* The PyQSPICE scripting tool [GitHub repo](https://github.com/Qorvo/PyQSPICE).

**Useful Forum Threads**

* [General Guide To Import A TI Spice Model](https://forum.qorvo.com/t/general-guide-to-import-a-ti-spice-model/23993) (KSKelvin).
* [New User To Basic User (File Upload)](https://forum.qorvo.com/t/qspice-forum-new-user-to-basic-user-file-upload/24340) (KSKelvin).

**Development Tools**

These are free tools used by projects in this repository. Each is subject to its owner's license terms.

* [Microsoft Visual Studio Community](https://visualstudio.microsoft.com/vs/community/) &mdash; The free edition of Visual Studio. Includes the Microsoft C/C++ compiler (MSVC) and a full debugger for C-Block DLLs.
* [Visual Studio Code](https://code.visualstudio.com/) &mdash; A free code editor. It has no compiler of its own, so pair it with MSVC, MinGW, or DMC (see [VS Code Configuration](./VSCode/)).
* [MSYS2](https://www.msys2.org/) &mdash; The easiest way to install the MinGW-w64 GNU compilers on Windows. QSpice C-Blocks need the 32-bit (mingw32) toolchain.
* [MinGW-w64](https://www.mingw-w64.org/) &mdash; The GNU C/C++ compilers for Windows.
* [Digital Mars](https://www.digitalmars.com/) &mdash; The DMC compiler that ships with QSpice (see the [DMC notes](README_DMC.md)).
* [Qt for Open Source Development](https://www.qt.io/download-open-source) &mdash; The free open-source edition of the Qt framework used by the GUI tools here.
* [Qt VS Tools](https://doc.qt.io/qtvstools/) &mdash; An extension that adds Qt support to Visual Studio.
* [MPLAB X IDE](https://www.microchip.com/mplab) &mdash; Microchip's free IDE and simulator used by the QMdbSim2 Project.
* [Eclipse Temurin](https://adoptium.net/) &mdash; Free Java builds. The QMdbSim2 Project needs a 32-bit Java 8.
* [Inkscape](https://inkscape.org/) &mdash; A free vector graphics editor for the SVG files that QSchView and QSchEdit export.

## Trademarks

* QSPICE is a registered trademark of Qorvo US, Inc., now part of Skyworks Solutions, Inc.
* Qorvo is a registered trademark of Qorvo US, Inc.
* Skyworks is a registered trademark of Skyworks Solutions, Inc.
* Microchip, MPLAB, PIC, AVR, and dsPIC are registered trademarks of Microchip Technology Incorporated.
* Qt is a registered trademark of The Qt Company Ltd. and its subsidiaries.
* Microsoft, Visual Studio, Visual C++, and Visual Studio Code are trademarks of the Microsoft group of companies.
* Java is a registered trademark of Oracle and/or its affiliates.
