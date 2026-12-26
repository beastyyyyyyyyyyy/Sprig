#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <cstdio>
using namespace Gdiplus;
using std::to_wstring;
using std::wstring;
using Tick = ULONGLONG;
constexpr UINT TrayEvent = WM_APP + 1, Reveal = WM_APP + 2;
constexpr WCHAR ClassName[] = L"SprigFocus.Primary.1";
constexpr int MaxMinutes = 180;
struct Config {
    int mins[4] = {25, 5, 15, 4}; // focus, short, long, rounds
    bool single = false, autoBreak = true, autoFocus = false, sound = true, mini = true;
    int opacity = 55;
    bool lowPower = false;
    bool celebrate = true;
    bool cheer = true;
    bool samePlan(const Config &b) const {
        return single == b.single && std::equal(mins, mins + 4, b.mins);
    }
};
const Config presets[] = {Config{}, {{50, 10, 30, 3}}, {{52, 17, 30, 3}}, {{10, 5, 15, 4}, true}};
const wchar_t *names[] = {L"Pomodoro", L"Deep work", L"52 / 17", L"Timer"};
int presetId(const Config &c) {
    if (c.single)
        return 3;
    for (int i = 0; i < 3; i++)
        if (c.samePlan(presets[i]))
            return i;
    return -1;
}
void choose(Config &c, int id) {
    std::copy_n(presets[id].mins, 4, c.mins);
    c.single = presets[id].single;
}

enum Phase { Focus, Short, Long };
struct Session {
    Config cfg;
    Phase phase = Focus;
    int round = 1, focusOverride = 0;
    Tick left = 25 * 60000, due = 0;
    bool running() const { return due != 0; }
    Tick length() const {
        return (phase == Focus && focusOverride ? focusOverride : cfg.mins[phase]) * 60000ULL;
    }
    const wchar_t *label() const {
        if (cfg.single)
            return left ? L"Timer" : L"Time’s up";
        return phase == Focus ? L"Focus" : phase == Short ? L"Break" : L"Long break";
    }
    void reset() {
        left = length();
        due = 0;
    }
    void restart() {
        phase = Focus;
        round = 1;
        reset();
    }
    void configure(Config next) {
        bool changed = !cfg.samePlan(next);
        cfg = next;
        if (changed) {
            focusOverride = 0;
            restart();
        }
    }
    void advance(Tick now, bool manual) {
        bool wasRunning = running();
        if (cfg.single) {
            due = 0;
            left = 0;
            return;
        }
        if (phase == Focus)
            phase = round >= cfg.mins[3] ? Long : Short;
        else {
            round = phase == Long ? 1 : round + 1;
            phase = Focus;
        }
        reset();
        if (manual ? wasRunning : (phase == Focus ? cfg.autoFocus : cfg.autoBreak))
            due = now + left;
    }
    bool update(Tick now) {
        if (!running())
            return false;
        if (now < due) {
            left = due - now;
            return false;
        }
        // Do not credit unattended sessions when waking from sleep.
        advance(now, false);
        return true;
    }
    void toggle(Tick now) {
        if (running()) {
            if (!update(now))
                due = 0;
        } else {
            if (!left)
                reset();
            due = now + left;
        }
    }
    bool minuteView() const { return cfg.lowPower && running() && left > 60000; }
    wstring display() const { return minuteView() ? to_wstring((left + 59999) / 60000) + L"m" : time(); }
    wstring time() const {
        unsigned secs = unsigned((left + 999) / 1000);
        wchar_t out[20];
        swprintf_s(out, L"%02u:%02u", secs / 60, secs % 60);
        return out;
    }
} timer;
Config draft;
HWND widget = nullptr, panel = nullptr;
HINSTANCE instance;
UINT explorerRestart;
NOTIFYICONDATAW tray{};
wstring file;
bool anchored = true;
POINT position{};
int scalePx(float logical, float scale) {
    return int(std::lround(logical * scale));
}
float scaleOf(HWND h) {
    return GetDpiForWindow(h) / 96.f;
}

int pref(LPCWSTR name, int fallback) {
    return int(GetPrivateProfileIntW(L"Sprig", name, fallback, file.c_str()));
}
void loadPrefs() {
    if (file.empty()) {
        PWSTR root = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &root)))
            return;
        file = wstring(root) + L"\\SprigTimer";
        CoTaskMemFree(root);
        CreateDirectoryW(file.c_str(), nullptr);
        file += L"\\settings.ini";
    }
    auto &c = timer.cfg;
    for (int i = 0; i < 4; i++)
        c.mins[i] =
            std::clamp(pref((L"Interval" + to_wstring(i)).c_str(), c.mins[i]), 1, i == 3 ? 8 : MaxMinutes);
    c.single = pref(L"Countdown", 0) != 0;
    c.autoBreak = pref(L"AutoBreak", 1) != 0;
    c.autoFocus = pref(L"AutoFocus", 0) != 0;
    c.sound = pref(L"Sound", 1) != 0;
    c.cheer = pref(L"Cheer", c.sound) != 0;
    c.celebrate = pref(L"Confetti", 1) != 0;
    c.lowPower = pref(L"LowPower", 0) != 0;
    c.mini = pref(L"Compact", 1) != 0;
    c.opacity = std::clamp(pref(L"Opacity", 55), 20, 100);
    anchored = pref(L"Dock", 1) != 0;
    position = {pref(L"X", 0), pref(L"Y", 0)};
    timer.restart();
}
void save() {
    if (file.empty())
        return;
    auto &c = timer.cfg;
    auto put = [](LPCWSTR k, int v) {
        WritePrivateProfileStringW(L"Sprig", k, to_wstring(v).c_str(), file.c_str());
    };
    for (int i = 0; i < 4; i++)
        put((L"Interval" + to_wstring(i)).c_str(), c.mins[i]);
    put(L"Countdown", c.single);
    put(L"AutoBreak", c.autoBreak);
    put(L"AutoFocus", c.autoFocus);
    put(L"Sound", c.sound);
    put(L"Compact", c.mini);
    put(L"Opacity", c.opacity);
    put(L"LowPower", c.lowPower);
    put(L"Cheer", c.cheer);
    put(L"Confetti", c.celebrate);
    put(L"Dock", anchored);
    put(L"X", position.x);
    put(L"Y", position.y);
}

// All drawing coordinates are in 96 dpi units.
constexpr DWORD bg = 0xff172420, surface = 0xff23342e, line = 0xff374c43, white = 0xfff4faf5,
                mint = 0xffa6efbd, dim = 0xffacc2b6, low = 0xff789084, peach = 0xffffc38e, ink = 0xff11291c;
struct Draw {
    Graphics &g;
    Draw(Graphics &canvas) : g(canvas) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
    }
    void box(float x, float y, float w, float h, float r, DWORD color, DWORD edge = 0) {
        GraphicsPath p;
        float d = r * 2;
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        SolidBrush b(color);
        g.FillPath(&b, &p);
        if (edge) {
            Pen pn(edge, 1);
            g.DrawPath(&pn, &p);
        }
    }
    void dot(float x, float y, float r, DWORD c) {
        SolidBrush b(c);
        g.FillEllipse(&b, x - r, y - r, 2 * r, 2 * r);
    }
    void stroke(float x, float y, float a, float b, float width, DWORD color) {
        Pen p(color, width);
        p.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g.DrawLine(&p, x, y, a, b);
    }
    void txt(const wstring &s, float x, float y, float size, DWORD color, bool center = false,
             bool bold = true) {
        Font f(bold ? L"Segoe UI Semibold" : L"Segoe UI", size, FontStyleRegular, UnitPixel);
        SolidBrush b(color);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetLineAlignment(StringAlignmentCenter);
        if (center)
            fmt.SetAlignment(StringAlignmentCenter);
        g.DrawString(s.c_str(), -1, &f, PointF(x, y), &fmt, &b);
    }
    void plant(float x, float y, float scale = 1) {
        auto state = g.Save();
        g.TranslateTransform(x, y);
        g.ScaleTransform(scale, scale);
        stroke(0, 6, 0, -6, 2.4f, 0xff84d99a);
        GraphicsPath a, b, p;
        a.AddBezier(0, 1, -9, 2, -14, -3, -14, -10);
        a.AddBezier(-14, -10, -4, -11, 0, -6, 0, 1);
        b.AddBezier(0, -4, -1, -14, 6, -17, 14, -17);
        b.AddBezier(14, -17, 14, -9, 9, -3, 0, -4);
        SolidBrush l(0xff68ce93), r(0xffc4f590), pot(0xffed956a);
        g.FillPath(&l, &a);
        g.FillPath(&r, &b);
        PointF pts[] = {{-10, 6}, {10, 6}, {8, 14}, {6, 16}, {-6, 16}, {-8, 14}};
        p.AddPolygon(pts, 6);
        g.FillPath(&pot, &p);
        box(-12, 4, 24, 5, 2, 0xffffbc88);
        g.Restore(state);
    }
    void ring(float x, float y, float r, float width, float ratio, DWORD color) {
        Pen base(0x48d4e2df, width), arc(color, width);
        arc.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
        g.DrawEllipse(&base, x - r, y - r, r * 2, r * 2);
        if (ratio > 0)
            g.DrawArc(&arc, x - r, y - r, r * 2, r * 2, -90.f, 360 * ratio);
    }
    void play(float x, float y, float r, DWORD c, bool hover) {
        dot(x, y, r, hover ? white : c);
        if (timer.running()) {
            box(x - 6, y - 7, 4, 14, 1.5f, ink);
            box(x + 2, y - 7, 4, 14, 1.5f, ink);
        } else {
            PointF pts[] = {{x - 4, y - 7}, {x + 7, y}, {x - 4, y + 7}};
            SolidBrush b(ink);
            Pen p(ink, 2.5f);
            p.SetLineJoin(LineJoinRound);
            g.FillPolygon(&b, pts, 3);
            g.DrawPolygon(&p, pts, 3);
        }
    }
};
constexpr int LargeW = 268, LargeH = 84, MiniW = 146, MiniH = 40, PanelW = 408, PanelH = 580;
int width() {
    return timer.cfg.mini ? MiniW : LargeW;
}
int height() {
    return timer.cfg.mini ? MiniH : LargeH;
}
int hot = 0, pressed = 0;
enum Action {
    Start = 1,
    Menu,
    Hide,
    Reset,
    Next,
    NewSet,
    Settings,
    Compact,
    Dock,
    Quit,
    Planner,
    EndStudy,
    EndDay,
    Plans,
    ReportQuick,
    LowPower,
    Extras,
    Back,
    AtSignIn,
    OnStartMenu,
    Celebrate,
    Cheer,
    Preview,
    Preset = 30
};
#include "Study.h"
#include "Compact.h"
void paintTimer(Graphics &g) {
    Draw d(g);
    DWORD accent = timer.phase == Focus && timer.left ? mint : peach;
    float w = float(width()), h = float(height());
    DWORD glass = (DWORD(timer.cfg.opacity * 255 / 100) << 24) | 0x000c1412;
    d.box(.5f, .5f, w - 1, h - 1, 21.f, glass, 0x26ffffff);
    float fraction = float(timer.left) / float(timer.length());
    bool wide = timer.time().size() > 5;
    d.ring(43, 42, 28, 3, fraction, accent);
    d.plant(43, 42);
    d.txt(timer.label(), 86, 24, 14, accent);
    if (!timer.cfg.single && timer.phase != Long) {
        int count = timer.cfg.mins[3];
        float step = count > 5 ? 6.f : 8.f;
        for (int i = 0; i < count; i++)
            d.dot(132 + i * step, 25, count > 5 ? 2.f : 2.6f, i < timer.round ? accent : 0xff486356);
    }
    d.txt(timer.display(), 84, 53, wide ? 28.f : 33.f, white);
    d.play(202, 42, 20, accent, hot == Start);
    if (hot == Menu)
        d.box(229, 25, 26, 34, 10, line);
    for (int i = -1; i <= 1; i++)
        d.dot(242, 42.f + i * 6, 1.8f, dim);
}

enum Field { ClosePanel = 1, Card = 2, Step = 6, Switch = 18, Alpha = 22, Cancel = 26, Apply = 27 };
constexpr int opacities[] = {30, 55, 75, 100};
int hover = 0, keyFocus = 0, down = 0;
bool viaKey = false;
wstring typing;
bool enabled(int n) {
    return !draft.single || !((n >= Step + 3 && n < Switch + 2));
}
struct Area {
    float x, y, w, h;
    bool contains(float a, float b) const { return a >= x && a < x + w && b >= y && b < y + h; }
};
Area area(int n) {
    if (n == ClosePanel)
        return {352, 16, 36, 36};
    if (n >= Card && n < Step)
        return {24.f + (n - Card) * 92, 94, 84, 60};
    if (n >= Step && n < Switch) {
        int k = n - Step, idx = k / 3, part = k % 3;
        return {24.f + idx % 2 * 188 +
                    (part == 0   ? 0
                     : part == 1 ? 38
                                 : 134),
                192.f + idx / 2 * 72, part == 1 ? 96.f : 38.f, 38};
    }
    if (n >= Switch && n < Alpha)
        return {24, 326.f + (n - Switch) * 32, 360, 32};
    if (n >= Alpha && n < Cancel)
        return {180.f + (n - Alpha) * 52, 468, 48, 32};
    return n == Cancel ? Area{24, 524, 108, 38} : Area{144, 524, 240, 38};
}
int panelHit(float x, float y) {
    for (int i = 1; i <= Apply; i++)
        if (enabled(i) && area(i).contains(x, y))
            return i;
    return 0;
}
bool isField(int n) {
    return n >= Step && n < Switch && (n - Step) % 3 == 1;
}
bool &option(int i) {
    if (i == 0)
        return draft.autoBreak;
    if (i == 1)
        return draft.autoFocus;
    if (i == 2)
        return draft.sound;
    return draft.mini;
}
void paintSettings(Graphics &g) {
    Draw d(g);
    g.Clear(bg);
    d.plant(35, 35, .8f);
    d.txt(L"Sprig", 58, 33, 23, white);
    d.txt(L"Timer settings", 127, 36, 14, dim, false, false);
    int state = down ? down : hover;
    if (state == ClosePanel)
        d.box(352, 16, 36, 36, 10, line);
    d.stroke(365, 29, 375, 39, 1.7f, dim);
    d.stroke(375, 29, 365, 39, 1.7f, dim);
    int sel = presetId(draft);
    d.txt(sel < 0 ? L"Study plan   ·   Custom" : L"Study plan", 24, 74, 14, white);
    const wchar_t *sub[] = {L"25 / 5 min", L"50 / 10 min", L"52 / 17 min", L"One shot"};
    for (int i = 0; i < 4; i++) {
        Area a = area(Card + i);
        bool chosen = sel == i;
        d.box(a.x, a.y, a.w, a.h, 11,
              chosen              ? 0xff294b39
              : state == Card + i ? line
                                  : surface,
              chosen ? mint : line);
        d.txt(names[i], a.x + 42, 113, 13, chosen ? mint : white, true);
        d.txt(sub[i], a.x + 42, 135, 12, chosen ? mint : dim, true, false);
    }
    const wchar_t *labels[] = {draft.single ? L"Duration (min)" : L"Focus (min)", L"Short break (min)",
                               L"Long break (min)", L"Rounds per set"};
    for (int i = 0; i < 4; i++) {
        int n = Step + 3 * i;
        Area a = area(n);
        bool on = enabled(n), chosen = keyFocus == n + 1;
        d.txt(labels[i], a.x, a.y - 15, 13, on ? dim : low);
        d.box(a.x, a.y, 172, 38, 10, on ? surface : bg, chosen ? mint : line);
        for (int j = 0; j < 3; j++) {
            Area r = area(n + j);
            float cx = r.x + r.w / 2, cy = r.y + 19;
            if (state == n + j)
                d.box(r.x + 2, r.y + 2, r.w - 4, 34, 8, line);
            if (j == 1) {
                d.txt(on ? (chosen && !typing.empty() ? typing : to_wstring(draft.mins[i])) : L"–", cx,
                      cy - 1, 17,
                      chosen ? mint
                      : on   ? white
                             : low,
                      true);
            } else {
                d.stroke(cx - 5, cy, cx + 5, cy, 1.6f, on ? mint : low);
                if (j == 2)
                    d.stroke(cx, cy - 5, cx, cy + 5, 1.6f, on ? mint : low);
            }
        }
    }
    const wchar_t *options[] = {L"Start breaks automatically", L"Start focus sessions automatically",
                                L"Interval chime", L"Compact widget"};
    for (int i = 0; i < 4; i++) {
        Area a = area(Switch + i);
        bool on = enabled(Switch + i), checked = on && option(i);
        float cy = a.y + 16;
        d.txt(options[i], 24, cy - 1, 14, !on ? low : state == Switch + i ? mint : white, false, false);
        d.box(346, cy - 10, 38, 20, 10, checked ? mint : on ? 0xff45594f : surface);
        d.dot(checked ? 374.f : 356.f, cy, 7, checked ? ink : on ? white : low);
    }
    d.txt(L"Background opacity", 24, 483, 14, white, false, false);
    for (int i = 0; i < 4; i++) {
        Area a = area(Alpha + i);
        bool chosen = opacities[i] == draft.opacity;
        d.box(a.x, a.y, a.w, a.h, 8,
              chosen               ? 0xff294b39
              : state == Alpha + i ? line
                                   : surface,
              chosen ? mint : line);
        d.txt(to_wstring(opacities[i]) + L"%", a.x + 24, 483, 13, chosen ? mint : dim, true);
    }
    d.box(24, 524, 108, 38, 11, state == Cancel ? line : surface);
    d.txt(L"Cancel", 78, 542, 14, white, true);
    d.box(144, 524, 240, 38, 11, state == Apply ? white : mint);
    bool reset = !timer.cfg.samePlan(draft);
    d.txt(reset ? L"Save and reset timer" : L"Save settings", 264, 542, 14, ink, true);
    if (viaKey && keyFocus) {
        auto a = area(keyFocus);
        Pen p(peach, 1);
        g.DrawRectangle(&p, a.x - 2, a.y - 2, a.w + 4, a.h + 4);
    }
}

ULONG_PTR graphicsToken = 0;
bool graphicsReady() {
    if (graphicsToken)
        return true;
    GdiplusStartupInput input;
    return GdiplusStartup(&graphicsToken, &input, nullptr) == Ok;
}
void render() {
    if (!IsWindowVisible(widget))
        return;
    float s = scaleOf(widget);
    SIZE sz = {scalePx(float(width()), s), scalePx(float(height()), s)};
    if (!canvas.resize(sz.cx, sz.cy))
        return;
    if (timer.cfg.mini)
        face.paint(canvas, s);
    else {
        if (!graphicsReady())
            return;
        Bitmap buffer(sz.cx, sz.cy, sz.cx * 4, PixelFormat32bppPARGB, (BYTE *)canvas.pixels);
        Graphics g(&buffer);
        g.Clear(0);
        g.ScaleTransform(s, s);
        paintTimer(g);
    }
    POINT zero = {};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(widget, nullptr, nullptr, &sz, canvas.dc, &zero, 0, &blend, ULW_ALPHA);
}
RECT workArea(POINT pt) {
    MONITORINFO info = {sizeof(info)};
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &info);
    return info.rcWork;
}
POINT fit(RECT r, POINT p, int w, int h) {
    return {std::clamp(p.x, r.left, std::max(r.left, r.right - w)),
            std::clamp(p.y, r.top, std::max(r.top, r.bottom - h))};
}
void place() {
    RECT r = workArea(anchored ? POINT{} : position);
    float s = scaleOf(widget);
    int w = scalePx(float(width()), s), h = scalePx(float(height()), s), pad = scalePx(16, s);
    if (anchored)
        position = {r.right - w - pad, r.top + pad};
    position = fit(r, position, w, h);
    SetWindowPos(widget, HWND_TOPMOST, position.x, position.y, w, h, SWP_NOACTIVATE);
    render();
}
void visible(bool show) {
    ShowWindow(widget, show ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (show)
        place();
    else
        canvas.release();
}
void tooltip() {
    wstring time = timer.running() ? to_wstring((timer.left + 59999) / 60000) + L" min left" : timer.time();
    wstring text = L"Sprig  •  " + wstring(timer.label()) + L"  " + time;
    if (!timer.running() && timer.left)
        text += timer.left == timer.length() ? L"  ·  Ready" : L"  ·  Paused";
    if (!active.empty())
        text += L"  ·  " + active;
    wcscpy_s(tray.szTip, text.c_str());
}
void addTray() {
    tray.cbSize = sizeof(tray);
    tray.hWnd = widget;
    tray.uID = 1;
    tray.uCallbackMessage = TrayEvent;
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    if (!tray.hIcon)
        tray.hIcon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                       GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    tooltip();
    if (Shell_NotifyIconW(NIM_ADD, &tray)) {
        tray.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &tray);
        KillTimer(widget, 2);
    } else
        SetTimer(widget, 2, 5000, nullptr);
}
bool detailedClock();
Tick wakeDelay(Tick remaining, bool exact, bool visibleWidget) {
    if (exact)
        return 1 + (remaining - 1) % 1000;
    if (visibleWidget)
        return std::min<Tick>(30000, 1 + (remaining - 1) % 60000);
    return std::min<Tick>(remaining, 30000);
}
void schedule() {
    if (!widget)
        return;
    if (!timer.running()) {
        KillTimer(widget, 1);
        return;
    }
    Tick now = GetTickCount64(), remaining = timer.due > now ? timer.due - now : 1;
    // When no clock is visible the interval deadline and history checkpoint
    // are the only pending work. Time is derived from the deadline on wake.
    Tick wait = wakeDelay(remaining, detailedClock(), IsWindowVisible(widget) != FALSE);
    SetTimer(widget, 1, UINT(wait), nullptr);
}
bool secondTick = false;
void syncUI() {
    if (timer.running() && timer.phase == Focus && active.empty())
        active = L"General";
    updatePlanner();
    static Tick lastMinute = 0;
    Tick minute = timer.minuteView() ? (timer.left + 59999) / 60000 : 0;
    if (!secondTick || !minute || minute != lastMinute)
        render();
    lastMinute = minute;
    tooltip();
    static wstring lastTip;
    if (lastTip != tray.szTip) {
        tray.uFlags = NIF_TIP | NIF_SHOWTIP;
        Shell_NotifyIconW(NIM_MODIFY, &tray);
        lastTip = tray.szTip;
    }
    schedule();
}
void chime() {
    // Synthesise two soft bell notes once, entirely in memory.
    constexpr int rate = 22050, frames = rate;
    struct Wave {
        char riff[4] = {'R', 'I', 'F', 'F'};
        DWORD bytes = 36 + frames * 2;
        char fmt[8] = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
        DWORD fmtBytes = 16;
        WORD pcm = 1, channels = 1;
        DWORD hz = rate, speed = rate * 2;
        WORD align = 2, bits = 16;
        char data[4] = {'d', 'a', 't', 'a'};
        DWORD count = frames * 2;
        short samples[frames];
        Wave() {
            for (int i = 0; i < frames; i++) {
                double t = double(i) / rate;
                auto note = [](double u, double f) {
                    return u <= 0 ? 0. : sin(6.2831853 * f * u) * exp(-6 * u) * std::min(1., u * 80);
                };
                samples[i] =
                    short(6600 * (note(t, 659.25) + note(t - .17, 987.77)) * std::min(1., (1 - t) * 30));
            }
        }
    };
    static Wave wave;
    PlaySoundW((LPCWSTR)&wave, nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}
#include "Shortcuts.h"
#include "Confetti.h"

bool playCheer() {
    return PlaySoundW(MAKEINTRESOURCEW(2), instance, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT) != FALSE;
}
void celebrateFocus(bool preview = false) {
    if (timer.cfg.celebrate || preview)
        confetti::start();
    if (timer.cfg.cheer && playCheer())
        return;
    if (timer.cfg.sound && !preview)
        chime();
}
void notifyDone(Phase finished) {
    if (finished == Focus)
        celebrateFocus();
    else if (timer.cfg.sound)
        chime();
    tray.uFlags = NIF_INFO;
    tray.dwInfoFlags = NIIF_NOSOUND;
    wcscpy_s(tray.szInfoTitle, timer.cfg.single       ? L"Sprig  ·  Time’s up"
                               : timer.phase == Focus ? L"Sprig  ·  Break over"
                                                      : L"Sprig  ·  Focus session complete");
    wstring msg = timer.cfg.single ? L"Your countdown is complete."
                                   : wstring(timer.label()) + L"  ·  " + timer.time() +
                                         (timer.running() ? L" started" : L" ready to start");
    wcscpy_s(tray.szInfo, msg.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &tray);
}
void tick() {
    Tick now = GetTickCount64();
    account(now, localMs());
    Phase finished = timer.phase;
    bool done = timer.update(now);
    if (done)
        notifyDone(finished);
    checkpoint(done);
    secondTick = !done;
    syncUI();
    secondTick = false;
}
void openSettings();
void menu(POINT p);
void action(int id) {
    auto now = GetTickCount64();
    account(now, localMs());
    checkpoint();
    Phase finished = timer.phase;
    switch (id) {
    case Planner:
        if (planner) {
            ShowWindow(planner, SW_RESTORE);
            SetForegroundWindow(planner);
        } else
            openPlanner();
        return;
    case Plans:
        openPlanner(2);
        return;
    case ReportQuick:
        openPlanner(1);
        return;
    case EndStudy:
        endSession(false);
        return;
    case EndDay:
        endSession(true);
        return;
    case Preview:
        celebrateFocus(true);
        return;
    case Start:
        if (timer.update(now))
            notifyDone(finished);
        else
            timer.toggle(now);
        break;
    case Reset:
        timer.reset();
        break;
    case Next:
        if (!timer.cfg.single)
            timer.advance(now, true);
        break;
    case NewSet:
        timer.restart();
        break;
    case Settings:
        openSettings();
        return;
    case Hide:
        visible(!IsWindowVisible(widget));
        tick();
        return;
    case Dock:
        anchored = true;
        visible(true);
        save();
        tick();
        return;
    case LowPower:
        timer.cfg.lowPower = !timer.cfg.lowPower;
        save();
        tick();
        return;
    case Compact:
        timer.cfg.mini = !timer.cfg.mini;
        place();
        save();
        break;
    case Quit:
        DestroyWindow(widget);
        return;
    default:
        if (id >= Preset && id < Preset + 4) {
            choose(timer.cfg, id - Preset);
            timer.focusOverride = 0;
            timer.restart();
            save();
        } else
            return;
    }
    syncUI();
}
#include "Quick.h"
void track(HWND hwnd) {
    TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, hwnd, 0};
    TrackMouseEvent(&t);
}
void changeField(int i, int delta) {
    draft.mins[i] = std::clamp(draft.mins[i] + delta, 1, i == 3 ? 8 : MaxMinutes);
    typing.clear();
}
void usePanel(int n) {
    if (!panel || !enabled(n))
        return;
    typing.clear();
    if (n == ClosePanel || n == Cancel) {
        DestroyWindow(panel);
        return;
    }
    if (n == Apply) {
        accountNow();
        checkpoint();
        timer.configure(draft);
        save();
        place();
        syncUI();
        DestroyWindow(panel);
        return;
    }
    if (n >= Card && n < Step)
        choose(draft, n - Card);
    if (n >= Step && n < Switch)
        changeField((n - Step) / 3, (n - Step) % 3 - 1);
    if (n >= Switch && n < Alpha)
        option(n - Switch) = !option(n - Switch);
    if (n >= Alpha && n < Cancel)
        draft.opacity = opacities[n - Alpha];
    InvalidateRect(panel, nullptr, FALSE);
}
LRESULT CALLBACK panelProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    float s = scaleOf(h);
    auto hit = [&]() { return panelHit(GET_X_LPARAM(lp) / s, GET_Y_LPARAM(lp) / s); };
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        if (r.right > 0 && r.bottom > 0) {
            Bitmap b(r.right, r.bottom, PixelFormat32bppPARGB);
            {
                Graphics g(&b);
                g.ScaleTransform(s, s);
                paintSettings(g);
            }
            Graphics screen(dc);
            screen.DrawImage(&b, 0, 0, r.right, r.bottom);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_DPICHANGED: {
        RECT *r = (RECT *)lp;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int n = hit();
        SetCursor(LoadCursorW(nullptr, n ? (isField(n) ? IDC_IBEAM : IDC_HAND) : IDC_ARROW));
        if (hover != n) {
            hover = n;
            InvalidateRect(h, nullptr, FALSE);
        }
        track(h);
        return 0;
    }
    case WM_MOUSELEAVE:
        hover = 0;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
        viaKey = false;
        typing.clear();
        keyFocus = down = hit();
        if (!down && GET_Y_LPARAM(lp) < 60 * s) {
            SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return 0;
        }
        SetCapture(h);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        int n = down;
        down = 0;
        ReleaseCapture();
        if (n && n == hit())
            usePanel(n);
        return 0;
    }
    case WM_CAPTURECHANGED:
        down = 0;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            DestroyWindow(h);
            return 0;
        }
        viaKey = true;
        if (wp == VK_TAB) {
            bool back = GetKeyState(VK_SHIFT) < 0;
            do {
                keyFocus += back ? -1 : 1;
                if (keyFocus > Apply)
                    keyFocus = 1;
                if (keyFocus < 1)
                    keyFocus = Apply;
            } while (!enabled(keyFocus));
            typing.clear();
        } else if (wp == VK_RETURN || wp == VK_SPACE) {
            usePanel(keyFocus && !isField(keyFocus) ? keyFocus : Apply);
            return 0;
        } else if (isField(keyFocus)) {
            int idx = (keyFocus - Step) / 3;
            if (wp == VK_UP || wp == VK_RIGHT)
                changeField(idx, 1);
            if (wp == VK_DOWN || wp == VK_LEFT)
                changeField(idx, -1);
            if (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9)
                wp = wp - VK_NUMPAD0 + '0';
            if ((wp >= '0' && wp <= '9') || wp == VK_BACK) {
                if (wp == VK_BACK) {
                    if (!typing.empty())
                        typing.pop_back();
                } else {
                    if (typing.size() >= 3)
                        typing.clear();
                    typing += wchar_t(wp);
                }
                int cap = idx == 3 ? 8 : MaxMinutes;
                int value = _wtoi(typing.c_str());
                if (value > cap) {
                    typing = to_wstring(cap);
                    value = cap;
                }
                draft.mins[idx] = std::max(1, value);
            }
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_DESTROY:
        panel = nullptr;
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
void openSettings() {
    if (!graphicsReady())
        return;
    if (panel) {
        SetForegroundWindow(panel);
        return;
    }
    draft = timer.cfg;
    hover = keyFocus = down = 0;
    typing.clear();
    viaKey = false;
    RECT r = workArea(position);
    panel = CreateWindowExW(WS_EX_TOPMOST, L"Sprig.Settings.1", L"Sprig settings", WS_POPUP, position.x,
                            position.y, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!panel)
        return;
    float s = scaleOf(panel);
    int w = scalePx(PanelW, s), h = scalePx(PanelH, s);
    POINT pt =
        fit(r, {position.x + scalePx(float(width()), s) - w, position.y + scalePx(float(height() + 8), s)},
            w, h);
    DWORD rounding = 2;
    DwmSetWindowAttribute(panel, 33, &rounding, sizeof(rounding));
    SetWindowPos(panel, HWND_TOPMOST, pt.x, pt.y, w, h, SWP_SHOWWINDOW);
    SetForegroundWindow(panel);
}
#include "Planner.h"
int target(float x, float y) {
    if (x < 0 || x >= width() || y < 0 || y >= height())
        return -1;
    if (timer.cfg.mini)
        return x >= 108 ? Start : 0;
    if (x >= 226)
        return Menu;
    if (x >= 178)
        return Start;
    return 0;
}
LRESULT CALLBACK widgetProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    static POINT origin, start;
    static bool dragged = false;
    float s = scaleOf(h);
    auto hit = [&]() { return target(GET_X_LPARAM(lp) / s, GET_Y_LPARAM(lp) / s); };
    if (explorerRestart && msg == explorerRestart) {
        addTray();
        return 0;
    }
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_TIMER:
        if (wp == confetti::timerId) {
            confetti::frame();
            return 0;
        }
        if (wp == 1 && timer.running())
            tick();
        if (wp == 2)
            addTray();
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMSUSPEND && timer.running()) {
            Tick now = GetTickCount64();
            account(now, localMs());
            timer.update(now);
            timer.due = 0;
            checkpoint();
            syncUI();
        }
        if (wp == PBT_APMRESUMEAUTOMATIC && timer.running())
            tick();
        return TRUE;
    case WM_DPICHANGED:
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        if (widget)
            PostMessageW(h, WM_APP + 4, 0, 0);
        return 0;
    case WM_APP + 4:
        place();
        return 0;
    case Reveal:
        visible(true);
        return 0;
    case TrayEvent:
        switch (LOWORD(lp)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            action(Hide);
            break;
        case NIN_BALLOONUSERCLICK:
            visible(true);
            tick();
            break;
        case WM_CONTEXTMENU: {
            POINT p = {GET_X_LPARAM(wp), GET_Y_LPARAM(wp)};
            if (p.x == -1 && p.y == -1)
                GetCursorPos(&p);
            menu(p);
            break;
        }
        }
        return 0;
    case WM_MOUSEMOVE: {
        int n = hit();
        SetCursor(LoadCursorW(nullptr, n > 0 ? IDC_HAND : IDC_SIZEALL));
        if (GetCapture() == h && pressed == 0) {
            POINT p;
            GetCursorPos(&p);
            if (abs(p.x - start.x) + abs(p.y - start.y) > 4)
                dragged = true;
            if (dragged) {
                anchored = false;
                position = fit(workArea(p), {origin.x + p.x - start.x, origin.y + p.y - start.y},
                               scalePx(float(width()), s), scalePx(float(height()), s));
                SetWindowPos(h, nullptr, position.x, position.y, 0, 0,
                             SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOSIZE);
            }
        }
        if (hot != n) {
            hot = n;
            render();
        }
        track(h);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (hot) {
            hot = 0;
            render();
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (quick::handle)
            DestroyWindow(quick::handle);
        pressed = hit();
        dragged = false;
        origin = position;
        GetCursorPos(&start);
        SetCapture(h);
        return 0;
    case WM_LBUTTONUP: {
        if (GetCapture() != h)
            return 0;
        int id = pressed;
        ReleaseCapture();
        if (dragged) {
            save();
            return 0;
        }
        if (id == hit()) {
            if (id == Menu) {
                POINT p;
                GetCursorPos(&p);
                menu(p);
            }
            if (id == Start)
                action(Start);
            if (id == 0)
                action(Planner);
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        POINT p;
        GetCursorPos(&p);
        menu(p);
        return 0;
    }
    case WM_CLOSE:
        visible(false);
        schedule();
        return 0;
    case WM_QUERYENDSESSION:
        accountNow();
        checkpoint();
        return TRUE;
    case WM_DESTROY:
        confetti::stop();
        accountNow();
        checkpoint();
        closePlanner();
        if (quick::handle)
            DestroyWindow(quick::handle);
        if (panel)
            DestroyWindow(panel);
        Shell_NotifyIconW(NIM_DELETE, &tray);
        if (tray.hIcon)
            DestroyIcon(tray.hIcon);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
bool initWindows() {
    WNDCLASSW wc = {};
    wc.hInstance = instance;
    wc.lpfnWndProc = widgetProc;
    wc.lpszClassName = ClassName;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&wc))
        return false;
    wc.lpfnWndProc = panelProc;
    wc.lpszClassName = L"Sprig.Settings.1";
    if (!RegisterClassW(&wc))
        return false;
    explorerRestart = RegisterWindowMessageW(L"TaskbarCreated");
    widget = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE, ClassName,
                             L"Sprig study timer", WS_POPUP, position.x, position.y, 1, 1, nullptr, nullptr,
                             instance, nullptr);
    return widget != nullptr;
}
#if defined(BENCHMARK)
#include "Benchmark.h"
#elif !defined(TESTING)
int WINAPI wWinMain(HINSTANCE module, HINSTANCE, PWSTR args, int) {
    instance = module;
    // The same opt-in shortcut actions are available for local deployments.
    if (wcscmp(args, L"--add-to-start") == 0)
        return shortcuts::set(shortcuts::Kind::Programs, true) ? 0 : 3;
    if (wcscmp(args, L"--enable-startup") == 0)
        return shortcuts::set(shortcuts::Kind::Startup, true) ? 0 : 3;
    HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\SprigFocus.Timer.1");
    if (lock && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (auto other = FindWindowW(ClassName, nullptr))
            PostMessageW(other, Reveal, 0, 0);
        CloseHandle(lock);
        return 0;
    }

    loadPrefs();
    initBook();
    if (!initWindows())
        return 2;
    addTray();
    visible(true);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (planner && (m.hwnd == planner || IsChild(planner, m.hwnd)) && m.message == WM_KEYDOWN) {
            if (m.wParam == VK_RETURN && (GetFocus() != ui::fields[3] || GetKeyState(VK_CONTROL) < 0)) {
                ui::doItem(ui::tab == 0 ? Go : ui::tab == 1 ? Log : SavePlan);
                continue;
            }
            if (GetKeyState(VK_CONTROL) < 0 && m.wParam >= '1' && m.wParam <= '3') {
                ui::doItem(Study + int(m.wParam - '1'));
                continue;
            }
            if (m.wParam == VK_ESCAPE) {
                closePlanner();
                continue;
            }
            if (m.wParam == VK_TAB) {
                SetFocus(GetNextDlgTabItem(planner, GetFocus(), GetKeyState(VK_SHIFT) < 0));
                continue;
            }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (graphicsToken)
        GdiplusShutdown(graphicsToken);
    if (lock)
        CloseHandle(lock);
    return 0;
}
#else
#include "Checks.h"
#endif
