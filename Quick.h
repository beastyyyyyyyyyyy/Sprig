#pragma once
namespace quick {
constexpr int W = 278, H = 586, OptionsH = 354;
HWND handle = nullptr;
struct Entry {
    int id;
    float y, height;
    wstring label;
    wchar_t symbol;
};
std::vector<Entry> rows;
int over = -1, down = -1;
bool options = false, startup = false, shortcut = false;
POINT anchor;
int menuHeight() {
    return options ? OptionsH : (timer.cfg.single ? H - 68 : H);
}
void resizeMenu() {
    float s = scaleOf(handle);
    int w = scalePx(W, s), h = scalePx(float(menuHeight()), s);
    RECT r = workArea(anchor);
    POINT pos = fit(r, {anchor.x - w, anchor.y + h > r.bottom ? anchor.y - h : anchor.y}, w, h);
    SetWindowPos(handle, HWND_TOPMOST, pos.x, pos.y, w, h, SWP_SHOWWINDOW);
    InvalidateRect(handle, nullptr, FALSE);
}
void build() {
    rows.clear();

    auto add = [](int id, int y, LPCWSTR label, wchar_t symbol) {
        rows.push_back({id, float(y), 34, label, symbol});
    };
    if (options) {
        rows.push_back({Back, 10, 42, L"Startup & effects", 0xe72b});
        add(AtSignIn, 65, L"Open at sign-in", 0xe823);
        add(OnStartMenu, 103, L"Start menu shortcut", 0xe8a9);
        add(Celebrate, 203, L"Confetti on finish", 0xe735);
        add(Cheer, 241, L"Yay! sound", 0xe768);
        rows.push_back({Preview, 291, 45, L"Preview celebration", 0xe768});
        return;
    }
    rows.push_back({Start, 10, 62, L"", 0});
    add(Planner, 80, active.empty() ? L"Start study session" : L"Study session", 0xe736);
    if (!active.empty())
        add(EndStudy, 114, L"End study session", 0xe71a);
    else
        add(ReportQuick, 114, L"Day report", 0xe9d2);
    add(EndDay, 148, L"End day & see totals", 0xe708);
    add(Plans, 182, L"Exams & study plans", 0xe787);
    add(Reset, 230, timer.cfg.single ? L"Reset countdown" : L"Reset interval", 0xe777);
    if (!timer.cfg.single) {
        add(Next, 264, timer.phase == Focus ? L"Skip to break" : L"Skip to focus", 0xe893);
        add(NewSet, 298, L"Restart set", 0xe72c);
    }
    int dy = timer.cfg.single ? 68 : 0;
    add(Settings, 332 - dy, L"Timer settings & presets", 0xe713);
    add(Compact, 380 - dy, L"Compact view", 0xe8a9);
    add(LowPower, 414 - dy, L"Low power mode", 0xe945);
    add(Extras, 448 - dy, L"Startup & effects", 0xe8b7);
    add(Dock, 482 - dy, L"Move to top right", 0xe8a7);
    add(Hide, 516 - dy, IsWindowVisible(widget) ? L"Hide widget" : L"Show widget", 0xe890);
    rows.push_back({Quit, 551.f - dy, 30, L"Exit Sprig", 0xe7e8});
}
void paint(Graphics &g) {
    Draw d(g);
    g.Clear(bg);
    if (options) {
        d.stroke(18, 56, 260, 56, 1, line);
        d.stroke(18, 193, 260, 193, 1, line);
        d.txt(shortcut ? L"Search Start for Sprig, then right-click"
                       : L"Add Sprig to the Windows Start menu",
              22, 150, 12, dim, false, false);
        d.txt(shortcut ? L"it and choose Pin to Start." : L"so you can pin it there.", 22, 169, 12, dim,
              false, false);
    } else
        for (float y : {223.f, timer.cfg.single ? 305.f : 373.f})
            d.stroke(18, y, 260, y, 1, line);
    Font icons(L"Segoe MDL2 Assets", 15, FontStyleRegular, UnitPixel);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    for (int i = 0; i < int(rows.size()); i++) {
        auto &row = rows[i];
        bool on = i == over;
        float cy = row.y + row.height / 2;
        if (row.id == Start) {
            d.box(10, 10, 258, 62, 13, on ? line : surface);
            d.plant(35, 41, .85f);
            wstring label = timer.label();
            if (!active.empty())
                label += L"  ·  " + active;
            if (label.size() > 21)
                label = label.substr(0, 19) + L"…";
            auto saved = g.Save();
            g.SetClip(RectF(57, 14, 152, 50));
            d.txt(label, 59, 26, 12, mint);
            d.txt(timer.time(), 58, 51, 23, white);
            g.Restore(saved);
            d.play(238, 41, 18, timer.phase == Focus ? mint : peach, on);
            continue;
        }
        if (row.id == Preview) {
            d.box(15, row.y, 248, row.height, 12, on ? white : mint);
            d.txt(row.label, W / 2, cy - 1, 15, ink, true);
            continue;
        }
        if (on)
            d.box(10, row.y, 258, row.height, 9, 0xff31483d);
        SolidBrush iconColor(row.id == Quit ? dim : mint);
        g.DrawString(&row.symbol, 1, &icons, PointF(32, cy), &fmt, &iconColor);
        d.txt(row.label, 54, cy - 1, row.id == Back ? 17.f : 14.f, row.id == Quit ? dim : white, false,
              on || row.id == Back);
        if (row.id == Compact || row.id == LowPower || row.id == AtSignIn || row.id == OnStartMenu ||
            row.id == Celebrate || row.id == Cheer) {
            bool mini = row.id == Cheer         ? timer.cfg.cheer
                        : row.id == AtSignIn    ? startup
                        : row.id == OnStartMenu ? shortcut
                        : row.id == Celebrate   ? timer.cfg.celebrate
                        : row.id == Compact     ? timer.cfg.mini
                                                : timer.cfg.lowPower;
            d.box(226, cy - 8, 30, 16, 8, mini ? mint : line);
            d.dot(mini ? 248.f : 234.f, cy, 5.5f, mini ? ink : dim);
        }
        if (row.id == Extras || row.id == Settings || row.id == Planner || row.id == Plans) {
            d.stroke(248, cy - 4, 252, cy, 1.5f, low);
            d.stroke(252, cy, 248, cy + 4, 1.5f, low);
        }
    }
}
int index(float x, float y) {
    if (x < 10 || x > W - 10)
        return -1;
    for (int i = 0; i < int(rows.size()); i++)
        if (y >= rows[i].y && y < rows[i].y + rows[i].height)
            return i;
    return -1;
}
void chooseRow(int i) {
    if (i < 0 || i >= int(rows.size()))
        return;
    int id = rows[i].id;
    if (id == Extras || id == Back) {
        options = id == Extras;
        if (options) {
            startup = shortcuts::enabled(shortcuts::Kind::Startup);
            shortcut = shortcuts::enabled(shortcuts::Kind::Programs);
        }
        over = down = -1;
        build();
        resizeMenu();
        schedule();
        return;
    }
    if (id == AtSignIn || id == OnStartMenu) {
        bool &enabled = id == AtSignIn ? startup : shortcut;
        auto kind = id == AtSignIn ? shortcuts::Kind::Startup : shortcuts::Kind::Programs;
        if (shortcuts::set(kind, !enabled)) {
            enabled = !enabled;
            InvalidateRect(handle, nullptr, FALSE);
        } else {
            DestroyWindow(handle);
            MessageBoxW(nullptr,
                        L"Windows could not change this shortcut. Check for another Sprig shortcut or a "
                        L"folder permission problem.",
                        L"Sprig", MB_ICONWARNING | MB_TOPMOST);
        }
        return;
    }
    if (id == Cheer) {
        timer.cfg.cheer = !timer.cfg.cheer;
        save();
        InvalidateRect(handle, nullptr, FALSE);
        return;
    }
    if (id == Celebrate) {
        timer.cfg.celebrate = !timer.cfg.celebrate;
        if (!timer.cfg.celebrate)
            confetti::stop();
        save();
        InvalidateRect(handle, nullptr, FALSE);
        return;
    }
    DestroyWindow(handle);
    action(id);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    float s = scaleOf(h);
    auto hit = [&]() { return index(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); };
    switch (m) {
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
                paint(g);
            }
            Graphics screen(dc);
            screen.DrawImage(&b, 0, 0, r.right, r.bottom);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE && handle == h)
            PostMessageW(h, WM_CLOSE, 0, 0);
        return 0;
    case WM_MOUSEMOVE: {
        int i = hit();
        SetCursor(LoadCursorW(nullptr, i >= 0 ? IDC_HAND : IDC_ARROW));
        if (over != i) {
            over = i;
            InvalidateRect(h, nullptr, FALSE);
        }
        TRACKMOUSEEVENT e = {sizeof(e), TME_LEAVE, h, 0};
        TrackMouseEvent(&e);
        return 0;
    }
    case WM_MOUSELEAVE:
        over = -1;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
        down = hit();
        SetCapture(h);
        return 0;
    case WM_LBUTTONUP: {
        int i = down;
        ReleaseCapture();
        if (i == hit())
            chooseRow(i);
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) {
            if (options) {
                chooseRow(0);
                return 0;
            }
            DestroyWindow(h);
            return 0;
        }
        if (w == VK_RETURN || w == VK_SPACE) {
            chooseRow(over < 0 ? 0 : over);
            return 0;
        }
        if (w == VK_UP || w == VK_DOWN || w == VK_TAB) {
            int n = int(rows.size());
            over = w == VK_UP ? (over <= 0 ? n - 1 : over - 1) : (over + 1) % n;
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    case WM_DESTROY:
        if (handle == h) {
            handle = nullptr;
            schedule();
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
} // namespace quick
void menu(POINT p) {
    using namespace quick;
    if (!graphicsReady())
        return;
    if (timer.running())
        tick();
    if (panel) {
        SetForegroundWindow(panel);
        return;
    }
    if (handle)
        DestroyWindow(handle);
    WNDCLASSW wc = {};
    wc.hInstance = instance;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"Sprig.Quick.1";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    options = false;
    over = quick::down = -1;
    build();
    handle = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, L"Sprig menu", WS_POPUP,
                             p.x, p.y, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!handle)
        return;
    DWORD round = 2;
    DwmSetWindowAttribute(handle, 33, &round, sizeof(round));
    if (IsWindowVisible(widget)) {
        RECT wr;
        GetWindowRect(widget, &wr);
        if (PtInRect(&wr, p))
            p = {wr.right, wr.bottom + 6};
    }
    anchor = p;
    resizeMenu();
    SetForegroundWindow(handle);
    SetFocus(handle);
    schedule();
}
