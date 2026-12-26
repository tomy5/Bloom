#define NOMINMAX
#include "Output.h"
#include "Renderer.h"
#include "Shell.h"
#include <algorithm>
#include <cmath>
#include <future>
#include <memory>
#include <shellapi.h>
#include <string>
#include <vector>
#include <windows.h>
#include <wtsapi32.h>
using namespace std;

static HWND control, host;
static UINT recreated;
static bool dirty = true, paused = false, locked = false, sleeping = false;
static NOTIFYICONDATAW tray = {};
static wstring executable;
static ComPtr<ID3DBlob> vertex, pixel;
static const wchar_t *settings = L"Software\\Bloom";
static const wchar_t *startup =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
struct Profile {
  unsigned mask = 0x1fffff, theme = 0, interval = 300;
  float speed = 1, light = 1, quality = 1;
  bool automatic = true, battery = true;
};
struct Prepared {
  Scene recipe;
  unique_ptr<World, decltype(&worldFree)> world;
  Prepared(Scene s) : recipe(s), world(worldCreate(s.kind, s.seed), worldFree) {
    if (world)
      worldStep(world.get(), 0);
  }
};
static void persist(wstring name, const void *data, DWORD bytes) {
  RegSetKeyValueW(HKEY_CURRENT_USER, settings, name.c_str(), REG_BINARY, data,
                  bytes);
}
static void load(wstring name, void *data, DWORD bytes) {
  RegGetValueW(HKEY_CURRENT_USER, settings, name.c_str(), RRF_RT_REG_BINARY,
               nullptr, data, &bytes);
}
struct Screen {
  HWND window = nullptr;
  RECT rect;
  wstring id;
  Profile prefs;
  unique_ptr<Renderer> renderer;
  Prepared scene{Scene{1, 0.37f, 0, 0}};
  future<Prepared> next;
  vector<Scene> history, banned, stars;
  float time = 0, age = 0, adaptive = 1;
  ULONGLONG last = 0;
  bool requested = true;
  unsigned version = 0, pending = 0;
  Screen(HMONITOR monitor) {
    MONITORINFOEXW m = {};
    m.cbSize = sizeof(m);
    GetMonitorInfoW(monitor, &m);
    rect = m.rcMonitor;
    id = m.szDevice;
    load(id, &prefs, sizeof prefs);
    if (!prefs.mask || prefs.theme > 6 ||
        !(prefs.quality >= 0.4f && prefs.quality <= 1))
      prefs = Profile{};
    auto restore = [&](wstring key, vector<Scene> &items) {
      Scene saved[48] = {};
      DWORD bytes = sizeof saved;
      if (RegGetValueW(HKEY_CURRENT_USER, settings, (id + key).c_str(),
                       RRF_RT_REG_BINARY, nullptr, saved,
                       &bytes) == ERROR_SUCCESS)
        for (unsigned i = 0; i < bytes / sizeof(Scene); i++)
          if (saved[i].kind >= 0 && saved[i].kind < 21 && saved[i].seed >= 0 &&
              saved[i].seed <= 1)
            items.push_back(saved[i]);
    };
    restore(L".history", history);
    restore(L".bans", banned);
    restore(L".stars", stars);
    POINT p = {rect.left, rect.top};
    ScreenToClient(host, &p);
    window = CreateWindowExW(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                             L"Bloom.Canvas", nullptr,
                             WS_CHILD | WS_VISIBLE | WS_DISABLED, p.x, p.y,
                             rect.right - rect.left, rect.bottom - rect.top,
                             host, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window)
      throw runtime_error("Explorer host unavailable");
    renderer = make_unique<Renderer>(window, vertex.Get(), pixel.Get());
  }
  ~Screen() {
    renderer.reset();
    if (IsWindow(window))
      DestroyWindow(window);
  }
  void remember(vector<Scene> &items, wstring suffix) {
    auto s = scene.recipe;
    items.erase(remove_if(items.begin(), items.end(),
                          [&](Scene i) {
                            return i.kind == s.kind && i.seed == s.seed;
                          }),
                items.end());
    items.push_back(s);
    if (items.size() > 48)
      items.erase(items.begin());
    persist(id + suffix, items.data(), DWORD(items.size() * sizeof(Scene)));
  }
  void tick(bool unplugged) {
    if (!IsWindow(window)) {
      dirty = true;
      return;
    }
    if (covered(rect, host)) {
      last = 0;
      return;
    }
    bool eco = unplugged && prefs.battery;
    bool solid = scene.recipe.kind == 6 || scene.recipe.kind == 7;
    auto now = GetTickCount64();
    if (now - last < (eco ? 95 : solid || adaptive < 0.8 ? 62 : 39))
      return;
    float dt = last ? min(0.2f, (now - last) * 0.001f) : 0;
    last = now;
    time += dt;
    age += dt * prefs.speed;
    if (prefs.automatic && time >= prefs.interval)
      requested = true;
    bool changing = false;
    if (next.valid() &&
        next.wait_for(chrono::seconds(0)) == future_status::ready) {
      auto fresh = next.get();
      if (pending == version) {
        scene = std::move(fresh);
        time = age = 0;
        changing = true;
        requested = false;
        remember(history, L".history");
      }
    }
    if (requested && !next.valid()) {
      pending = version;
      next = async(launch::async,
                   [a = history, b = banned, mask = prefs.mask,
                    seed = unsigned(now) ^ unsigned(uintptr_t(window))] {
                     return Prepared(discover(mask, a.data(), int(a.size()),
                                              b.data(), int(b.size()), seed));
                   });
    }
    int w = rect.right - rect.left, h = rect.bottom - rect.top;
    float scale = min({adaptive, prefs.quality, eco ? 0.56f : 1.f,
                       sqrtf((solid ? 460000.f : 2600000.f) / (float(w) * h))});
    renderer->draw(max(1, int(w * scale)), max(1, int(h * scale)), scene.recipe,
                   age, dt * prefs.speed, scene.world.get(), changing,
                   prefs.theme, prefs.light);
    auto elapsed = GetTickCount64() - now;
    if (elapsed > 40)
      adaptive = max(0.45f, adaptive - 0.1f);
    else if (elapsed < 9 && now % 5000 < 65)
      adaptive = min(1.f, adaptive + 0.05f);
  }
};
static vector<unique_ptr<Screen>> screens;
static unsigned selected = 0;
static void rebuild() {
  screens.clear();
  host = wallpaperHost();
  if (!host) {
    dirty = true;
    return;
  }
  vector<HMONITOR> list;
  EnumDisplayMonitors(
      nullptr, nullptr,
      [](HMONITOR m, HDC, LPRECT, LPARAM l) -> BOOL {
        reinterpret_cast<vector<HMONITOR> *>(l)->push_back(m);
        return TRUE;
      },
      LPARAM(&list));
  for (auto m : list)
    screens.push_back(make_unique<Screen>(m));
  selected = 0;
  dirty = false;
}
static wstring title(int k) {
  string s = sceneName(k);
  return {s.begin(), s.end()};
}
static void menu() {
  HMENU main = CreatePopupMenu();
  auto add = [](HMENU parent, UINT id, wstring label, bool mark = false) {
    AppendMenuW(parent, MF_STRING | (mark ? MF_CHECKED : 0), id, label.c_str());
  };
  auto sub = [&](const wchar_t *label) {
    HMENU h = CreatePopupMenu();
    AppendMenuW(main, MF_POPUP, UINT_PTR(h), label);
    return h;
  };
  Screen *s = screens.empty() ? nullptr : screens[selected].get();
  if (s) {
    auto &p = s->prefs;
    auto displays = sub(L"ディスプレイ");
    for (unsigned i = 0; i < screens.size(); i++)
      add(displays, 300 + i, screens[i]->id, i == selected);
    add(main, 2, paused ? L"再開" : L"一時停止");
    add(main, 3, L"次の風景へ");
    add(main, 40, L"プレビューと条件");
    add(main, 41, L"高解像度PNGを保存…");
    add(main, 42, L"探索履歴と除外を消去");
    add(main, 4, L"自動探索", p.automatic);
    add(main, 5, L"バッテリー使用時に省電力", p.battery);
    add(main, 6,
        title(s->scene.recipe.kind) + L" · " +
            to_wstring(s->scene.recipe.seed) + L" を保存");
    add(main, 7, L"現在の風景を除外");
    auto stars = sub(L"お気に入り");
    for (unsigned i = 0; i < s->stars.size(); i++)
      add(stars, 200 + i,
          title(s->stars[i].kind) + L" · " + to_wstring(s->stars[i].seed));
    auto types = sub(L"図形");
    const wchar_t *categories[] = {L"すべて", L"フラクタル", L"カオス・力学系",
                                   L"自己組織化", L"幾何学・複素関数"};
    for (int i = 0; i < 5; i++)
      add(types, 10 + i, categories[i]);
    for (int i = 0; i < 21; i++)
      add(types, 100 + i, title(i), p.mask & (1u << i));
    auto colors = sub(L"色彩");
    const wchar_t *names[] = {L"自動",   L"星雲",         L"苔と翡翠", L"琥珀",
                              L"紫水晶", L"モノクローム", L"白金"};
    for (int i = 0; i < 7; i++)
      add(colors, 20 + i, names[i], p.theme == unsigned(i));
    add(main, 30, L"ゆっくり", p.speed < 1);
    add(main, 31, L"明るさ 70%", p.light < 1);
    add(main, 32, L"軽量描画", p.quality < 1);
    add(main, 33, L"切り替え間隔 1 分", p.interval == 60);
  } else
    add(main, 9, L"壁紙ホストを再検出");
  bool login =
      RegGetValueW(HKEY_CURRENT_USER, startup, L"Bloom", RRF_RT_REG_SZ,
                   nullptr, nullptr, nullptr) == ERROR_SUCCESS;
  add(main, 8, L"ログイン時に起動", login);
  add(main, 1, L"終了");
  POINT pt;
  GetCursorPos(&pt);
  SetForegroundWindow(control);
  int id = TrackPopupMenu(main, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0,
                          control, nullptr);
  DestroyMenu(main);
  if (id == 1) {
    PostQuitMessage(0);
    return;
  }
  if (id == 8) {
    wstring path = L"\"" + executable + L"\"";
    if (login)
      RegDeleteKeyValueW(HKEY_CURRENT_USER, startup, L"Bloom");
    else
      RegSetKeyValueW(HKEY_CURRENT_USER, startup, L"Bloom", REG_SZ,
                      path.c_str(), DWORD((path.size() + 1) * 2));
  }
  if (id == 9)
    dirty = true;
  if (!s)
    return;
  auto &p = s->prefs;
  if (id == 40 || id == 41) {
    auto &r = *s->renderer;
    if (!r.back)
      return;
    try {
      if (id == 40)
        Capture(r).preview(title(s->scene.recipe.kind) + L"   seed " +
                           to_wstring(s->scene.recipe.seed) + L"   " +
                           to_wstring(s->age) + L"s");
      else {
        float factor = 3840.f / max(r.width, r.height);
        r.draw(int(r.width * factor), int(r.height * factor), s->scene.recipe,
               s->age, 0, s->scene.world.get(), false, p.theme, p.light);
        Capture(r).save(control);
      }
    } catch (const exception &e) {
      MessageBoxA(control, e.what(), "Bloom", MB_ICONERROR);
    }
  }
  if (id == 42) {
    s->history.clear();
    s->banned.clear();
    s->version++;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, settings,
                       (s->id + L".history").c_str());
    RegDeleteKeyValueW(HKEY_CURRENT_USER, settings, (s->id + L".bans").c_str());
  }
  if (id == 2)
    paused = !paused;
  if (id == 3)
    s->requested = true;
  if (id == 4)
    p.automatic = !p.automatic;
  if (id == 5)
    p.battery = !p.battery;
  if (id == 6)
    s->remember(s->stars, L".stars");
  if (id == 7) {
    s->remember(s->banned, L".bans");
    s->version++;
    s->requested = true;
  }
  if (id >= 10 && id <= 14) {
    unsigned masks[] = {0x1fffff, 511, 63 << 9, 7 << 15, 7 << 18};
    p.mask = masks[id - 10];
  }
  if (id >= 100 && id < 121) {
    unsigned bit = 1u << (id - 100);
    p.mask = p.mask == 0x1fffff ? bit : p.mask ^ bit;
    if (!p.mask)
      p.mask = bit;
  }
  if ((id >= 10 && id <= 14) || (id >= 100 && id < 121)) {
    s->requested = true;
    s->version++;
  }
  if (id >= 20 && id <= 26)
    p.theme = id - 20;
  if (id == 30)
    p.speed = p.speed < 1 ? 1 : 0.5f;
  if (id == 31)
    p.light = p.light < 1 ? 1 : 0.7f;
  if (id == 32)
    p.quality = p.quality < 1 ? 1 : 0.6f;
  if (id == 33)
    p.interval = p.interval == 60 ? 300 : 60;
  if (id >= 200 && id < 248 && !s->next.valid()) {
    s->pending = ++s->version;
    s->next =
        async(launch::async, [r = s->stars[id - 200]] { return Prepared(r); });
  }
  if (id >= 300 && id < 300 + int(screens.size()))
    selected = id - 300;
  persist(s->id, &p, sizeof p);
}
static LRESULT CALLBACK events(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == recreated) {
    Shell_NotifyIconW(NIM_ADD, &tray);
    dirty = true;
  }
  if (m == WM_DISPLAYCHANGE || m == WM_DPICHANGED)
    dirty = true;
  if (m == WM_APP + 1 && (l == WM_RBUTTONUP || l == WM_LBUTTONUP))
    menu();
  if (m == WM_WTSSESSION_CHANGE) {
    if (w == WTS_SESSION_LOCK)
      locked = true;
    if (w == WTS_SESSION_UNLOCK)
      locked = false;
  }
  if (m == WM_POWERBROADCAST) {
    if (w == PBT_APMSUSPEND)
      sleeping = true;
    if (w == PBT_APMRESUMEAUTOMATIC) {
      sleeping = false;
      dirty = true;
    }
  }
  if (m == WM_DESTROY)
    PostQuitMessage(0);
  return DefWindowProcW(h, m, w, l);
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  wchar_t file[32768];
  GetModuleFileNameW(nullptr, file, 32768);
  executable = file;
  auto shader =
      executable.substr(0, executable.find_last_of(L'\\') + 1) + L"Art.hlsl";
  bool test = wstring(args) == L"--test";
  int status = 0;
  try {
    vertex = compile(shader.c_str(), "vs", "vs_5_0");
    pixel = compile(shader.c_str(), "ps", "ps_5_0");
    if (test)
      return 0;
    if (!CreateMutexW(nullptr, FALSE, L"Local\\Bloom.Tray") ||
        GetLastError() == ERROR_ALREADY_EXISTS)
      return 0;
    WNDCLASSW c = {};
    c.hInstance = instance;
    c.lpszClassName = L"Bloom.Host";
    c.lpfnWndProc = events;
    RegisterClassW(&c);
    WNDCLASSW canvas = {};
    canvas.hInstance = instance;
    canvas.lpszClassName = L"Bloom.Canvas";
    canvas.lpfnWndProc = DefWindowProcW;
    RegisterClassW(&canvas);
    recreated = RegisterWindowMessageW(L"TaskbarCreated");
    control = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, L"Bloom",
                              WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance,
                              nullptr);
    tray.cbSize = sizeof tray;
    tray.hWnd = control;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tray.uCallbackMessage = WM_APP + 1;
    tray.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy(tray.szTip, L"Bloom");
    if (!Shell_NotifyIconW(NIM_ADD, &tray))
      throw runtime_error("Tray unavailable");
    WTSRegisterSessionNotification(control, NOTIFY_FOR_THIS_SESSION);
    for (;;) {
      MSG m;
      while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT)
          goto done;
        TranslateMessage(&m);
        DispatchMessageW(&m);
      }
      if (!paused && !locked && !sleeping) {
        if (dirty || !IsWindow(host))
          rebuild();
        SYSTEM_POWER_STATUS p = {};
        GetSystemPowerStatus(&p);
        for (auto &s : screens)
          s->tick(p.ACLineStatus == 0 || p.SystemStatusFlag);
      }
      MsgWaitForMultipleObjects(0, nullptr, FALSE,
                                dirty                          ? 3000
                                : paused || sleeping || locked ? 500
                                                               : 20,
                                QS_ALLINPUT);
    }
  } catch (const exception &e) {
    if (!test)
      MessageBoxA(nullptr, e.what(), "Bloom", MB_ICONERROR);
    else
      fprintf(stderr, "%s\n", e.what());
    status = 1;
  }
done:
  screens.clear();
  Shell_NotifyIconW(NIM_DELETE, &tray);
  WTSUnRegisterSessionNotification(control);
  return status;
}
