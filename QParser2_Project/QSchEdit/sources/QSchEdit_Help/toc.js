// QSchEdit help: the contents and the index, shown on every page.
//
// Edit HELP_CONTENTS to add, remove or reorder topics, and HELP_INDEX for
// the Index page. Every page loads this file; it draws the bar at the top
// (search box, Index link) and the contents at the left, marking the page
// shown. A page opened on its own -- as F1 opens it -- looks the same.

const HELP_TITLE = "QSchEdit Help";

const HELP_CONTENTS = [
  {
    "title": "QSchEdit Help",
    "file": "index.html"
  },
  {
    "title": "Installing QSchEdit",
    "file": "installing.html"
  },
  {
    "title": "The Main Window",
    "file": "mainwindow.html",
    "children": [
      {
        "title": "Viewing and Zooming",
        "file": "viewing.html"
      }
    ]
  },
  {
    "title": "New, Open, and Save",
    "file": "files.html"
  },
  {
    "title": "Editing Schematics",
    "file": "schematic.html",
    "children": [
      {
        "title": "Placing Components",
        "file": "placing.html"
      },
      {
        "title": "Wires and Nets",
        "file": "wiring.html"
      },
      {
        "title": "Selecting, Moving, and Rotating",
        "file": "selecting.html"
      },
      {
        "title": "Copy, Paste, and Drop",
        "file": "clipboard.html"
      },
      {
        "title": "Text, Shapes, and Images",
        "file": "annotations.html"
      },
      {
        "title": "Component Properties",
        "file": "properties.html"
      },
      {
        "title": "Hierarchical Blocks",
        "file": "hierarchy.html"
      }
    ]
  },
  {
    "title": "The Symbol & IP Browser",
    "file": "browser.html"
  },
  {
    "title": "Editing Symbols",
    "file": "symbols.html",
    "children": [
      {
        "title": "Pins",
        "file": "pins.html"
      },
      {
        "title": "Symbol Properties",
        "file": "symprops.html"
      }
    ]
  },
  {
    "title": "Programmable Attributes and LOOKUP",
    "file": "progattr.html"
  },
  {
    "title": "Models and Library Files",
    "file": "models.html",
    "children": [
      {
        "title": "Symbols from SPICE Models",
        "file": "spicemodels.html"
      },
      {
        "title": "Library Files",
        "file": "libfiles.html"
      }
    ]
  },
  {
    "title": "C++ DLL Blocks",
    "file": "cblocks.html"
  },
  {
    "title": "Running Simulations",
    "file": "simulation.html",
    "children": [
      {
        "title": "Viewing the Netlist",
        "file": "netlist.html"
      },
      {
        "title": "Unsaved Changes and Hierarchy",
        "file": "unsaved.html"
      },
      {
        "title": "Operating Point and Probes",
        "file": "oppoint.html"
      }
    ]
  },
  {
    "title": "Interactive BOM",
    "file": "bom.html"
  },
  {
    "title": "QSpice Tools",
    "file": "qspicetools.html"
  },
  {
    "title": "Printing",
    "file": "printing.html",
    "children": [
      {
        "title": "Header and Footer",
        "file": "headerfooter.html"
      },
      {
        "title": "Printing Defaults",
        "file": "printdefaults.html"
      },
      {
        "title": "Exporting to SVG",
        "file": "svg.html"
      }
    ]
  },
  {
    "title": "Preferences",
    "file": "preferences.html",
    "children": [
      {
        "title": "Themes",
        "file": "colors.html"
      },
      {
        "title": "Keyboard Shortcuts",
        "file": "shortcuts.html"
      }
    ]
  },
  {
    "title": "Command Line",
    "file": "cmdline.html"
  },
  {
    "title": "Troubleshooting",
    "file": "troubleshooting.html",
    "children": [
      {
        "title": "Parsing Schematics, Symbols, and Clipboard Data",
        "file": "parsing.html"
      },
      {
        "title": "Diagnostic Log and Reports",
        "file": "diagnostics.html"
      }
    ]
  },
  {
    "title": "Known Issues",
    "file": "knownissues.html"
  },
  {
    "title": "The Project",
    "file": "project.html"
  }
];

const HELP_INDEX = [
  {
    "term": "Search QSpice Help",
    "file": "annotations.html"
  },
  {
    "term": "Related QSpice Help",
    "file": "properties.html"
  },
  {
    "term": "Copy, Paste, and Drop",
    "file": "clipboard.html"
  },
  {
    "term": "Library File dialog",
    "file": "libfiles.html"
  },
  {
    "term": "Pasting into a symbol",
    "file": "clipboard.html"
  },
  {
    "term": "Exclude Comments",
    "file": "spicemodels.html"
  },
  {
    "term": "Remove Comments",
    "file": "libfiles.html"
  },
  {
    "term": "Backslashes in library text",
    "file": "libfiles.html"
  },
  {
    "term": "Autogenerate Symbol",
    "file": "spicemodels.html"
  },
  {
    "term": "Model text, symbols from",
    "file": "spicemodels.html"
  },
  {
    "term": "Subcircuits, symbols from",
    "file": "spicemodels.html"
  },
  {
    "term": "Dropping files",
    "file": "clipboard.html"
  },
  {
    "term": "BlendWithCanvas",
    "file": "annotations.html"
  },
  {
    "term": "TIFF pictures",
    "file": "annotations.html"
  },
  {
    "term": "Raster OP",
    "file": "annotations.html"
  },
  {
    "term": "Drawing order, pictures",
    "file": "annotations.html"
  },
  {
    "term": "BMP pictures",
    "file": "annotations.html"
  },
  {
    "term": "Filter, symbol browser",
    "file": "browser.html"
  },
  {
    "term": "Compress Images",
    "file": "annotations.html"
  },
  {
    "term": "ConvertToPng",
    "file": "annotations.html"
  },
  {
    "term": "Transparency in QSpice",
    "file": "annotations.html"
  },
  {
    "term": "Blend with Canvas Color",
    "file": "annotations.html"
  },
  {
    "term": "SVG pictures, PNG for QSpice",
    "file": "annotations.html"
  },
  {
    "term": "-version",
    "file": "cmdline.html"
  },
  {
    "term": "-help",
    "file": "cmdline.html"
  },
  {
    "term": "Version, from the command line",
    "file": "cmdline.html"
  },
  {
    "term": "Exit codes",
    "file": "cmdline.html"
  },
  {
    "term": "Resizing pictures",
    "file": "annotations.html"
  },
  {
    "term": "Pictures, resizing",
    "file": "annotations.html"
  },
  {
    "term": "Raster OP",
    "file": "annotations.html"
  },
  {
    "term": "Image Properties",
    "file": "annotations.html"
  },
  {
    "term": "SVG pictures",
    "file": "annotations.html"
  },
  {
    "term": "Pasting pictures",
    "file": "annotations.html"
  },
  {
    "term": "Pictures",
    "file": "annotations.html"
  },
  {
    "term": "Unsaved changes, hierarchy",
    "file": "unsaved.html"
  },
  {
    "term": "Temporary copies",
    "file": "unsaved.html"
  },
  {
    "term": "Save Dependent Schematics First",
    "file": "unsaved.html"
  },
  {
    "term": "Hierarchy, unsaved changes",
    "file": "unsaved.html"
  },
  {
    "term": "Refresh (netlist)",
    "file": "netlist.html"
  },
  {
    "term": "Open With",
    "file": "cmdline.html"
  },
  {
    "term": "File association",
    "file": "cmdline.html"
  },
  {
    "term": "Log file",
    "file": "diagnostics.html"
  },
  {
    "term": "Diagnostic report",
    "file": "diagnostics.html"
  },
  {
    "term": "Save Diagnostic Report",
    "file": "diagnostics.html"
  },
  {
    "term": "Reporting a problem",
    "file": "diagnostics.html"
  },
  {
    "term": "Troubleshooting",
    "file": "troubleshooting.html"
  },
  {
    "term": "Diagnostic log",
    "file": "diagnostics.html"
  },
  {
    "term": "Files with problems",
    "file": "diagnostics.html"
  },
  {
    "term": "Parsing",
    "file": "parsing.html"
  },
  {
    "term": "Strict parsing",
    "file": "parsing.html"
  },
  {
    "term": "QSpice, loose parsing",
    "file": "parsing.html"
  },
  {
    "term": "Records left out",
    "file": "parsing.html"
  },
  {
    "term": "Refused file",
    "file": "parsing.html"
  },
  {
    "term": "Paste, refused",
    "file": "parsing.html"
  },
  {
    "term": "Picture, unreadable",
    "file": "parsing.html"
  },
  {
    "term": "Asks to save after opening (QSpice)",
    "file": "parsing.html"
  },
  {
    "term": "Version history",
    "file": "project.html"
  },
  {
    "term": "QInstallDirKey",
    "file": "troubleshooting.html"
  },
  {
    "term": "Color themes",
    "file": "colors.html"
  },
  {
    "term": "QColorPrefs",
    "file": "colors.html"
  },
  {
    "term": "Renumber references",
    "file": "knownissues.html"
  },
  {
    "term": "Shortcuts, symbol editor",
    "file": "shortcuts.html"
  },
  {
    "term": "Pending edits (BOM)",
    "file": "bom.html"
  },
  {
    "term": "Allow Overlapping Pins",
    "file": "pins.html"
  },
  {
    "term": "ASCII file",
    "file": "files.html"
  },
  {
    "term": "Bill of materials",
    "file": "bom.html"
  },
  {
    "term": "BOM",
    "file": "bom.html"
  },
  {
    "term": "Built-ins",
    "file": "placing.html"
  },
  {
    "term": "C++ DLL blocks",
    "file": "cblocks.html"
  },
  {
    "term": "Code generation",
    "file": "cblocks.html"
  },
  {
    "term": "Colors",
    "file": "colors.html"
  },
  {
    "term": "Themes",
    "file": "colors.html"
  },
  {
    "term": "Light, Dark, and Print themes",
    "file": "colors.html"
  },
  {
    "term": "Screen theme",
    "file": "colors.html"
  },
  {
    "term": "Follow Windows",
    "file": "colors.html"
  },
  {
    "term": "Dark theme",
    "file": "colors.html"
  },
  {
    "term": "QSchEdit_Themes.ini",
    "file": "preferences.html#files"
  },
  {
    "term": "Size of new text",
    "file": "preferences.html#dialog"
  },
  {
    "term": "Command line",
    "file": "cmdline.html"
  },
  {
    "term": "Compilers and Editors",
    "file": "cblocks.html"
  },
  {
    "term": "Components toolbar",
    "file": "placing.html"
  },
  {
    "term": "Copy bitmap",
    "file": "viewing.html"
  },
  {
    "term": "Crop marks",
    "file": "printing.html"
  },
  {
    "term": "F1",
    "file": "index.html"
  },
  {
    "term": "Fill color",
    "file": "annotations.html"
  },
  {
    "term": "Footer",
    "file": "headerfooter.html"
  },
  {
    "term": "Grid",
    "file": "viewing.html"
  },
  {
    "term": "Header",
    "file": "headerfooter.html"
  },
  {
    "term": "Help buttons",
    "file": "index.html"
  },
  {
    "term": "Hide reference designators",
    "file": "viewing.html"
  },
  {
    "term": "Hierarchy",
    "file": "hierarchy.html"
  },
  {
    "term": "Hierarchical blocks",
    "file": "hierarchy.html"
  },
  {
    "term": "Hotkeys",
    "file": "placing.html"
  },
  {
    "term": "Inkscape",
    "file": "svg.html"
  },
  {
    "term": "Interactive BOM",
    "file": "bom.html"
  },
  {
    "term": "Keyboard shortcuts",
    "file": "shortcuts.html"
  },
  {
    "term": "Keyboard Cheatsheet",
    "file": "shortcuts.html#cheatsheet"
  },
  {
    "term": "Layers (SVG)",
    "file": "svg.html"
  },
  {
    "term": "Library files",
    "file": "libfiles.html"
  },
  {
    "term": "Known issues",
    "file": "knownissues.html"
  },
  {
    "term": "LOOKUP",
    "file": "progattr.html"
  },
  {
    "term": "Model generator",
    "file": "qspicetools.html"
  },
  {
    "term": "Net highlighting",
    "file": "oppoint.html"
  },
  {
    "term": "Net labels",
    "file": "wiring.html"
  },
  {
    "term": "Netlist",
    "file": "netlist.html"
  },
  {
    "term": "New file",
    "file": "files.html"
  },
  {
    "term": "Open",
    "file": "files.html"
  },
  {
    "term": "Open Demo",
    "file": "files.html"
  },
  {
    "term": "Open in Explorer",
    "file": "files.html"
  },
  {
    "term": "Open Recent",
    "file": "files.html"
  },
  {
    "term": "Operating point",
    "file": "oppoint.html"
  },
  {
    "term": "Output pane",
    "file": "simulation.html"
  },
  {
    "term": "Page limit",
    "file": "printing.html"
  },
  {
    "term": "Parent schematic",
    "file": "hierarchy.html"
  },
  {
    "term": "PDF",
    "file": "printing.html"
  },
  {
    "term": "Pin order",
    "file": "pins.html"
  },
  {
    "term": "Paste from QSpice",
    "file": "knownissues.html"
  },
  {
    "term": "Pins",
    "file": "pins.html"
  },
  {
    "term": "Ports",
    "file": "hierarchy.html"
  },
  {
    "term": "Preferences",
    "file": "preferences.html"
  },
  {
    "term": "Printing",
    "file": "printing.html"
  },
  {
    "term": "Printing defaults",
    "file": "printdefaults.html"
  },
  {
    "term": "Probes",
    "file": "oppoint.html"
  },
  {
    "term": "Programmable attributes",
    "file": "progattr.html"
  },
  {
    "term": "QSchEdit.ini",
    "file": "preferences.html"
  },
  {
    "term": "QSchEdit_Input.ini",
    "file": "preferences.html"
  },
  {
    "term": "QSchEdit_State.ini",
    "file": "preferences.html"
  },
  {
    "term": "Preferences folder",
    "file": "preferences.html"
  },
  {
    "term": "General Settings dialog",
    "file": "preferences.html"
  },
  {
    "term": "Reset Page, Reset All",
    "file": "preferences.html"
  },
  {
    "term": "Settings files",
    "file": "preferences.html"
  },
  {
    "term": "Where files are kept",
    "file": "installing.html"
  },
  {
    "term": "Startup folder",
    "file": "installing.html"
  },
  {
    "term": "Startup page",
    "file": "preferences.html"
  },
  {
    "term": "Right-drag panning",
    "file": "viewing.html"
  },
  {
    "term": "Shift+wheel",
    "file": "viewing.html"
  },
  {
    "term": "Selection band direction",
    "file": "selecting.html"
  },
  {
    "term": "Align",
    "file": "selecting.html#arrange"
  },
  {
    "term": "Arrange toolbar",
    "file": "selecting.html#arrange"
  },
  {
    "term": "Component hotkeys",
    "file": "placing.html"
  },
  {
    "term": "Distribute",
    "file": "selecting.html#arrange"
  },
  {
    "term": "Working folder",
    "file": "files.html"
  },
  {
    "term": "Updating QSchEdit",
    "file": "installing.html"
  },
  {
    "term": "QSpice Help",
    "file": "index.html"
  },
  {
    "term": "Raw attributes",
    "file": "viewing.html"
  },
  {
    "term": "Reload Built-ins",
    "file": "browser.html"
  },
  {
    "term": "Revert",
    "file": "files.html"
  },
  {
    "term": "Save",
    "file": "files.html"
  },
  {
    "term": "Scale",
    "file": "printing.html"
  },
  {
    "term": "Selection Guide",
    "file": "selecting.html"
  },
  {
    "term": "Simulation",
    "file": "simulation.html"
  },
  {
    "term": "Sound card",
    "file": "qspicetools.html"
  },
  {
    "term": "Standard values",
    "file": "properties.html"
  },
  {
    "term": "SVG",
    "file": "svg.html"
  },
  {
    "term": "Symbol & IP Browser",
    "file": "browser.html"
  },
  {
    "term": "Symbol Properties",
    "file": "symprops.html"
  },
  {
    "term": "Symbols",
    "file": "symbols.html"
  },
  {
    "term": "Test gear",
    "file": "qspicetools.html"
  },
  {
    "term": "Text anchor points",
    "file": "viewing.html"
  },
  {
    "term": "Text editor",
    "file": "files.html"
  },
  {
    "term": "Snapping to the grid",
    "file": "selecting.html"
  },
  {
    "term": "Text editing keys",
    "file": "annotations.html"
  },
  {
    "term": "Undo",
    "file": "schematic.html"
  },
  {
    "term": "User symbol directories",
    "file": "browser.html"
  },
  {
    "term": "Waveform viewer",
    "file": "simulation.html"
  },
  {
    "term": "Wires",
    "file": "wiring.html"
  },
  {
    "term": "Zoom",
    "file": "viewing.html"
  }
];

(function () {
  "use strict";

  const here = decodeURIComponent(location.pathname.split("/").pop()) || "index.html";

  function link(item) {
    const a = document.createElement("a");
    a.href = item.file;
    a.textContent = item.title;
    if (item.file === here) a.className = "current";
    return a;
  }

  function list(items) {
    const ul = document.createElement("ul");
    for (const item of items) {
      const li = document.createElement("li");
      li.appendChild(link(item));
      if (item.children) li.appendChild(list(item.children));
      ul.appendChild(li);
    }
    return ul;
  }

  function build() {
    const topic = document.getElementById("topic");
    if (!topic) return;

    const bar = document.createElement("header");
    bar.id = "bar";
    bar.innerHTML =
      '<a class="home" href="index.html"></a>' +
      '<a class="indexlink" href="keywords.html">Index</a>' +
      '<form action="search.html" method="get">' +
      '<input type="search" name="q" placeholder="Search" aria-label="Search the help">' +
      "</form>";
    bar.querySelector(".home").textContent = HELP_TITLE;
    const q = new URLSearchParams(location.search).get("q");
    if (q) bar.querySelector("input").value = q;

    const nav = document.createElement("nav");
    nav.id = "contents";
    nav.appendChild(list(HELP_CONTENTS));

    document.body.insertBefore(bar, topic);
    document.body.insertBefore(nav, topic);

    const keywords = document.getElementById("keywords");
    if (keywords) {
      const items = HELP_INDEX.slice().sort((a, b) =>
        a.term.localeCompare(b.term, undefined, { sensitivity: "base" }));
      const ul = document.createElement("ul");
      for (const item of items) {
        const li = document.createElement("li");
        li.appendChild(link({ title: item.term, file: item.file }));
        ul.appendChild(li);
      }
      keywords.appendChild(ul);
    }

    const results = document.getElementById("results");
    if (results) search(results, q || "");
  }

  // Little words a question carries that say nothing about the subject.
  const STOP_WORDS = new Set([
    "a", "an", "and", "are", "can", "do", "does", "for", "from", "how", "i",
    "in", "into", "is", "it", "my", "of", "on", "or", "the", "to", "what",
    "when", "where", "which", "why", "with"
  ]);

  // A word with its common ending removed, so "dropped", "dropping", and
  // "drops" all search for "drop". Matching is by part of a word, so the
  // stem finds every form: "past" finds "paste" and "pasting".
  function stem(word) {
    const rules = [["ies", "y"], ["ing", ""], ["ion", ""], ["ed", ""],
                   ["es", ""], ["s", ""]];
    for (const [end, put] of rules) {
      if (!word.endsWith(end) || word.length - end.length < 3) continue;
      if (end === "s" && word.endsWith("ss")) continue;
      let base = word.slice(0, word.length - end.length);
      // A doubled last letter, as in "dropped" or "running".
      const n = base.length;
      if ((end === "ed" || end === "ing") && n >= 3 && base[n - 1] === base[n - 2] &&
          !"lsz".includes(base[n - 1]))
        base = base.slice(0, n - 1);
      return base + put;
    }
    return word;
  }

  // Each page's index terms, for ranking.
  function indexTermsByFile() {
    const terms = new Map();
    if (typeof HELP_INDEX === "undefined") return terms;
    for (const entry of HELP_INDEX) {
      const file = entry.file.split("#")[0];
      if (!terms.has(file)) terms.set(file, []);
      terms.get(file).push(entry.term.toLowerCase());
    }
    return terms;
  }

  // The search page. HELP_PAGES is in search.js, made from the pages by
  // MakeHelpSearch.ps1. Each word typed is stemmed, and little words are
  // skipped unless they are all there is. Pages holding every word are
  // listed, those with the most matches first; a match in the title or
  // an index term counts extra. If no page holds every word, the pages
  // holding the most of them are listed instead. Each page shows a line
  // of its text around the first match.
  function search(results, query) {
    const typed = query.toLowerCase().split(/\s+/).filter((w) => w.length > 0);
    if (typed.length === 0) {
      results.textContent = "Type words in the search box above.";
      return;
    }
    if (typeof HELP_PAGES === "undefined") {
      results.textContent = "The search data (search.js) is missing.";
      return;
    }

    let kept = typed.filter((w) => !STOP_WORDS.has(w));
    if (kept.length === 0) kept = typed;
    const words = [...new Set(kept.map(stem))];
    const termsOf = indexTermsByFile();

    const hits = [];
    for (const page of HELP_PAGES) {
      const text = page.text.toLowerCase();
      const title = page.title.toLowerCase();
      const terms = termsOf.get(page.file) || [];
      let score = 0;
      let found = 0;
      for (const word of words) {
        let count = 0;
        for (let at = text.indexOf(word); at >= 0; at = text.indexOf(word, at + word.length)) ++count;
        const inTitle = title.includes(word);
        const inTerms = terms.some((t) => t.includes(word));
        if (count === 0 && !inTitle && !inTerms) continue;
        ++found;
        score += count + (inTitle ? 10 : 0) + (inTerms ? 5 : 0);
      }
      if (found > 0) hits.push({ page: page, score: score, found: found });
    }

    // Every word if any page has them all; else the most there are.
    const most = hits.reduce((m, h) => Math.max(m, h.found), 0);
    const shown = hits.filter((h) => h.found === most);
    shown.sort((a, b) => b.score - a.score);

    const head = document.createElement("p");
    if (shown.length === 0)
      head.textContent = "No pages hold any of: " + query;
    else if (most === words.length)
      head.textContent = shown.length + (shown.length === 1 ? " page" : " pages") + " for: " + query;
    else
      head.textContent = "No page holds all of: " + query + ". " +
        (shown.length === 1 ? "This page holds " : "These pages hold ") +
        most + " of the " + words.length + " words:";
    results.appendChild(head);

    for (const hit of shown) {
      const div = document.createElement("div");
      div.className = "hit";
      div.appendChild(link({ title: hit.page.title, file: hit.page.file }));
      const snip = document.createElement("div");
      snip.className = "snip";
      snippet(snip, hit.page.text, words);
      div.appendChild(snip);
      results.appendChild(div);
    }
  }

  // About 200 characters around the first match, the words marked.
  function snippet(into, text, words) {
    const lower = text.toLowerCase();
    let at = -1;
    for (const word of words) {
      const found = lower.indexOf(word);
      if (found >= 0 && (at < 0 || found < at)) at = found;
    }
    let start = Math.max(0, at - 80);
    if (start > 0) {
      const space = text.indexOf(" ", start);
      if (space >= 0 && space < at) start = space + 1; // a whole first word
    }
    const piece = (start > 0 ? "\u2026" : "") + text.substr(start, 200) +
                  (start + 200 < text.length ? "\u2026" : "");
    // Whole words marked, not only the part matched: A stem such as "fil"
    // marks "File".
    const stems = words.map((w) => w.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")).join("|");
    const pattern = new RegExp("([\\w']*(?:" + stems + ")[\\w']*)", "gi");
    const whole = new RegExp("^[\\w']*(?:" + stems + ")[\\w']*$", "i");
    for (const part of piece.split(pattern)) {
      if (part.length === 0) continue;
      if (whole.test(part)) {
        const mark = document.createElement("mark");
        mark.textContent = part;
        into.appendChild(mark);
      } else {
        into.appendChild(document.createTextNode(part));
      }
    }
  }

  if (document.readyState === "loading")
    document.addEventListener("DOMContentLoaded", build);
  else build();
})();
