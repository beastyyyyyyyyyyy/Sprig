#pragma once
namespace quick {
constexpr int W = 278, H = 552;
HWND handle = nullptr;
struct Entry {
    int id;
    float y, height;
    wstring label;
    wchar_t symbol;
};
std::vector<Entry> rows;
int over = -1, down = -1;
void build() {
    rows.clear();
    rows.push_back({Start, 10, 62, L"", 0});
    auto add = [](int id, int y, LPCWSTR label, wchar_t symbol) {
        rows.push_back({id, float(y), 34, label, symbol});
    };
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
    add(Dock, 448 - dy, L"Move to top right", 0xe8a7);
    add(Hide, 482 - dy, IsWindowVisible(widget) ? L"Hide widget" : L"Show widget", 0xe890);
    rows.push_back({Quit, 517.f - dy, 30, L"Exit Sprig", 0xe7e8});
}
void paint(Graphics &g) {
    Draw d(g);
    g.Clear(bg);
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
        if (on)
            d.box(10, row.y, 258, row.height, 9, 0xff31483d);
        SolidBrush iconColor(row.id == Quit ? dim : mint);
        g.DrawString(&row.symbol, 1, &icons, PointF(32, cy), &fmt, &iconColor);
        d.txt(row.label, 54, cy - 1, 14, row.id == Quit ? dim : white, false, on);
        if (row.id == Compact || row.id == LowPower) {
            bool mini = row.id == Compact ? timer.cfg.mini : timer.cfg.lowPower;
            d.box(226, cy - 8, 30, 16, 8, mini ? mint : line);
            d.dot(mini ? 248.f : 234.f, cy, 5.5f, mini ? ink : dim);
        }
        if (row.id == Settings || row.id == Planner || row.id == Plans) {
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
    over = quick::down = -1;
    build();
    handle = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName, L"Sprig menu", WS_POPUP,
                             p.x, p.y, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!handle)
        return;
    DWORD round = 2;
    DwmSetWindowAttribute(handle, 33, &round, sizeof(round));
    float s = scaleOf(handle);
    int w = scalePx(W, s), h = scalePx(float(timer.cfg.single ? H - 68 : H), s);
    RECT r = workArea(p);
    if (IsWindowVisible(widget)) {
        RECT wr;
        GetWindowRect(widget, &wr);
        if (PtInRect(&wr, p))
            p = {wr.right, wr.bottom + 6};
    }
    POINT pos = fit(r, {p.x - w, p.y + h > r.bottom ? p.y - h : p.y}, w, h);
    SetWindowPos(handle, HWND_TOPMOST, pos.x, pos.y, w, h, SWP_SHOWWINDOW);
    SetForegroundWindow(handle);
    SetFocus(handle);
    schedule();
}
