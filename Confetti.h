#pragma once
// A short, mouse-transparent burst. Allocate the layered window only while it
// is visible, and drive it with elapsed time so delayed frames never queue up.
namespace confetti {
constexpr int W = 390, H = 268;
constexpr Tick lifetime = 1650;
constexpr UINT_PTR timerId = 3;
constexpr DWORD palette[] = {0x9dffc5, 0xffbf87, 0xffdc63, 0x97caff, 0xf6a9cd, 0xbda4fc};
HWND overlay = nullptr;
Canvas surface;
Tick began = 0;
float scale = 1, originX = 0, originY = 0;

void stop() {
    if (!overlay)
        return;
    KillTimer(widget, timerId);
    DestroyWindow(overlay);
    overlay = nullptr;
    surface.release();
}
void paper(float x, float y, float angle, float flip, float size, DWORD rgb, int alpha) {
    const float cs = cosf(angle), sn = sinf(angle);
    const float w = (.65f + 1.65f * fabsf(flip)) * size, h = 4.7f * size;
    const int radius = int(6 * size) + 2;
    const int x0 = std::max(0, int(x) - radius), x1 = std::min(surface.w, int(x) + radius + 1);
    const int y0 = std::max(0, int(y) - radius), y1 = std::min(surface.h, int(y) + radius + 1);
    for (int row = y0; row < y1; row++) {
        for (int col = x0; col < x1; col++) {
            const float u = col + .5f - x, v = row + .5f - y;
            float edge = std::max(fabsf(u * cs + v * sn) - w, fabsf(v * cs - u * sn) - h);
            if (edge >= .5f)
                continue;
            auto &pixel = surface.pixels[row * surface.w + col];
            pixel = MiniFace::blend(pixel, rgb, alpha * MiniFace::coverage(edge) / 255);
        }
    }
}
void paint(float seconds) {
    std::fill_n(surface.pixels, surface.w * surface.h, 0u);
    unsigned state = unsigned(began) | 1;
    auto unit = [&]() {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) / 16777216.f;
    };
    int count = timer.cfg.lowPower ? 38 : 64;
    for (int i = 0; i < count; i++) {
        float t = seconds - .14f * unit();
        float side = i % 2 ? 1.f : -1.f;
        float vx = side * (42 + unit() * 182), vy = -36 - unit() * 156;
        float spin = side * (3 + unit() * 7), phase = unit() * 6.28f;
        float size = .68f + unit() * .65f;
        float duration = 1.14f + unit() * .36f;
        if (t < 0 || t >= duration)
            continue;
        // Horizontal drag, gravity and a small flutter as the paper turns.
        float dx = vx * (1 - expf(-1.6f * t)) / 1.6f;
        float x = originX + side * 14 + dx + 8 * sinf(phase + t * 6);
        float y = originY + vy * t + 231 * t * t + 6 * sinf(phase + t * 8);
        float fade = std::min(1.f, (duration - t) * 3.5f);
        paper(scale * x, scale * y, phase + spin * t, cosf(phase + spin * t * 1.35f), size * scale,
              palette[(i + began) % std::size(palette)], int(250 * fade));
    }
}
void frame() {
    if (!overlay)
        return;
    Tick elapsed = GetTickCount64() - began;
    if (elapsed >= lifetime) {
        stop();
        return;
    }
    paint(float(elapsed) * .001f);
    SIZE size = {surface.w, surface.h};
    POINT zero = {};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(overlay, nullptr, nullptr, &size, surface.dc, &zero, 0, &blend, ULW_ALPHA))
        stop();
}
LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCHITTEST)
        return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (msg == WM_CLOSE) {
        stop();
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
void start() {
    stop();
    scale = scaleOf(widget);
    const int w = scalePx(W, scale), h = scalePx(H, scale);
    RECT wr;
    GetWindowRect(widget, &wr);
    POINT center = {(wr.left + wr.right) / 2, wr.bottom};
    RECT work = workArea(center);
    POINT pos = fit(work, {center.x - w / 2, center.y - scalePx(60, scale)}, w, h);
    originX = std::clamp((center.x - pos.x) / scale, 78.f, W - 78.f);
    originY = std::clamp((center.y - pos.y) / scale, 48.f, 144.f);
    WNDCLASSW wc = {};
    wc.hInstance = instance;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"Sprig.Celebration";
    RegisterClassW(&wc);
    overlay = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        wc.lpszClassName, L"", WS_POPUP, pos.x, pos.y, w, h, nullptr, nullptr, instance, nullptr);
    if (!overlay)
        return;
    if (!surface.resize(w, h) || !SetTimer(widget, timerId, timer.cfg.lowPower ? 60 : 33, nullptr)) {
        stop();
        return;
    }
    began = GetTickCount64();
    frame();
    if (overlay)
        ShowWindow(overlay, SW_SHOWNOACTIVATE);
}
} // namespace confetti
