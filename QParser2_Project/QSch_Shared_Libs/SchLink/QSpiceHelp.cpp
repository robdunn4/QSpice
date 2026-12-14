#include "QSpiceHelp.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QObject>
#include <QSettings>
#include <QTimer>

#include "QSpiceInstall.h"

#ifdef Q_OS_WIN
// Before windows.h, always -- it defines min and max as macros.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <commctrl.h> // The topic list's LVM_ messages
#endif

namespace sch::link::help {
namespace {

constexpr const char *kChmName = "QSPICE.chm";

// HTML Help commands, from htmlhelp.h -- declared here rather than
// including it, so the build needs no HTML Help SDK.
constexpr unsigned kHhDisplayTopic  = 0x0000;
constexpr unsigned kHhDisplaySearch = 0x0003;
constexpr unsigned kHhCloseAll      = 0x0012;

// The device pages whose names do NOT follow the letter rule.
//
// The six non-letter symbol types, plus a note: QSpice's own help calls
// the A-ring page "Atilde-device.htm" -- Ã for Å -- so the FILE name is
// what is used here, not the character it ought to be.
const QHash<QString, QString> &specialPages() {
  static const QHash<QString, QString> pages = {
      {QStringLiteral("\u00C5"), QStringLiteral("Atilde-device.htm")},
      {QStringLiteral("\u00A5"), QStringLiteral("Yen-device.htm")},
      {QStringLiteral("\u20AC"), QStringLiteral("Euro-device.htm")},
      {QStringLiteral("\u00A3"), QStringLiteral("Sterling-device.htm")},
      {QStringLiteral("\u00D8(.DLL)"), QStringLiteral("Oslash-device.htm")},
      {QStringLiteral("\u00D7"), QStringLiteral("Cross-device.htm")},

      // A blank type is a HIERARCHICAL schematic, which has no device
      // page of its own.
      {QString(), QStringLiteral("Hierarchy.htm")},
  };

  return pages;
}

// The page `hash` gives `key`, matched without regard to case; null if
// none. Exact first: the tables are small, but most lookups are exact.
const QString *findNoCase(
    const QHash<QString, QString> &hash, const QString &key) {
  const QHash<QString, QString>::const_iterator exact = hash.constFind(key);
  if (exact != hash.constEnd()) return &exact.value();

  for (QHash<QString, QString>::const_iterator it = hash.constBegin();
      it != hash.constEnd(); ++it) {
    if (it.key().compare(key, Qt::CaseInsensitive) == 0) return &it.value();
  }

  return nullptr;
}

// Overrides from the index file -- see loadOverrides().
QHash<QString, QString> &overrides() {
  static QHash<QString, QString> loaded;
  return loaded;
}

#ifdef Q_OS_WIN

// HtmlHelpW, found at run time.
using HtmlHelpFn = HWND(WINAPI *)(HWND, LPCWSTR, UINT, DWORD_PTR);

HtmlHelpFn htmlHelp() {
  static HtmlHelpFn fn    = nullptr;
  static bool       tried = false;

  if (tried) return fn;

  tried = true;

  // hhctrl.ocx is a normal DLL despite the extension, and is present on
  // every Windows that has HTML Help.
  if (const HMODULE lib = LoadLibraryW(L"hhctrl.ocx"))
    fn = reinterpret_cast<HtmlHelpFn>(GetProcAddress(lib, "HtmlHelpW"));

  return fn;
}

// HH_FTS_QUERY, from htmlhelp.h: What HH_DISPLAY_SEARCH searches for.
struct HhFtsQuery {
  int     cbStruct;
  BOOL    fUniCodeStrings;
  LPCWSTR pszSearchQuery;
  LONG    iProximity;
  BOOL    fStemmedSearch;
  BOOL    fTitleOnly;
  BOOL    fExecute;
  LPCWSTR pszWindow;
};

constexpr LONG kHhFtsDefaultProximity = -1;

// --- Filling in the Search tab ---
//
// HH_DISPLAY_SEARCH opens the Search tab but leaves its box empty
// (Robert's test, 2026-12-13).  The query is put there by hand instead.
// The help window belongs to this process: Its controls can be found
// and sent messages like any of ours.  The tab is found by its List Topics
// button -- English text, as QSpice's help is -- and its box, topic list,
// and Display button are its siblings.

// The controls of the Search tab.
struct SearchTab {
  HWND box = nullptr;     // Where the words are typed: An Edit, or the
                          // Edit inside a ComboBox
  HWND list    = nullptr; // The topics found (SysListView32)
  HWND listBtn = nullptr; // List Topics
  HWND showBtn = nullptr; // Display
};

QString classOf(HWND hwnd) {
  wchar_t   name[64] = {};
  const int length   = GetClassNameW(hwnd, name, 64);
  return QString::fromWCharArray(name, length);
}

// A button's text without its '&', in lower case.
QString buttonText(HWND hwnd) {
  wchar_t   text[64] = {};
  const int length   = GetWindowTextW(hwnd, text, 64);
  return QString::fromWCharArray(text, length)
      .remove(QLatin1Char('&'))
      .trimmed()
      .toLower();
}

BOOL CALLBACK findListTopics(HWND hwnd, LPARAM found) {
  if (classOf(hwnd).compare(QLatin1String("Button"), Qt::CaseInsensitive) != 0)
    return TRUE;
  if (buttonText(hwnd) != QLatin1String("list topics")) return TRUE;
  *reinterpret_cast<HWND *>(found) = hwnd;
  return FALSE;
}

BOOL CALLBACK findSiblings(HWND hwnd, LPARAM data) {
  SearchTab    *tab  = reinterpret_cast<SearchTab *>(data);
  const QString kind = classOf(hwnd);

  if (kind.compare(QLatin1String("Edit"), Qt::CaseInsensitive) == 0 &&
      tab->box == nullptr)
    tab->box = hwnd;
  else if (kind.compare(QLatin1String("SysListView32"), Qt::CaseInsensitive) ==
           0)
    tab->list = hwnd;
  else if (kind.compare(QLatin1String("Button"), Qt::CaseInsensitive) == 0 &&
           buttonText(hwnd) == QLatin1String("display"))
    tab->showBtn = hwnd;
  return TRUE;
}

// The Search tab's controls under `helpWindow`; listBtn null if not
// there yet.
SearchTab searchTabOf(HWND helpWindow) {
  SearchTab tab;
  EnumChildWindows(helpWindow, findListTopics,
                   reinterpret_cast<LPARAM>(&tab.listBtn));
  if (tab.listBtn == nullptr) return tab;

  // Its siblings, and their children: A ComboBox's Edit among them.
  const HWND page = GetParent(tab.listBtn);
  if (page != nullptr)
    EnumChildWindows(page, findSiblings, reinterpret_cast<LPARAM>(&tab));
  return tab;
}

// The first topic found, selected and shown with Display.  The search
// may still be running when List Topics returns, so an empty list is
// looked at again a few times.
void showFirstTopic(const SearchTab &tab, int triesLeft) {
  constexpr int kRetryMs = 200;
  if (tab.list == nullptr || tab.showBtn == nullptr) return;
  if (!IsWindow(tab.list) || !IsWindow(tab.showBtn)) return;

  if (SendMessageW(tab.list, LVM_GETITEMCOUNT, 0, 0) <= 0) {
    if (triesLeft > 0)
      QTimer::singleShot(
          kRetryMs, [tab, triesLeft]() { showFirstTopic(tab, triesLeft - 1); });
    return;
  }

  LVITEMW item   = {};
  item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
  item.state     = LVIS_SELECTED | LVIS_FOCUSED;
  SendMessageW(tab.list, LVM_SETITEMSTATE, 0, reinterpret_cast<LPARAM>(&item));

  EnableWindow(tab.showBtn, TRUE);
  SendMessageW(tab.showBtn, BM_CLICK, 0, 0);
}

// Puts `text` in the Search tab's box, presses List Topics, and shows
// the first topic found -- as QSpice's Search Help does.  The tab may not
// be built yet when the help window first opens, so it is looked for
// again a few times before giving up.
void fillSearchTab(HWND helpWindow, const QString &text, int triesLeft) {
  constexpr int kRetryMs = 100;

  const SearchTab tab = searchTabOf(helpWindow);
  if (tab.listBtn == nullptr || tab.box == nullptr) {
    if (triesLeft > 0)
      QTimer::singleShot(kRetryMs, [helpWindow, text, triesLeft]() {
        if (IsWindow(helpWindow))
          fillSearchTab(helpWindow, text, triesLeft - 1);
      });
    return;
  }

  SendMessageW(
      tab.box, WM_SETTEXT, 0,
      reinterpret_cast<LPARAM>(reinterpret_cast<LPCWSTR>(text.utf16())));

  // List Topics is enabled only once something is typed; a WM_SETTEXT
  // may not count as typing.
  EnableWindow(tab.listBtn, TRUE);
  SendMessageW(tab.listBtn, BM_CLICK, 0, 0);

  constexpr int kShowTries = 10;
  showFirstTopic(tab, kShowTries);
}

#endif   // Q_OS_WIN

// Whether the help file is there; why not if it is not.
QString chmProblem(const QString &chm) {
  if (!chm.isEmpty() && QFileInfo::exists(chm)) return QString();
  return QObject::tr("The QSpice help file was not found:\n\n%1")
      .arg(chm.isEmpty() ? QObject::tr("(installation folder unknown)")
                         : QDir::toNativeSeparators(chm));
}

}   // namespace

QString chmPath() { return install::filePath(QLatin1String(kChmName)); }

void loadOverrides(const QString &iniPath) {
  overrides().clear();

  if (iniPath.isEmpty() || !QFileInfo::exists(iniPath)) return;

  QSettings settings(iniPath, QSettings::IniFormat);

  settings.beginGroup(QStringLiteral("SymbolTypes"));
  for (const QString &key : settings.childKeys())
    overrides().insert(key, settings.value(key).toString());
  settings.endGroup();

  qWarning().noquote() << QObject::tr(
      "Help index overrides: %1 entr(ies) from %2")
                              .arg(overrides().size())
                              .arg(QDir::toNativeSeparators(iniPath));
}

QString pageForSymbolType(const QString &type) {
  const QString key = type.trimmed();

  // OVERRIDES first, so a renamed page can be corrected without a
  // rebuild -- including one that the rule below would otherwise get
  // right.
  if (const QString *patched = findNoCase(overrides(), key)) return *patched;

  if (const QString *special = findNoCase(specialPages(), key)) return *special;

  if (key.isEmpty()) return QString();

  // The RULE: the page is named after the SPICE letter, and a trailing
  // N or P is a polarity, not part of the device -- QN and QP are both
  // the bipolar transistor.
  QString letter = key;
  if (letter.size() == 2 &&
      (letter.endsWith(QLatin1Char('N'), Qt::CaseInsensitive) ||
          letter.endsWith(QLatin1Char('P'), Qt::CaseInsensitive)))
    letter.chop(1);

  if (letter.size() != 1 || !letter.at(0).isLetter()) {
    qWarning().noquote()
        << QObject::tr("No help page known for symbol type \"%1\"").arg(type);
    return QString();
  }

  return letter.toUpper() + QStringLiteral("-device.htm");
}

QString show(const QString &pageName) {
  const QString chm = chmPath();

  if (chm.isEmpty() || !QFileInfo::exists(chm))
    return QObject::tr("The QSpice help file was not found:\n\n%1")
        .arg(chm.isEmpty() ? QObject::tr("(installation folder unknown)")
                           : QDir::toNativeSeparators(chm));

#ifdef Q_OS_WIN
  const HtmlHelpFn fn = htmlHelp();
  if (fn == nullptr)
    return QObject::tr(
        "HTML Help is not available on this machine, so the "
        "help file cannot be shown.");

  // "<chm>::/html/<page>" addresses one topic; the file alone opens at
  // the default page.
  QString target = QDir::toNativeSeparators(chm);
  if (!pageName.isEmpty()) target += QStringLiteral("::/html/") + pageName;

  // A null parent HWND, deliberately: the help window is a TOP-LEVEL
  // window of this process, not a child of ours. It still closes with
  // us (closeAll(), at shutdown), but it can sit behind the main window
  // like any other program's window rather than floating over it.
  const HWND shown = fn(
      nullptr, reinterpret_cast<LPCWSTR>(target.utf16()), kHhDisplayTopic, 0);
  if (shown != nullptr) return QString();

  return QObject::tr("The help topic could not be shown:\n\n%1").arg(target);
#else
  Q_UNUSED(pageName);
  return QObject::tr("The QSpice help file can only be shown on Windows.");
#endif
}

QString search(const QString &query) {
  const QString chm     = chmPath();
  const QString problem = chmProblem(chm);
  if (!problem.isEmpty()) return problem;

#ifdef Q_OS_WIN
  const HtmlHelpFn fn = htmlHelp();
  if (fn == nullptr)
    return QObject::tr("HTML Help is not available on this machine, so the "
                       "help file cannot be shown.");

  const QString file   = QDir::toNativeSeparators(chm);
  const LPCWSTR target = reinterpret_cast<LPCWSTR>(file.utf16());
  const QString text   = query.simplified();

  // The help window first, at its default page: HH_DISPLAY_SEARCH is
  // more dependable with the window already open.
  const HWND opened = fn(nullptr, target, kHhDisplayTopic, 0);
  if (opened == nullptr)
    return QObject::tr("The help could not be shown:\n\n%1").arg(file);
  if (text.isEmpty()) return QString();

  HhFtsQuery fts      = {};
  fts.cbStruct        = static_cast<int>(sizeof(fts));
  fts.fUniCodeStrings = TRUE;
  fts.pszSearchQuery  = reinterpret_cast<LPCWSTR>(text.utf16());
  fts.iProximity      = kHhFtsDefaultProximity;
  fts.fStemmedSearch  = FALSE;
  fts.fTitleOnly      = FALSE;
  fts.fExecute        = TRUE;
  fts.pszWindow       = nullptr;

  // The Search tab, opened -- and its box then filled, since this does
  // not fill it.  Either failing still leaves the help showing, so the
  // user can search it.
  const HWND shown =
      fn(nullptr, target, kHhDisplaySearch, reinterpret_cast<DWORD_PTR>(&fts));
  const HWND window = (shown != nullptr) ? shown : opened;

  // About two seconds of tries.
  constexpr int kTries = 20;
  fillSearchTab(window, text, kTries);
  return QString();
#else
  Q_UNUSED(query);
  return QObject::tr("The QSpice help file can only be shown on Windows.");
#endif
}

void closeAll() {
#ifdef Q_OS_WIN
  if (const HtmlHelpFn fn = htmlHelp()) fn(nullptr, nullptr, kHhCloseAll, 0);
#endif
}

}   // namespace sch::link::help
