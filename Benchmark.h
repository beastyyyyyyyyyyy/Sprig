#include <psapi.h>
#pragma comment(lib, "psapi.lib")
int wakes = 0;
void pumpBench(int ms) {
    Tick end = GetTickCount64() + ms;
    while (GetTickCount64() < end) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_TIMER && m.wParam == 1)
                wakes++;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        auto now = GetTickCount64();
        if (now < end)
            MsgWaitForMultipleObjects(0, nullptr, FALSE, DWORD(end - now), QS_ALLINPUT);
    }
}
void measure(const char *label) {
    PROCESS_MEMORY_COUNTERS_EX m = {};
    m.cb = sizeof(m);
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&m, sizeof(m));
    printf("%s workingKiB=%llu privateKiB=%llu gdi=%lu wakes=%d\n", label, m.WorkingSetSize / 1024,
           m.PrivateUsage / 1024, GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS), wakes);
    wakes = 0;
}
Tick cycles() {
    Tick c;
    QueryProcessCycleTime(GetCurrentProcess(), &c);
    return c;
}
int main() {
    instance = GetModuleHandleW(nullptr);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    file = L".\\benchmark.ini";
    dataPath = L".\\bench.tmpdata";
    if (!initWindows())
        return 2;
    addTray();
    visible(true);
    pumpBench(300);
    measure("paused");
    action(Start);
    pumpBench(1100);
    measure("running");
    auto c = cycles();
    for (int i = 0; i < 400; i++) {
        timer.left = (1500 - i) * 1000;
        render();
    }
    printf("400 compact repaints cycles=%llu\n", cycles() - c);
    timer.left = timer.due - GetTickCount64();
    action(Hide);
    pumpBench(5100);
    measure("hidden 5s");
    action(Hide);
    openPlanner(0);
    pumpBench(100);
    c = cycles();
    for (int i = 0; i < 40; i++) {
        tick();
        UpdateWindow(planner);
    }
    printf("40 ticks with planner cycles=%llu\n", cycles() - c);
    measure("planner");
    closePlanner();
    pumpBench(200);
    measure("closed");
    action(LowPower);
    pumpBench(5100);
    measure("low power 5s");
    action(Quit);
    if (graphicsToken)
        GdiplusShutdown(graphicsToken);
    return 0;
}
