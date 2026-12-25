#include "IpcViewer.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

// Inside the block too: it brings in Qt headers of its own.
#include <SchStringDecode.h>

#ifdef Q_OS_WIN
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <objbase.h>
#include <propsys.h>
#include <propvarutil.h>
#include <shellapi.h>
// PKEY_AppUserModel_ID defined here, not looked for in a library.
#include <initguid.h>
#include <propkey.h>

#include <vector>

// SHGetPropertyStoreForWindow and InitPropVariantFromString -- see
// applyTaskbarAppId().
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "propsys.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#endif

namespace sch::link {

namespace {

// How long a launched viewer has to check in before it is taken to have
// failed and another may be started.
constexpr qint64 kCheckInGraceMs = 15000;

// For each message sent to the viewer.
constexpr unsigned kSendTimeoutMs = 2000;

}   // namespace

bool IpcViewer::isOpen() const {
#ifdef Q_OS_WIN
  if (viewerHwnd != 0 && IsWindow(reinterpret_cast<HWND>(viewerHwnd)))
    return true;
#endif
  return launchedAt.isValid() && launchedAt.elapsed() < kCheckInGraceMs;
}

namespace {

// See IpcViewer::setTaskbarAppId().
QString taskbarAppId;

} // namespace

void IpcViewer::setTaskbarAppId(const QString &appId) { taskbarAppId = appId; }

void IpcViewer::checkedIn(quintptr hwnd) {
  viewerHwnd = hwnd;
  launchedAt.invalidate();
  applyTaskbarAppId();
}

void IpcViewer::applyTaskbarAppId() const {
#ifdef Q_OS_WIN
  if (taskbarAppId.isEmpty()) return;

  const HWND frame = reinterpret_cast<HWND>(rootHwnd());
  if (frame == nullptr) return;

  IPropertyStore *store = nullptr;
  HRESULT result = SHGetPropertyStoreForWindow(frame, IID_PPV_ARGS(&store));
  if (SUCCEEDED(result)) {
    PROPVARIANT value;
    result = InitPropVariantFromString(
        reinterpret_cast<PCWSTR>(taskbarAppId.utf16()), &value);
    if (SUCCEEDED(result)) {
      result = store->SetValue(PKEY_AppUserModel_ID, value);
      if (SUCCEEDED(result)) result = store->Commit();
      PropVariantClear(&value);
    }
    store->Release();
  }

  // Whether it took, for the diagnostic report: It is another program's
  // window.
  if (SUCCEEDED(result))
    qInfo().noquote() << "Waveform viewer: Taskbar app ID set to"
                      << taskbarAppId;
  else
    qWarning().noquote() << "Waveform viewer: Taskbar app ID not set, HRESULT"
                         << QStringLiteral("0x%1").arg(
                                static_cast<quint32>(result), 8, 16,
                                QLatin1Char('0'));
#endif
}

void IpcViewer::removeTaskbarAppId() const {
#ifdef Q_OS_WIN
  if (taskbarAppId.isEmpty()) return;

  const HWND frame = reinterpret_cast<HWND>(rootHwnd());
  if (frame == nullptr) return;

  // An empty value removes the property.
  IPropertyStore *store = nullptr;
  if (FAILED(SHGetPropertyStoreForWindow(frame, IID_PPV_ARGS(&store)))) return;
  PROPVARIANT empty;
  PropVariantInit(&empty);
  if (SUCCEEDED(store->SetValue(PKEY_AppUserModel_ID, empty))) store->Commit();
  store->Release();
#endif
}

void IpcViewer::closed() {
  viewerHwnd = 0;
  launchedAt.invalidate();
}

bool IpcViewer::launch(const QString &quxExe, quintptr schematicHwnd,
    const ipcmsg::Rect &rect, const QString &qraw, qint64 simPid,
    QString &error) {
  // EXACTLY as QSpice writes it -- the HWND in decimal, the rectangle as
  // one argument, the path ALWAYS quoted. QProcess would quote the path
  // only if it held a space, and QUX may parse its own command line.
  commandLine =
      QStringLiteral("-viewer %1 %2 \"%3\" -simProcessID %4")
          .arg(QString::number(static_cast<qulonglong>(schematicHwnd)),
              rect.toString(), QDir::toNativeSeparators(qraw),
              QString::number(simPid));

  QProcess process;
  process.setProgram(quxExe);
  process.setWorkingDirectory(QFileInfo(qraw).absolutePath());
#ifdef Q_OS_WIN
  process.setNativeArguments(commandLine);
#else
  process.setArguments(QProcess::splitCommand(commandLine));
#endif

  launchedPid = 0;
  if (!process.startDetached(&launchedPid)) {
    error = QStringLiteral("Could not start the waveform viewer (%1).")
                .arg(QDir::toNativeSeparators(quxExe));
    return false;
  }

  viewerHwnd = 0;
  launchedAt.start();
  return true;
}

qintptr IpcViewer::send(unsigned msg) const {
#ifdef Q_OS_WIN
  if (viewerHwnd == 0) return 0;

  const HWND target = reinterpret_cast<HWND>(viewerHwnd);
  if (!IsWindow(target)) return 0;

  DWORD_PTR answer = 0;
  if (SendMessageTimeoutW(target, msg, 0, 0, SMTO_ABORTIFHUNG | SMTO_NORMAL,
          kSendTimeoutMs, &answer) == 0)
    return 0;

  return static_cast<qintptr>(answer);
#else
  Q_UNUSED(msg);
  return 0;
#endif
}

namespace {

#ifdef Q_OS_WIN

// The windows of process `pid` that a user would call its windows:
// visible, top-level and unowned.
struct PidWindows {
  DWORD             pid = 0;
  std::vector<HWND> found;
};

BOOL CALLBACK collectPidWindow(HWND hwnd, LPARAM param) {
  PidWindows *search = reinterpret_cast<PidWindows *>(param);

  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid != search->pid) return TRUE;
  if (!IsWindowVisible(hwnd)) return TRUE;
  if (GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;

  search->found.push_back(hwnd);
  return TRUE;
}

#endif   // Q_OS_WIN

}   // namespace

quintptr IpcViewer::rootHwnd() const {
#ifdef Q_OS_WIN
  if (viewerHwnd == 0) return 0;

  const HWND hwnd = reinterpret_cast<HWND>(viewerHwnd);
  if (!IsWindow(hwnd)) return 0;

  const HWND root = GetAncestor(hwnd, GA_ROOT);
  return reinterpret_cast<quintptr>(root != nullptr ? root : hwnd);
#else
  return viewerHwnd;
#endif
}

void IpcViewer::closeViewer(int waitMs) {
#ifdef Q_OS_WIN
  const quintptr frame = rootHwnd();

  // Its process, found BEFORE the close: afterwards the window is gone.
  HANDLE process = nullptr;
  if (waitMs > 0) {
    DWORD pid = static_cast<DWORD>(launchedPid);
    if (frame != 0)
      GetWindowThreadProcessId(reinterpret_cast<HWND>(frame), &pid);
    if (pid != 0) process = OpenProcess(SYNCHRONIZE, FALSE, pid);
  }

  if (frame != 0) {
    removeTaskbarAppId();
    PostMessageW(reinterpret_cast<HWND>(frame), WM_CLOSE, 0, 0);
  } else if (launchedPid != 0) {
    // Launched here, never checked in: found by its process.
    PidWindows search;
    search.pid = static_cast<DWORD>(launchedPid);
    EnumWindows(collectPidWindow, reinterpret_cast<LPARAM>(&search));

    for (HWND window : search.found) PostMessageW(window, WM_CLOSE, 0, 0);
  }

  if (process != nullptr) {
    WaitForSingleObject(process, static_cast<DWORD>(waitMs));
    CloseHandle(process);
  }
#else
  Q_UNUSED(waitMs);
#endif

  closed();
  launchedPid = 0;
}

qintptr IpcViewer::request(quintptr which, const QString &expression) const {
#ifdef Q_OS_WIN
  if (viewerHwnd == 0) return 0;

  const HWND target = reinterpret_cast<HWND>(viewerHwnd);
  if (!IsWindow(target)) return 0;

  bool       fits  = false;
  QByteArray bytes = sch::core::encodeCp1252(expression, &fits);
  if (!fits) bytes = expression.toUtf8();
  bytes.append('\0');

  // dwData and the counted NUL are not needed -- see the header -- but
  // cost nothing.
  COPYDATASTRUCT data{};
  data.dwData = static_cast<ULONG_PTR>(which);
  data.cbData = static_cast<DWORD>(bytes.size());
  data.lpData = bytes.data();

  DWORD_PTR answer = 0;
  if (SendMessageTimeoutW(target, WM_COPYDATA, static_cast<WPARAM>(which),
          reinterpret_cast<LPARAM>(&data), SMTO_ABORTIFHUNG | SMTO_NORMAL,
          kSendTimeoutMs, &answer) == 0)
    return 0;

  return static_cast<qintptr>(answer);
#else
  Q_UNUSED(which);
  Q_UNUSED(expression);
  return 0;
#endif
}

bool IpcViewer::canPlot(const QString &expression) const {
  return request(1, expression) == 1;
}

bool IpcViewer::plot(const QString &expression) const {
  return request(2, expression) == 1;
}

bool IpcViewer::post(unsigned msg, quint64 wParam, qint64 lParam) const {
#ifdef Q_OS_WIN
  if (viewerHwnd == 0) return false;

  const HWND target = reinterpret_cast<HWND>(viewerHwnd);
  if (!IsWindow(target)) return false;

  return PostMessageW(target, msg, static_cast<WPARAM>(wParam),
             static_cast<LPARAM>(lParam)) != 0;
#else
  Q_UNUSED(msg);
  Q_UNUSED(wParam);
  Q_UNUSED(lParam);
  return false;
#endif
}

bool IpcViewer::onScreen(const ipcmsg::Rect &rect) {
  if (!rect.isValid()) return false;

#ifdef Q_OS_WIN
  // Its top-left corner region, where the title bar is: a window whose
  // title bar is off every screen cannot be moved back by the user.
  RECT probe;
  probe.left   = rect.left;
  probe.top    = rect.top;
  probe.right  = rect.left + 100;
  probe.bottom = rect.top + 30;
  return MonitorFromRect(&probe, MONITOR_DEFAULTTONULL) != nullptr;
#else
  return true;
#endif
}

ipcmsg::Rect IpcViewer::windowRect(quintptr hwnd) {
  ipcmsg::Rect rect;

#ifdef Q_OS_WIN
  RECT r;
  if (GetWindowRect(reinterpret_cast<HWND>(hwnd), &r) == 0) return rect;

  rect.left   = r.left;
  rect.top    = r.top;
  rect.right  = r.right;
  rect.bottom = r.bottom;
#else
  Q_UNUSED(hwnd);
#endif

  return rect;
}

}   // namespace sch::link
