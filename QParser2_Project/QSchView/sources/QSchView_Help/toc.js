// QSchView help: the contents and the index, shown on every page.
//
// Edit HELP_CONTENTS to add, remove or reorder topics, and HELP_INDEX for
// the Index page. Every page loads this file; it draws the bar at the top
// (search box, Index link) and the contents at the left, marking the page
// shown. A page opened on its own -- as F1 opens it -- looks the same.

const HELP_TITLE = "QSchView Help";

const HELP_CONTENTS = [
  {
    "title": "QSchView Help",
    "file": "index.html"
  },
  {
    "title": "Installing QSchView",
    "file": "installing.html"
  },
  {
    "title": "Opening Schematics",
    "file": "opening.html"
  },
  {
    "title": "The Main Window",
    "file": "mainwindow.html"
  },
  {
    "title": "Options",
    "file": "options.html",
    "children": [
      {
        "title": "Colors",
        "file": "colors.html"
      }
    ]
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
      }
    ]
  },
  {
    "title": "Exporting to SVG",
    "file": "svg.html"
  },
  {
    "title": "Command Line",
    "file": "cmdline.html"
  },
  {
    "title": "Settings and Log Files",
    "file": "settings.html"
  },
  {
    "title": "Troubleshooting",
    "file": "troubleshooting.html"
  },
  {
    "title": "The Project",
    "file": "project.html"
  }
];

const HELP_INDEX = [
  {
    "term": "Batch files",
    "file": "cmdline.html"
  },
  {
    "term": "Clipboard",
    "file": "mainwindow.html"
  },
  {
    "term": "Copy bitmap",
    "file": "mainwindow.html"
  },
  {
    "term": "Colors",
    "file": "colors.html"
  },
  {
    "term": "Command line",
    "file": "cmdline.html"
  },
  {
    "term": "Crop marks",
    "file": "printing.html"
  },
  {
    "term": "Date formats",
    "file": "headerfooter.html"
  },
  {
    "term": "Fields",
    "file": "headerfooter.html"
  },
  {
    "term": "Fit",
    "file": "printing.html"
  },
  {
    "term": "Footer",
    "file": "headerfooter.html"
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
    "term": "Help files",
    "file": "settings.html"
  },
  {
    "term": "Hierarchical blocks",
    "file": "opening.html"
  },
  {
    "term": "Inkscape",
    "file": "svg.html"
  },
  {
    "term": "Installing",
    "file": "installing.html"
  },
  {
    "term": "Layers",
    "file": "svg.html"
  },
  {
    "term": "License",
    "file": "project.html"
  },
  {
    "term": "Log file",
    "file": "settings.html"
  },
  {
    "term": "Malformed files",
    "file": "opening.html"
  },
  {
    "term": "Opening schematics",
    "file": "opening.html"
  },
  {
    "term": "Overlap",
    "file": "printing.html"
  },
  {
    "term": "Page limit",
    "file": "printing.html"
  },
  {
    "term": "Page Setup",
    "file": "printing.html"
  },
  {
    "term": "Pan",
    "file": "mainwindow.html"
  },
  {
    "term": "PDF",
    "file": "printing.html"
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
    "term": "QSchView.ini",
    "file": "settings.html"
  },
  {
    "term": "Recent files",
    "file": "opening.html"
  },
  {
    "term": "Resistor polarity",
    "file": "options.html"
  },
  {
    "term": "Result codes",
    "file": "cmdline.html"
  },
  {
    "term": "Scale",
    "file": "printing.html"
  },
  {
    "term": "Shortcuts",
    "file": "mainwindow.html"
  },
  {
    "term": "Support",
    "file": "project.html"
  },
  {
    "term": "SVG export",
    "file": "svg.html"
  },
  {
    "term": "Tiled pages",
    "file": "printing.html"
  },
  {
    "term": "Toolbar",
    "file": "mainwindow.html"
  },
  {
    "term": "Troubleshooting",
    "file": "troubleshooting.html"
  },
  {
    "term": "Zoom",
    "file": "mainwindow.html"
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

  // The search page: every page holding all the words typed, those with
  // the most matches first, each with a line of its text around the first
  // match. HELP_PAGES is in search.js, made from the pages by
  // MakeHelpSearch.ps1.
  function search(results, query) {
    const words = query.toLowerCase().split(/\s+/).filter((w) => w.length > 0);
    if (words.length === 0) {
      results.textContent = "Type words in the search box above.";
      return;
    }
    if (typeof HELP_PAGES === "undefined") {
      results.textContent = "The search data (search.js) is missing.";
      return;
    }

    const hits = [];
    for (const page of HELP_PAGES) {
      const text = page.text.toLowerCase();
      const title = page.title.toLowerCase();
      let score = 0;
      let all = true;
      for (const word of words) {
        let count = 0;
        for (let at = text.indexOf(word); at >= 0; at = text.indexOf(word, at + word.length)) ++count;
        if (count === 0 && !title.includes(word)) { all = false; break; }
        score += count + (title.includes(word) ? 10 : 0);
      }
      if (all) hits.push({ page: page, score: score });
    }
    hits.sort((a, b) => b.score - a.score);

    const head = document.createElement("p");
    head.textContent = hits.length === 0
      ? "No pages hold all of: " + query
      : hits.length + (hits.length === 1 ? " page" : " pages") + " for: " + query;
    results.appendChild(head);

    for (const hit of hits) {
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
    const pattern = new RegExp("(" + words.map((w) =>
      w.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")).join("|") + ")", "gi");
    for (const part of piece.split(pattern)) {
      if (part.length === 0) continue;
      if (words.includes(part.toLowerCase())) {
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
