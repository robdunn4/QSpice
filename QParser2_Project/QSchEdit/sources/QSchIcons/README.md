# QSchIcons

The program icons for QSchEdit (the editor) and the planned print/export
tool, and the script that builds them.

## Contents

| File / folder | What it is |
|---|---|
| `build_icons.py` | Draws every icon and writes everything below. The design lives **in this script**, not in the SVG files. |
| `QSchIcons.svg` | All eight variants in one SVG (2 columns x 4 rows), each in a named group (`Editor_Blue`, `Editor_White`, `Export_Blue`, `Export_White`, `Generic_Blue`, `Generic_White`, `Simple_Blue`, `Simple_White`). For viewing and for Inkscape. |
| `svg\<Variant>.svg` | Each variant on its own, full detail, 256 x 256. |
| `ico\<Variant>.ico` | The Windows icons: 16, 20, 24, 32, 40, 48, 64, 96, 128 and 256 px in each file. |
| `IconPreview.png` | Every size of every variant, on light and on dark. |
| `IconPreview_Small.png` | 16, 20, 24 and 32 px, enlarged, to judge the pixels. |

The variants:

| Variant | Use |
|---|---|
| `Editor_Blue` | QSchEdit -- navy tile, white border, white Q and pencil |
| `Editor_White` | QSchEdit -- white tile, navy border, navy Q and pencil |
| `Export_Blue` | print/export tool -- navy tile, white border, page stack |
| `Export_White` | print/export tool -- white tile, navy border, page stack |
| `Generic_Blue` | the Q-transistor alone -- navy tile, white border |
| `Generic_White` | the Q-transistor alone -- white tile, navy border |
| `Simple_Blue` | a plain Q (no transistor) -- navy tile, white border |
| `Simple_White` | a plain Q (no transistor) -- white tile, navy border |

At **32 px and below**, every variant is drawn as the simple icon in its own
colours: the pencil, the page stack and the transistor's insides cannot be
made out that small. The cut-off is `SIMPLE_MAX` at the top of the script
(0 turns it off).

## What the script does

1. Builds each variant as SVG, in a 256 x 256 coordinate space, at **three
   detail levels** chosen by the target size:
   - **40 px and up** -- the full drawing: the transistor's base, collector,
     emitter and arrow; the pencil's three faces, grey band and eraser.
   - **32 px and below** -- every variant uses the simple drawing: a plain Q,
     sized for a comfortable margin inside the border, with a 1-pixel border
     and strokes in whole pixels (`SIMPLE_MAX`).
2. Renders each size to a PNG with a real SVG renderer -- never by shrinking
   a large bitmap, which is what makes small icons blurry.
3. Packs the ten sizes into one `.ico` per variant: 256 px stored as PNG,
   the rest as 32-bit bitmaps with transparency -- the standard layout,
   accepted by `rc.exe` and every Windows version since Vista.
4. Writes the SVGs and the preview sheets.

Nothing is read from disk; running it again produces identical files.

## Using it

### 1. Install Python (once)

Python 3.10 or later, from python.org (tick "Add python.exe to PATH" in
the installer). Check in a command prompt:

    python --version

### 2. Install the libraries (once)

    python -m pip install pillow

and **one** SVG renderer:

- **Inkscape** (easiest on Windows): install Inkscape 1.x from inkscape.org.
  The script finds it on PATH or in `C:\Program Files\Inkscape\bin\`.
  Nothing else to install. Slower (a few seconds per run).
- **or cairosvg**: `python -m pip install cairosvg`. Fast, but on Windows it
  also needs the Cairo DLLs (`libcairo-2.dll`), which pip does not install
  -- the usual source is the GTK for Windows runtime. If cairosvg is
  installed but Cairo is missing, the script notices and falls back to
  Inkscape.

### 3. Run it

From this folder:

    python build_icons.py

Output goes to `out\` beside the script:

    out\QSchIcons.svg
    out\svg\*.svg
    out\ico\*.ico
    out\png\*.png          (every size, as stored in the .ico)
    out\IconPreview.png
    out\IconPreview_Small.png

Options:

    python build_icons.py --out D:\somewhere     write there instead of out\
    python build_icons.py --renderer inkscape    force Inkscape (or: cairo, auto)
    python build_icons.py --no-preview           skip the preview sheets

### 4. Put the new icons into the program

Copy `out\ico\Editor_Blue.ico` (and/or `Editor_White.ico`) over the one in
`QSchEdit\icons\`, then **Rebuild** QSchEdit. A plain Build may not notice
that only the `.ico` changed.

## Changing the design

Everything is at the top of `build_icons.py`:

- **Colours** -- `NAVY`, `INK` (pencil outlines on navy), `WHITE`, `PALE`
  (back page), `GREY` (pencil band, and lead on navy).
- **Variants** -- the `VARIANTS` table: which colour goes where.
- **Sizes** -- `SIZES`; where the simple drawing takes over -- `SIMPLE_MAX`.
- **Shapes and positions** -- `body()`: one branch per variant kind (simple,
  generic, editor, export) and per detail level. Coordinates are in the 256-unit space.

After a change, run the script and look at both preview sheets --
especially `IconPreview_Small.png`, where small sizes go wrong first.

## How QSchEdit uses the icon

`QSchEdit.rc` holds one icon resource, **named** `IDI_ICON1`:

    IDI_ICON1   ICON   "icons\\Editor_Blue.ico"

That single line gives the `.exe` its icon in Explorer **and** gives every
Qt window its title-bar, taskbar and Alt-Tab icon: Qt looks for a resource
named exactly `IDI_ICON1` when it registers its window class. So no code
is needed.

Keep the name a **string**. If the resource editor adds
`#define IDI_ICON1 101` to `resource.h`, delete that line -- with it, the
`.exe` keeps its icon but the windows lose theirs.

The print/export tool will do the same with `Export_Blue.ico` (or
`Export_White.ico`) in its own `.rc`.
