#include "AppInstances.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QWidget>

#include <string>

#ifdef Q_OS_WIN
// Before windows.h, always: it defines min and max as macros otherwise.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "Version.h"

namespace AppInstances {
namespace {

// The window property that marks an instance. Its value is irrelevant;
// its presence is the mark.
// "<program>.Instance", built once from the program name.
const wchar_t *markProp() {
  static const std::wstring prop =
      QString::fromLatin1(Version::kProgramName).toStdWString() + L".Instance";
  return prop.c_str();
}

// WM_COPYDATA's dwData for "is this file open in your window?". An
// arbitrary tag ('QGFO'), so an unrelated WM_COPYDATA is never mistaken
// for one -- QUX itself sends us some.
constexpr ULONG_PTR kQueryFileOpen = 0x5147464F;

// The later requests, tagged the same way: 'QGFS' file state, 'QGFX'
// export the document, 'QGSV' save it. Their payload is the path, and
// for an export a line feed and the target path after it.
constexpr ULONG_PTR kQueryFileState = 0x51474653;
constexpr ULONG_PTR kRequestExport  = 0x51474658;
constexpr ULONG_PTR kRequestSave    = 0x51475356;

// 'QGKC' keyboard shortcuts changed, 'QGKD' is the shortcuts dialog
// open here? No payload.
constexpr ULONG_PTR kShortcutsChanged = 0x51474B43;
constexpr ULONG_PTR kShortcutsDlgOpen = 0x51474B44;

// 'QGQS' QSchEdit's copies of the QSpice settings changed. No payload.
constexpr ULONG_PTR kQSpiceSettingsChanged = 0x51475153;

// 'QGPF' the Preferences dialog saved settings. No payload.
constexpr ULONG_PTR kPrefsChanged = 0x51475046;

// 'QGBI' the built-ins folder was read again. No payload.
constexpr ULONG_PTR kBuiltInsChanged = 0x51474249;

// 'QGCD' is the Color Preferences dialog open here? No payload.
constexpr ULONG_PTR kColorPrefsDlgOpen = 0x51474344;

// 'QGRC' the color dialog's Recent colors in the .ini changed. No
// payload.
constexpr ULONG_PTR kRecentColorsChanged = 0x51475243;

// 'QGLK' the library editor's last Link kind changed. Payload: the kind,
// as a number (SchLibFileDlg::LinkKind).
constexpr ULONG_PTR kLibLinkKindChanged = 0x51474C4B;

constexpr UINT kQueryTimeoutMs = 1000;

// Writing or saving a large schematic takes longer than answering a
// question.
constexpr UINT kWriteTimeoutMs = 15000;

#ifdef Q_OS_WIN

struct FindCtx {
  HWND    self = nullptr;
  QString path;
  HWND    found = nullptr;
};

// Sends one WM_COPYDATA request carrying `payload` and returns the
// answer, or -1 if the window did not answer in time.
//
// SMTO_NORMAL, not SMTO_BLOCK: while waiting, this thread still answers
// messages sent TO it, so two instances asking each other at the same
// moment do not each sit out the other's timeout.
LRESULT sendRequest(HWND self, HWND to, ULONG_PTR kind, const QString &payload,
                    UINT timeoutMs) {
  const std::wstring wide = payload.toStdWString();

  COPYDATASTRUCT cds;
  cds.dwData = kind;
  cds.cbData = static_cast<DWORD>((wide.size() + 1) * sizeof(wchar_t));
  cds.lpData = const_cast<wchar_t *>(wide.c_str());

  DWORD_PTR     answer = 0;
  const LRESULT sent =
      SendMessageTimeoutW(to, WM_COPYDATA, reinterpret_cast<WPARAM>(self),
                          reinterpret_cast<LPARAM>(&cds),
                          SMTO_ABORTIFHUNG | SMTO_NORMAL, timeoutMs, &answer);

  if (sent == 0) return -1;
  return static_cast<LRESULT>(answer);
}

struct StateCtx {
  HWND      self = nullptr;
  QString   path;
  HWND      found = nullptr;
  FileState state = FileState::NotOpen;
};

BOOL CALLBACK stateProc(HWND hwnd, LPARAM lParam) {
  StateCtx *ctx = reinterpret_cast<StateCtx *>(lParam);

  if (hwnd == ctx->self) return TRUE;
  if (GetPropW(hwnd, markProp()) == nullptr) return TRUE;

  const LRESULT answer =
      sendRequest(ctx->self, hwnd, kQueryFileState, ctx->path, kQueryTimeoutMs);

  if (answer == kStateClean) ctx->state = FileState::Clean;
  else if (answer == kStateModified) ctx->state = FileState::Modified;
  else return TRUE;

  ctx->found = hwnd;
  return FALSE; // stop enumerating
}

QString nativeAbsolute(const QString &path) {
  return QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
}

BOOL CALLBACK findProc(HWND hwnd, LPARAM lParam) {
  FindCtx *ctx = reinterpret_cast<FindCtx *>(lParam);

  if (hwnd == ctx->self) return TRUE;
  if (GetPropW(hwnd, markProp()) == nullptr) return TRUE;

  const std::wstring wide = ctx->path.toStdWString();

  COPYDATASTRUCT cds;
  cds.dwData = kQueryFileOpen;
  cds.cbData = static_cast<DWORD>((wide.size() + 1) * sizeof(wchar_t));
  cds.lpData = const_cast<wchar_t *>(wide.c_str());

  // SMTO_NORMAL, not SMTO_BLOCK: while waiting, this thread still
  // answers messages sent TO it, so two instances asking each other at
  // the same moment do not each sit out the other's timeout.
  DWORD_PTR     answer = 0;
  const LRESULT sent   = SendMessageTimeoutW(
      hwnd, WM_COPYDATA, reinterpret_cast<WPARAM>(ctx->self),
      reinterpret_cast<LPARAM>(&cds), SMTO_ABORTIFHUNG | SMTO_NORMAL,
      kQueryTimeoutMs, &answer);

  if (sent == 0 || answer != 1) return TRUE;

  ctx->found = hwnd;
  return FALSE; // stop enumerating
}

// Every OTHER marked window, in turn, sent `kind` with no payload; the
// first to answer 1 is kept in `found` and, when `stopAtYes`, ends it.
struct EachCtx {
  HWND      self      = nullptr;
  ULONG_PTR kind      = 0;
  QString   payload; // most kinds send none
  bool      stopAtYes = false;
  HWND      found     = nullptr;
};

BOOL CALLBACK eachProc(HWND hwnd, LPARAM lParam) {
  EachCtx *ctx = reinterpret_cast<EachCtx *>(lParam);

  if (hwnd == ctx->self) return TRUE;
  if (GetPropW(hwnd, markProp()) == nullptr) return TRUE;

  if (sendRequest(ctx->self, hwnd, ctx->kind, ctx->payload, kQueryTimeoutMs) !=
      1)
    return TRUE;
  if (ctx->found == nullptr) ctx->found = hwnd;
  return ctx->stopAtYes ? FALSE : TRUE;
}

#endif

} // namespace

void broadcastShortcutsChanged(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind = kShortcutsChanged;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
#else
  Q_UNUSED(self);
#endif
}

quintptr findColorPrefsDlgOwner(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind      = kColorPrefsDlgOpen;
  ctx.stopAtYes = true;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
  return reinterpret_cast<quintptr>(ctx.found);
#else
  Q_UNUSED(self);
  return 0;
#endif
}

void broadcastQSpiceSettingsChanged(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind = kQSpiceSettingsChanged;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
#else
  Q_UNUSED(self);
#endif
}

void broadcastPrefsChanged(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind = kPrefsChanged;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
#else
  Q_UNUSED(self);
#endif
}

void broadcastBuiltInsChanged(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind = kBuiltInsChanged;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
#else
  Q_UNUSED(self);
#endif
}

void broadcastRecentColorsChanged(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind = kRecentColorsChanged;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
#else
  Q_UNUSED(self);
#endif
}

void broadcastLibLinkKind(const QWidget *self, int kind) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind    = kLibLinkKindChanged;
  ctx.payload = QString::number(kind);
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
#else
  Q_UNUSED(self);
  Q_UNUSED(kind);
#endif
}

quintptr findShortcutsDlgOwner(const QWidget *self) {
#ifdef Q_OS_WIN
  EachCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.kind      = kShortcutsDlgOpen;
  ctx.stopAtYes = true;
  EnumWindows(eachProc, reinterpret_cast<LPARAM>(&ctx));
  return reinterpret_cast<quintptr>(ctx.found);
#else
  Q_UNUSED(self);
  return 0;
#endif
}

void markWindow(QWidget *mainWin) {
#ifdef Q_OS_WIN
  if (mainWin == nullptr) return;
  const HWND hwnd = reinterpret_cast<HWND>(mainWin->winId());
  SetPropW(hwnd, markProp(), reinterpret_cast<HANDLE>(1));
#else
  Q_UNUSED(mainWin);
#endif
}

quintptr findWindowWithFile(const QWidget *self, const QString &path) {
#ifdef Q_OS_WIN
  FindCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.path = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());

  EnumWindows(findProc, reinterpret_cast<LPARAM>(&ctx));
  return reinterpret_cast<quintptr>(ctx.found);
#else
  Q_UNUSED(self);
  Q_UNUSED(path);
  return 0;
#endif
}

FileState fileState(const QWidget *self, const QString &path,
                    quintptr &window) {
  window = 0;
#ifdef Q_OS_WIN
  StateCtx ctx;
  ctx.self =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;
  ctx.path = nativeAbsolute(path);

  EnumWindows(stateProc, reinterpret_cast<LPARAM>(&ctx));
  window = reinterpret_cast<quintptr>(ctx.found);
  return ctx.state;
#else
  Q_UNUSED(self);
  Q_UNUSED(path);
  return FileState::NotOpen;
#endif
}

bool requestExport(const QWidget *self, quintptr window, const QString &path,
                   const QString &target) {
#ifdef Q_OS_WIN
  if (window == 0) return false;
  const HWND from =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;

  const QString payload =
      nativeAbsolute(path) + QLatin1Char('\n') + nativeAbsolute(target);
  return sendRequest(from, reinterpret_cast<HWND>(window), kRequestExport,
                     payload, kWriteTimeoutMs) == 1;
#else
  Q_UNUSED(self);
  Q_UNUSED(window);
  Q_UNUSED(path);
  Q_UNUSED(target);
  return false;
#endif
}

bool requestSave(const QWidget *self, quintptr window, const QString &path) {
#ifdef Q_OS_WIN
  if (window == 0) return false;
  const HWND from =
      (self != nullptr) ? reinterpret_cast<HWND>(self->winId()) : nullptr;

  return sendRequest(from, reinterpret_cast<HWND>(window), kRequestSave,
                     nativeAbsolute(path), kWriteTimeoutMs) == 1;
#else
  Q_UNUSED(self);
  Q_UNUSED(window);
  Q_UNUSED(path);
  return false;
#endif
}

void activate(quintptr window) {
#ifdef Q_OS_WIN
  const HWND hwnd = reinterpret_cast<HWND>(window);
  if (hwnd == nullptr) return;

  if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
  SetForegroundWindow(hwnd);
#else
  Q_UNUSED(window);
#endif
}

bool spawn(const QStringList &args) {
  return QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
}

bool parseRequest(void *message, Request &request) {
  request = Request();
#ifdef Q_OS_WIN
  const MSG *msg = static_cast<const MSG *>(message);
  if (msg == nullptr || msg->message != WM_COPYDATA) return false;

  const COPYDATASTRUCT *cds =
      reinterpret_cast<const COPYDATASTRUCT *>(msg->lParam);
  if (cds == nullptr) return false;

  RequestKind kind = RequestKind::None;
  switch (cds->dwData) {
  case kQueryFileOpen:
    kind = RequestKind::IsOpen;
    break;
  case kQueryFileState:
    kind = RequestKind::State;
    break;
  case kRequestExport:
    kind = RequestKind::Export;
    break;
  case kRequestSave:
    kind = RequestKind::Save;
    break;
  case kShortcutsChanged:
    kind = RequestKind::ShortcutsChanged;
    break;
  case kShortcutsDlgOpen:
    kind = RequestKind::ShortcutsDlgOpen;
    break;
  case kQSpiceSettingsChanged:
    kind = RequestKind::QSpiceSettingsChanged;
    break;
  case kPrefsChanged:
    kind = RequestKind::PrefsChanged;
    break;
  case kBuiltInsChanged:
    kind = RequestKind::BuiltInsChanged;
    break;
  case kColorPrefsDlgOpen:
    kind = RequestKind::ColorPrefsDlgOpen;
    break;
  case kRecentColorsChanged:
    kind = RequestKind::RecentColorsChanged;
    break;
  case kLibLinkKindChanged:
    kind = RequestKind::LibLinkKindChanged;
    break;
  default:
    return false; // not ours -- QUX sends some too
  }

  if (cds->lpData == nullptr || cds->cbData < sizeof(wchar_t)) return false;

  // Length from the byte count, not the terminator: never read past
  // what the sender said it sent.
  const qsizetype chars =
      static_cast<qsizetype>(cds->cbData / sizeof(wchar_t)) - 1;
  const QString payload =
      QString::fromWCharArray(static_cast<const wchar_t *>(cds->lpData), chars);

  request.kind = kind;
  request.path = payload;

  if (kind == RequestKind::Export) {
    const qsizetype eol = payload.indexOf(QLatin1Char('\n'));
    if (eol < 0) return false;
    request.path   = payload.left(eol);
    request.target = payload.mid(eol + 1);
  }

  return true;
#else
  Q_UNUSED(message);
  return false;
#endif
}

bool isQuery(void *message, QString &path) {
  Request request;
  if (!parseRequest(message, request)) return false;
  if (request.kind != RequestKind::IsOpen) return false;

  path = request.path;
  return true;
}

bool samePath(const QString &a, const QString &b) {
  if (a.isEmpty() || b.isEmpty()) return false;

  const QString ca = QDir::cleanPath(QFileInfo(a).absoluteFilePath());
  const QString cb = QDir::cleanPath(QFileInfo(b).absoluteFilePath());
  return ca.compare(cb, Qt::CaseInsensitive) == 0;
}

namespace {

// Switches are matched without regard to case: -Version works too.
bool is(const QString &arg, const char *name) {
  return arg.compare(QLatin1String(name), Qt::CaseInsensitive) == 0;
}

} // namespace

StartArgs parseStartArgs(const QStringList &args) {
  StartArgs parsed;

  for (qsizetype i = 0; i < args.size(); ++i) {
    const QString &arg = args.at(i);

    // --version and --help too, as QSchView spells them.
    if (is(arg, kVersionSwitch) || is(arg, "--version")) {
      parsed.version = true;
      continue;
    }
    if (is(arg, kHelpSwitch) || is(arg, "--help") ||
        arg == QLatin1String("-?") || arg == QLatin1String("/?")) {
      parsed.help = true;
      continue;
    }
    if (is(arg, kCopySwitch)) {
      parsed.copy = true;
      continue;
    }
    if (is(arg, kDemoSwitch)) {
      parsed.demo = true;
      continue;
    }

    // The switches that take a value.
    QString *value = nullptr;
    if (is(arg, kNewSwitch)) value = &parsed.newKind;
    else if (is(arg, kPosSwitch)) value = &parsed.pos;
    else if (is(arg, kParentSwitch)) value = &parsed.parentPath;
    else if (is(arg, kFromSwitch)) value = &parsed.fromPath;
    else if (is(arg, kFolderSwitch)) value = &parsed.folder;
    if (value != nullptr) {
      if (i + 1 >= args.size()) {
        parsed.errors << QObject::tr("%1 needs a value.").arg(arg);
        continue;
      }
      *value = args.at(++i);
      continue;
    }

    if (arg.startsWith(QLatin1Char('-'))) {
      parsed.errors << QObject::tr("Unknown argument: %1").arg(arg);
      continue;
    }

    if (!parsed.path.isEmpty()) {
      parsed.errors << QObject::tr("Only one file can be given. %1 is one "
                                   "too many.")
                           .arg(arg);
      continue;
    }
    parsed.path = arg;
  }

  if (!parsed.newKind.isEmpty()) {
    parsed.newKind = parsed.newKind.toLower();
    if (parsed.newKind != QLatin1String("sch") &&
        parsed.newKind != QLatin1String("sym"))
      parsed.errors
          << QObject::tr("-new takes sch or sym, not %1.").arg(parsed.newKind);
  }

  if (!parsed.newKind.isEmpty() && !parsed.path.isEmpty())
    parsed.errors << QObject::tr("Give a file or -new but not both.");

  // Only schematics and symbols open from the command line.  Text files
  // are an error here (Robert, 2026-12-10) though File > Open sends them
  // to the editor for text files.
  if (!parsed.path.isEmpty()) {
    const QFileInfo info(parsed.path);
    const QString   suffix = info.suffix().toLower();
    const QString   shown  = QDir::toNativeSeparators(parsed.path);
    if (suffix != QLatin1String("qsch") && suffix != QLatin1String("qsym"))
      parsed.errors << QObject::tr("%1 is not a schematic (.qsch) or a "
                                   "symbol (.qsym).")
                           .arg(shown);
    else if (!info.isFile())
      parsed.errors << QObject::tr("%1 does not exist.").arg(shown);
  }

  return parsed;
}

QString usageText() {
  return QObject::tr(
      "Usage:  QSchEdit [file] [-new sch|sym]\n"
      "        QSchEdit -version\n"
      "        QSchEdit -help\n"
      "\n"
      "  file       A schematic (.qsch) or symbol (.qsym) to open.\n"
      "  -new sch   Start with a new, untitled schematic.\n"
      "  -new sym   Start with a new, untitled symbol.\n"
      "  -version   Show the version information and stop.\n"
      "  -help      Show this list and stop.\n"
      "\n"
      "With no file and no -new, QSchEdit starts with a new, untitled "
      "schematic.\n");
}

} // namespace AppInstances
