# Maintaining the QSchView Help

QSchView's help is a set of HTML pages shown in the user's web browser. Help > QSchView Help, F1, and the Help button in each dialog open the page for where the user is. This document says how the pages are organized and how to keep them up to date.

## The files

In the QSchView project folder:

| File or folder | What it is | Edited by |
|---|---|---|
| `QSchView_Help\` | The help itself. Shipped beside `QSchView.exe`. | Hand, except `search.js` |
| `QSchView_Help\*.html` | One page per topic, plus `keywords.html` (the Index) and `search.html` (the Search page). | Hand |
| `QSchView_Help\toc.js` | The contents (left side of every page) and the Index entries. It also draws the bar at the top and runs the search. | Hand: The two lists at the top only |
| `QSchView_Help\help.css` | The look of every page, and what printing leaves out. | Hand |
| `QSchView_Help\images\` | The screenshots and the icon. | Hand |
| `QSchView_Help\search.js` | Every page's text, for the Search page. | `MakeHelpSearch.ps1`: Never by hand |
| `QSchView_Help.html` | Opens the help from Explorer: It only redirects to `QSchView_Help\index.html`. Shipped beside `QSchView.exe`. | Rarely |
| `MakeHelpSearch.ps1` | Writes `search.js` from the pages. Not shipped. | Rarely |
| `Maintaining_Help.md` | This document. Not shipped. | Hand |

In the code:

| Where | What |
|---|---|
| `ViewerWin::helpPage()` | Which page each help ID opens. |
| `sch::core::setHelpHandler()` | Set in `ViewerWin`'s constructor: How QSchView shows a page. Dialogs' Help buttons and F1 ask through it (SchCore's `SchHelpRequest.h`). |
| `setProperty(kHelpIdProperty, ...)` | A window's or dialog's help ID. QSchView's main window sets `main.window` in `ViewerWin`'s constructor; the shared print dialogs set theirs in SchOutput. |
| `ViewerPrefs::helpFolder()` | Where the help is: `QSchView_Help` in `programFolder()`. In a Debug build that is the project folder, so the help is used in place. |

## The build step

QSchView's Post-Build Event runs `MakeHelpSearch.ps1`, which rewrites `QSchView_Help\search.js` from the pages. In a Release build it then copies `QSchView_Help` and `QSchView_Help.html` beside the exe.

So `search.js` is current after every build. After editing pages without building, run it by hand from the QSchView folder:

```
powershell -NoProfile -ExecutionPolicy Bypass -File MakeHelpSearch.ps1
```

It prints the number of pages it read. `keywords.html` and `search.html` are left out of the search.

## Editing a page

1. Open the page in `QSchView_Help\` and edit the text inside `<main id="topic">`.
2. Save. Reload the page in the browser (F5) to see it.
3. Build QSchView, or run `MakeHelpSearch.ps1`, so the search finds the new text.

Keep to the help's text style: Text after a colon starts with a capital; bullet items start with a capital and end with a period; American spelling; the Oxford comma; no unnecessary commas.

Use only plain HTML: `h1` (one per page, the page's title), `h2` for sections, `p`, `ul`/`ol`, `table class="grid"`, `pre`, `b`, and links. The style sheet does the rest. A figure is written:

```html
<p class="fig"><img src="images/Name.png"><br><span class="cap">Caption.</span></p>
```

Images shrink to fit the page; give no width.

## Adding a page

1. Copy an existing page (one without tables or figures is easiest) to a new file in `QSchView_Help\`, for example `layers.html`. Use lower case and no spaces.
2. Change its `<title>` (keep the ` - QSchView Help` ending) and its `h1`, and replace the text inside `<main id="topic">`.
3. Add it to `HELP_CONTENTS` in `toc.js` where it belongs. An entry is `{ "title": "...", "file": "..." }`; one under another gets `"children": [ ... ]`.
4. Add any Index entries for it to `HELP_INDEX` in `toc.js`: `{ "term": "...", "file": "..." }`. The Index sorts them.
5. Link to it from related pages: `<a href="layers.html">Layers</a>`.
6. If a window or dialog should open it with F1, see "Help IDs" below.
7. Build, or run `MakeHelpSearch.ps1`.
8. Add the new file to the QSchView project (Help Files) so it shows in Solution Explorer. It isn't compiled.

## Removing or renaming a page

1. Delete or rename the file.
2. Fix `HELP_CONTENTS` and `HELP_INDEX` in `toc.js`.
3. Search the other pages for links to it (`href="oldname.html"`) and fix them.
4. Fix `ViewerWin::helpPage()` if it names the page.
5. Build, or run `MakeHelpSearch.ps1`.
6. In the Release folder, delete the old file by hand: The build copies files but never deletes them.

## Images

1. Save the image as PNG in `QSchView_Help\images\`. Name it for what it shows, for example `PrintDefaultsDlg.png`.
2. Use it with the figure markup above.
3. Add it to the QSchView project (Help Files\images) if you want it in Solution Explorer.

Screenshots are taken at the size they appear on screen; the page shrinks wide ones to fit.

## Help IDs (F1 and Help buttons)

A dialog's Help button opens the page for the dialog's help ID. F1 opens the page for where it is pressed: SchApp's `F1Filter` finds the help ID: In a dialog, the dialog's; otherwise the nearest one from the control with focus up to the main window. Both ask through `sch::core::requestHelp()`; `ViewerWin::helpPage()` turns the ID into a page. An unknown ID, or none, opens the start page (`index.html`).

| Help ID | Set by | Page |
|---|---|---|
| `main.window` | `ViewerWin` | `mainwindow.html` |
| `print.dialog` | SchOutput's Print dialog | `printing.html` |
| `print.defaults` | SchOutput's Printing Defaults dialog | `printdefaults.html` |
| `print.headerFooter` | SchOutput's Header and Footer dialog | `headerfooter.html` |

To give a new window, dialog, or pane its own page:

1. Choose an ID (lower case, dotted: `area.thing`).
2. Set it where the widget is made: `setProperty(sch::app::kHelpIdProperty, QStringLiteral("area.thing"));` (SchOutput, which cannot use SchApp, writes the property name: `setProperty("helpId", ...)`).
3. For a dialog, give it a Help button: In a `QDialogButtonBox`, add `QDialogButtonBox::Help` and call `sch::core::requestHelp(property("helpId").toString())` from `helpRequested`. Add the button only if `sch::core::helpAvailable()`, as the print dialogs do.
4. Add it to the table in `ViewerWin::helpPage()` with its page.
5. Add it to the table above.

The IDs of the shared dialogs are generic so that QSchEdit can map them to its own pages later.

F1 opens a page, not a section within it: Windows drops the `#section` part of an address it hands to the browser.

## Checking before a release

1. Build Release. The Post-Build Event refreshes `search.js` and copies the help beside the exe.
2. Open `QSchView_Help.html` from the Release folder in Explorer.
3. Click through the contents. Each page shows, with its own entry marked.
4. Open the Index and try a few entries.
5. Search for a word on a page you changed.
6. Print one page (Ctrl+P): Only the topic prints.
7. In QSchView, press F1 in the main window, and click Help in each print dialog.
8. Check that no page you removed is left in the Release folder.

## If the help moves back to a PDF or another format

The pages are ordinary HTML, so they convert well: Open each in a browser and print it to PDF, or paste them into a document. Only `ViewerWin::showHelp()` and `ViewerPrefs::helpFolder()` would change in the code.
