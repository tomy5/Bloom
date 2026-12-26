#pragma once
#include <windows.h>
// Explorer's WorkerW layout is undocumented. Never reparent the icon view.
inline HWND wallpaperHost() {
  HWND shell = FindWindowW(L"Progman", nullptr);
  if (!shell)
    return nullptr;
  DWORD_PTR result;
  SendMessageTimeoutW(shell, 0x052c, 13, 1, SMTO_ABORTIFHUNG, 1000, &result);
  HWND target = nullptr;
  if (FindWindowExW(shell, nullptr, L"SHELLDLL_DefView", nullptr))
    target = FindWindowExW(shell, nullptr, L"WorkerW", nullptr);
  if (!target) {
    for (HWND top = GetTopWindow(nullptr); top;
         top = GetWindow(top, GW_HWNDNEXT)) {
      if (FindWindowExW(top, nullptr, L"SHELLDLL_DefView", nullptr)) {
        target = FindWindowExW(nullptr, top, L"WorkerW", nullptr);
        break;
      }
    }
  }
  DWORD pid = 0, owner = 0;
  GetWindowThreadProcessId(shell, &pid);
  if (target)
    GetWindowThreadProcessId(target, &owner);
  return pid && pid == owner ? target : nullptr;
}
inline bool covered(RECT r, HWND host) {
  HWND f = GetForegroundWindow();
  RECT b;
  if (!f || f == host || f == GetShellWindow() || IsIconic(f) ||
      !GetWindowRect(f, &b))
    return false;
  DWORD pid = 0, desktop = 0;
  GetWindowThreadProcessId(f, &pid);
  GetWindowThreadProcessId(host, &desktop);
  return pid != desktop && pid != GetCurrentProcessId() && b.left <= r.left &&
         b.top <= r.top && b.right >= r.right && b.bottom >= r.bottom;
}
