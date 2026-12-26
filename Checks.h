#include <cassert>
#include <fstream>
#include <iterator>
CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
void previews() {
    Bitmap b(408, 580, PixelFormat32bppPARGB);
    Graphics g(&b);
    draft = timer.cfg;
    paintSettings(g);
    b.Save(L"proof.png", &png);
    for (float scale : {1.f, 1.25f, 1.5f, 2.f}) {
        timer = Session{};
        assert(canvas.resize(scalePx(MiniW, scale), scalePx(MiniH, scale)));
        face.paint(canvas, scale);
        Bitmap overlay(canvas.w, canvas.h, canvas.w * 4, PixelFormat32bppPARGB, (BYTE *)canvas.pixels);
        Color px;
        overlay.GetPixel(scalePx(39, scale), scalePx(19, scale), &px);
        assert(px.GetA() == 140);
        if (scale == 1)
            overlay.Save(L"overlay.png", &png);
        if (scale == 2)
            overlay.Save(L"mini.png", &png);
        timer.cfg.mins[0] = 180;
        timer.restart();
        timer.toggle(5000);
        face.paint(canvas, scale);
        if (scale == 2)
            overlay.Save(L"wide.png", &png);
        timer.cfg.lowPower = true;
        assert(timer.display() == L"180m");
        face.paint(canvas, scale);
        if (scale == 2)
            overlay.Save(L"eco.png", &png);
        timer.left = 60000;
        assert(timer.display() == L"01:00");
        face.paint(canvas, scale);
    }
    timer = Session{};
    timer.cfg.mini = false;
    Bitmap full(LargeW * 2, LargeH * 2, PixelFormat32bppPARGB);
    Graphics a(&full);
    a.Clear(0);
    a.ScaleTransform(2, 2);
    paintTimer(a);
    full.Save(L"full.png", &png);
    timer = Session{};
    puts("PASS: 55 percent background alpha on transparent surface");
}
#pragma pack(push, 1)
struct Entry {
    BYTE w, h, palette = 0, reserved = 0;
    WORD planes = 1, bpp = 32;
    DWORD size, offset;
};
#pragma pack(pop)
void icon() {
    const int sizes[] = {16, 20, 24, 32, 40, 48, 64, 128, 256};
    WORD header[] = {0, 1, WORD(std::size(sizes))};
    std::vector<Entry> entries;
    std::string all;
    for (auto size : sizes) {
        Bitmap b(size, size, PixelFormat32bppPARGB);
        Graphics g(&b);
        g.Clear(0);
        g.ScaleTransform(size / 48.f, size / 48.f);
        Draw d(g);
        d.box(0, 0, 48, 48, 13, bg, 0xff658373);
        d.plant(24, 24, 1.12f);
        b.Save(L"tile.png", &png);
        std::ifstream stream("tile.png", std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(stream)), {});
        assert(!data.empty());
        Entry e = {BYTE(size), BYTE(size)};
        e.size = DWORD(data.size());
        e.offset = DWORD(all.size() + sizeof(header) + sizeof(Entry) * std::size(sizes));
        entries.push_back(e);
        all += data;
    }
    std::ofstream out("generated.ico", std::ios::binary);
    out.write((char *)header, sizeof(header));
    out.write((char *)entries.data(), sizeof(Entry) * entries.size());
    out << all;
}
void tests() {
    assert(wakeDelay(90001, false, true) == 30000);
    assert(wakeDelay(60038, false, true) == 38);
    assert(wakeDelay(60000, true, true) == 1000);
    assert(wakeDelay(3400, false, false) == 3400);
    Session t;
    assert(!t.running() && t.time() == L"25:00");
    t.toggle(1010);
    t.update(2011);
    assert(t.time() == L"24:59");
    t.toggle(2510);
    assert(!t.running() && t.left == 1498500);
    t.toggle(15000);
    assert(t.due == 1513500);
    assert(!t.update(t.due - 1) && t.time() == L"00:01");
    for (int i = 1; i <= 8; i++) {
        assert(t.round == 1 + (i - 1) % 4 && t.phase == Focus);
        assert(t.update(t.due) && t.running());
        assert(t.time() == (i % 4 ? L"05:00" : L"15:00"));
        assert(t.update(t.due) && !t.running() && t.phase == Focus);
        t.toggle(100);
    }
    t.cfg.autoFocus = true;
    t.cfg.autoBreak = false;
    assert(t.update(t.due + 86400000) && !t.running() && t.phase == Short);
    t.toggle(20);
    assert(t.update(t.due) && t.running() && t.phase == Focus);
    auto c = t.cfg;
    c.mini = false;
    c.opacity = 30;
    t.configure(c);
    assert(t.running());
    t.reset();
    for (int i = 0; i < 4; i++) {
        choose(c, i);
        t.configure(c);
        assert(presetId(c) == i && !t.running());
    }
    t.toggle(200);
    assert(t.update(600200) && !t.running() && t.time() == L"00:00");
    t.toggle(700000);
    assert(t.running() && t.time() == L"10:00");
    t.reset();
    assert(!t.running());
    draft = Config{};
    changeField(0, 500);
    assert(draft.mins[0] == 180);
    changeField(0, -1000);
    assert(draft.mins[0] == 1);
    for (int i = 1; i <= Apply; i++) {
        auto r = area(i);
        assert(panelHit(r.x + r.w / 2, r.y + r.h / 2) == i);
    }
    puts("PASS: timing, pause, cycles, sleep, automatic transitions, settings, countdown, controls");
}
void studyChecks() {
    Day d = today();
    timer = Session{};
    active = L"Physics";
    timer.toggle(5000);
    account(25000, Tick(d) * dayMs + 12000);
    assert(book.total(d - 1) == 8000 && book.total(d) == 12000);
    account(25000, Tick(d) * dayMs + 12000);
    assert(sessionMs == 20000);
    timer.toggle(25000);
    account(66000, localMs());
    assert(sessionMs == 20000);
    timer.toggle(75000);
    Tick end = timer.due;
    account(end + 180000, Tick(d) * dayMs + 9000000);
    assert(sessionMs == 1500000);
    timer.update(end + 180000);
    assert(timer.phase == Short);
    account(end + 190000, localMs());
    assert(sessionMs == 1500000);
    assert(ui::validTime(L"23:59") && !ui::validTime(L"24:00") && !ui::validTime(L"12:61"));
    for (int i = 1; i <= 6; i++)
        book.days[d - i][L"Maths"] = (i * 37 % 94 + 22) * 60000;
    book.days[d][L"Biology"] = 2100000;
    book.days[d][L"Maths"] = 4123000;
    book.plans.push_back({d + 2, L"Maths", L"12:30", L"Trig", 45});
    book.plans.push_back({d + 4, L"Physics", L"09:30", L"Thermodynamics", 0});
    book.plans.push_back({d + 8, L"Biology", L"", L"Unit 3", 0});
    timer = Session{};
    active.clear();
    dirty = false;
    sessionMs = 0;
    quick::build();
    Bitmap menuImage(quick::W, quick::H, PixelFormat32bppPARGB);
    Graphics g(&menuImage);
    quick::paint(g);
    menuImage.Save(L"quick.png", &png);
    quick::options = quick::shortcut = quick::startup = true;
    quick::build();
    Bitmap optionsImage(quick::W, quick::OptionsH, PixelFormat32bppPARGB);
    Graphics go(&optionsImage);
    quick::paint(go);
    optionsImage.Save(L"options.png", &png);
    quick::options = quick::shortcut = quick::startup = false;
    confetti::began = 463;
    confetti::originX = 286;
    confetti::originY = 62;
    assert(confetti::surface.resize(confetti::W, confetti::H));
    confetti::paint(.62f);
    Bitmap burst(confetti::W, confetti::H, confetti::W * 4, PixelFormat32bppPARGB,
                 (BYTE *)confetti::surface.pixels);
    burst.Save(L"burst.png", &png);
    for (int page = 0; page < 3; page++) {
        ui::tab = page;
        ui::day = d;
        Bitmap pageImg(PW, PH, PixelFormat32bppPARGB);
        Graphics a(&pageImg);
        ui::paint(a);
        pageImg.Save((L"page" + to_wstring(page) + L".png").c_str(), &png);
    }
    book = Ledger{};
    puts("PASS: midnight split, focus-only tracking, no double counting, pauses, delayed ticks, time "
         "validation");
}
void pump(int ms) {
    Tick end = GetTickCount64() + ms;
    do {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(10);
    } while (GetTickCount64() < end);
}
void smoke() {
    instance = GetModuleHandleW(nullptr);
    WCHAR dir[MAX_PATH];
    GetCurrentDirectoryW(MAX_PATH, dir);
    file = wstring(dir) + L"\\test-settings.ini";
    timer = Session{};
    dataPath = file + L".test";
    assert(initWindows());
    addTray();
    assert(tray.hIcon);
    visible(true);
    pump(150);
    RECT rect;
    GetWindowRect(widget, &rect);
    assert(IsWindowVisible(widget) && rect.right - rect.left == scalePx(MiniW, scaleOf(widget)));
    assert((GetWindowLongW(widget, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
    printf("Widget %ld x %ld at %ld,%ld, dpi=%u, tray version %u\n", rect.right - rect.left,
           rect.bottom - rect.top, rect.left, rect.top, GetDpiForWindow(widget), tray.uVersion);
    assert(tray.uVersion == NOTIFYICON_VERSION_4);
    auto click = [](HWND h, float x, float y) {
        LPARAM pt = MAKELPARAM(scalePx(x, scaleOf(h)), scalePx(y, scaleOf(h)));
        SendMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, pt);
        SendMessageW(h, WM_LBUTTONUP, 0, pt);
    };
    click(widget, 125, 20);
    assert(timer.running());
    SendMessageW(widget, TrayEvent, 0, MAKELPARAM(NIN_SELECT, 1));
    assert(!IsWindowVisible(widget));
    pump(1240);
    assert(timer.running() && timer.left > 1499500);
    SendMessageW(widget, TrayEvent, 0, MAKELPARAM(NIN_SELECT, 1));
    assert(IsWindowVisible(widget) && timer.time() == L"24:59");
    click(widget, 125, 20);
    assert(!timer.running());
    action(Settings);
    pump(200);
    assert(panel && IsWindowVisible(panel));
    click(panel, 168, 110);
    click(panel, 88, 211);
    SendMessageW(panel, WM_KEYDOWN, '4', 0);
    SendMessageW(panel, WM_KEYDOWN, '7', 0);
    click(panel, 358, 438);
    click(panel, 205, 484);
    click(panel, 254, 544);
    pump(150);
    assert(!panel && timer.time() == L"47:00" && !timer.cfg.mini && timer.cfg.opacity == 30 &&
           timer.cfg.mins[1] == 10);
    timer = Session{};
    loadPrefs();
    assert(!timer.cfg.mini && timer.cfg.opacity == 30 && timer.time() == L"47:00");
    click(widget, 202, 42);
    assert(timer.running());
    action(Next);
    assert(timer.running() && timer.phase == Short);
    action(EndStudy);
    menu({500, 300});
    pump(100);
    assert(quick::handle && IsWindowVisible(quick::handle));
    click(quick::handle, 110, 430);
    assert(timer.cfg.lowPower);
    menu({500, 300});
    pump(100);
    click(quick::handle, 80, 96);
    pump(200);
    assert(planner && IsWindowVisible(planner));
    ui::set(0, L"Physics");
    ui::set(1, L"35");
    click(planner, 490, 342);
    pump(120);
    assert(!planner && timer.running() && timer.time() == L"35:00" && active == L"Physics");
    assert(timer.display() == L"35m" && !detailedClock());
    action(EndDay);
    pump(140);
    assert(planner && ui::tab == 1 && book.days[today()][L"Physics"] > 0 && !timer.running());
    ui::set(0, L"Maths");
    ui::set(1, L"40");
    click(planner, 454, 480);
    pump(100);
    assert(book.days[today()][L"Maths"] == 2400000);
    click(planner, 450, 205);
    pump(100);
    assert(ui::selected == L"Maths");
    ui::set(1, L"57");
    click(planner, 455, 480);
    pump(80);
    assert(book.days[today()][L"Maths"] == 3420000);
    click(planner, 705, 35);
    pump(90);
    assert(ui::tab == 2);
    ui::set(0, L"العربية");
    ui::set(2, L"09:30");
    ui::set(3, L"Find room\r\nReview notes");
    click(planner, 308, 99);
    pump(90);
    assert(ui::day == stepMonth(today(), 1));
    click(planner, 443, 443);
    pump(80);
    assert(book.plans.size() == 1 && book.plans[0].subject == L"العربية");
    click(planner, 658, 153);
    pump(100);
    assert(ui::block);
    ui::set(0, L"Maths");
    ui::set(1, L"30");
    ui::set(2, L"10:30");
    click(planner, 435, 441);
    pump(80);
    assert(book.plans.size() == 2);
    book = Ledger{};
    assert(loadBook() && book.plans.size() == 2 && book.days[today()][L"Maths"] == 3420000);
    assert(book.plans[0].notes == L"Find room\r\nReview notes" && book.plans[0].subject == L"العربية");
    click(planner, 136, 499);
    pump(100);
    assert(ui::editing == 1 && ui::block);
    click(planner, 490, 496);
    pump(100);
    assert(timer.time() == L"30:00" && timer.running() && active == L"Maths");
    action(EndStudy);
    assert(timer.time() == L"47:00" && active.empty());
    puts("PASS: menu click, study session, end day, manual time, corrections, Unicode exam, calendar "
         "navigation, scheduled block, saved history reload");
    timer.cfg.sound = false;
    assert(FindResourceW(instance, MAKEINTRESOURCEW(2), L"WAVE"));
    menu({500, 300});
    pump(80);
    click(quick::handle, 108, 464);
    pump(80);
    assert(quick::options && quick::handle);
    using shortcuts::Kind;
    assert(!shortcuts::enabled(Kind::Startup) && !shortcuts::enabled(Kind::Programs));
    click(quick::handle, 230, 81);
    click(quick::handle, 230, 118);
    assert(shortcuts::enabled(Kind::Startup) && shortcuts::enabled(Kind::Programs));
    click(quick::handle, 230, 81);
    click(quick::handle, 230, 118);
    assert(!shortcuts::enabled(Kind::Startup) && !shortcuts::enabled(Kind::Programs));
    click(quick::handle, 232, 219);
    assert(!timer.cfg.celebrate);
    click(quick::handle, 232, 219);
    assert(timer.cfg.celebrate);
    click(quick::handle, 232, 258);
    assert(!timer.cfg.cheer);
    click(quick::handle, 132, 312);
    pump(140);
    assert(confetti::overlay);
    assert(SendMessageW(confetti::overlay, WM_NCHITTEST, 0, 0) == HTTRANSPARENT);
    pump(1700);
    assert(!confetti::overlay && !confetti::surface.dc);
    timer.cfg.autoBreak = false;
    timer.left = 150;
    action(Start);
    pump(350);
    assert(timer.phase == Short && confetti::overlay);
    confetti::stop();
    timer.left = 150;
    action(Start);
    pump(350);
    assert(timer.phase == Focus && !confetti::overlay);
    action(Next);
    assert(!confetti::overlay);
    action(EndStudy);
    timer.cfg.celebrate = false;
    puts("PASS: shortcut creation and removal in isolated folder, preview, click-through, cleanup, focus "
         "versus break, skip, cheer toggle");
    timer.cfg.single = true;
    timer.restart();
    timer.left = 300;
    action(Start);
    action(Hide);
    pump(550);
    assert(!timer.running() && !timer.left && !confetti::overlay);
    puts("PASS: hidden mode sleeps between checkpoints and wakes at deadline");
    action(Quit);
    assert(!IsWindow(widget));
    puts("PASS: topmost, tray registration, play, hide, hidden tick, pause, settings, preferences, "
         "compact, skip, exit");
}
int main(int argc, char **argv) {
    _set_error_mode(_OUT_TO_STDERR);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    GdiplusStartupInput input;
    ULONG_PTR token;
    if (GdiplusStartup(&token, &input, nullptr) != Ok)
        return 1;
    graphicsToken = token;
    tests();
    studyChecks();
    if (argc > 1 && !strcmp(argv[1], "gui"))
        smoke();
    else {
        icon();
        previews();
    }
    GdiplusShutdown(token);
    return 0;
}
