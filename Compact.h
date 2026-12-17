#pragma once
// Retain the small DIB while the widget is visible. Use premultiplied BGRA
// throughout so Windows can composite it without a separate conversion.
struct Canvas {
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    DWORD *pixels = nullptr;
    int w = 0, h = 0;
    void release() {
        if (dc) {
            SelectObject(dc, previous);
            DeleteObject(bitmap);
            DeleteDC(dc);
        }
        dc = nullptr;
        pixels = nullptr;
        w = h = 0;
    }
    bool resize(int width, int height) {
        if (w == width && h == height && pixels)
            return true;
        release();
        BITMAPINFO info = {};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB};
        dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return false;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, nullptr, 0);
        if (!bitmap) {
            DeleteDC(dc);
            dc = nullptr;
            return false;
        }
        previous = SelectObject(dc, bitmap);
        w = width;
        h = height;
        return true;
    }
    ~Canvas() { release(); }
} canvas;

struct MiniFace {
    int width = 0, opacity = 0;
    bool wide = false, running = false, hover = false;
    int cell = 0;
    bool minutes = false;
    std::vector<BYTE> digits;
    std::vector<DWORD> face;
    struct ArcPixel {
        int index;
        float angle;
        int coverage;
    };
    std::vector<ArcPixel> arc;
    static DWORD blend(DWORD dst, DWORD rgb, int alpha) {
        DWORD a = DWORD(alpha), b = 255 - a;
        DWORD rb = ((dst & 0xff00ff) * b + (rgb & 0xff00ff) * a + 0x800080);
        rb = (rb + ((rb >> 8) & 0xff00ff)) >> 8;
        DWORD green = (((dst >> 8) & 255) * b + ((rgb >> 8) & 255) * a + 127) / 255;
        return ((a + ((dst >> 24) * b + 127) / 255) << 24) | (rb & 0xff00ff) | (green << 8);
    }
    static int coverage(float distance) { return int(std::clamp(.5f - distance, 0.f, 1.f) * 255 + .5f); }
    void prepare(Canvas &c, float s) {
        width = c.w;
        opacity = timer.cfg.opacity;
        hover = hot == Start;
        running = timer.running();
        wide = timer.display().size() > 5;
        minutes = timer.minuteView();
        face.resize(c.w * c.h);
        arc.clear();
        int alpha = opacity * 255 / 100;
        // Rasterize only when the scale, opacity or playback state changes.
        for (int y = 0; y < c.h; y++)
            for (int x = 0; x < c.w; x++) {
                int i = y * c.w + x;
                float u = x + .5f, v = y + .5f - c.h * .5f;
                float dx = std::max(0.f, std::abs(u - c.w * .5f) - (c.w - c.h) * .5f);
                float edge = sqrtf(dx * dx + v * v) - c.h * .5f + .4f;
                DWORD px = blend(0, 0x0c1412, alpha * coverage(edge) / 255);
                px = blend(px, 0xffffff, coverage(fabsf(edge) - .45f) * 32 / 255);
                float rx = u - 21 * s;
                if (fabsf(rx) < 11 * s) {
                    int aa = coverage(fabsf(sqrtf(rx * rx + v * v) - 8 * s) - s);
                    if (aa) {
                        float theta = atan2f(rx, -v) / 6.2831853f;
                        arc.push_back({i, theta < 0 ? theta + 1 : theta, aa});
                    }
                }
                float a = u - 125 * s;
                if (hover)
                    px = blend(px, 0xffffff, coverage(sqrtf(a * a + v * v) - 14 * s) * 55 / 255);
                float dist = running ? std::max(fabsf(fabsf(a) - 3 * s) - 1.5f * s, fabsf(v) - 5.5f * s)
                                     : std::max(-a - 3.4f * s, (a + 1.6f * fabsf(v) - 5.7f * s) * .53f);
                face[i] = blend(px, 0xffffff, (hover ? 255 : 206) * coverage(dist) / 255);
            }
        // One font lookup per layout. Cached masks keep every second aligned.
        HFONT font = CreateFontW(-scalePx(wide ? 19.f : 21.f, s), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0,
                                 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
        auto prev = SelectObject(c.dc, font);
        SetTextColor(c.dc, RGB(255, 255, 255));
        SetBkColor(c.dc, 0);
        cell = scalePx(minutes ? 21.f : wide ? 12.f : 13.f, s);
        digits.resize(size_t(12) * c.h * cell);
        for (int k = 0; k < 12; k++) {
            wchar_t ch = k == 11 ? L'm' : wchar_t(L'0' + k);
            SIZE size;
            GetTextExtentPoint32W(c.dc, &ch, 1, &size);
            RECT bounds = {0, 0, cell, c.h};
            ExtTextOutW(c.dc, (cell - size.cx) / 2, (c.h - size.cy) / 2 - 1, ETO_OPAQUE | ETO_CLIPPED,
                        &bounds, &ch, 1, nullptr);
            GdiFlush();
            for (int y = 0; y < c.h; y++)
                for (int x = 0; x < cell; x++)
                    digits[(k * c.h + y) * cell + x] = BYTE(c.pixels[y * c.w + x]);
        }
        SelectObject(c.dc, prev);
        DeleteObject(font);
    }
    void paint(Canvas &c, float s) {
        const auto time = timer.display();
        if (width != c.w || opacity != timer.cfg.opacity || hover != (hot == Start) ||
            running != timer.running() || minutes != timer.minuteView() || wide != (time.size() > 5))
            prepare(c, s);
        std::copy(face.begin(), face.end(), c.pixels);
        float ratio = float(timer.left) / timer.length();
        DWORD accent = timer.phase == Focus && timer.left ? mint : peach;
        for (auto &p : arc) {
            bool filled = p.angle < ratio;
            c.pixels[p.index] =
                blend(c.pixels[p.index], filled ? accent : white, p.coverage * (filled ? 224 : 66) / 255);
        }
        int step = minutes ? scalePx(13, s) : cell;
        int space = minutes ? cell : cell / 2;
        int left = scalePx(72, s) - (step * (int(time.size()) - 1) + space) / 2;
        for (auto ch : time) {
            int id = ch == L'm' ? 11 : ch - L'0';
            int start = left - (cell - (id >= 10 ? space : step)) / 2;
            auto src = digits.data() + id * cell * c.h;
            for (int y = 0; y < c.h; y++) {
                auto dst = c.pixels + y * c.w + start;
                for (int x = 0; x < cell; x++, src++)
                    if (*src)
                        dst[x] = blend(dst[x], 0xfafffb, *src);
            }
            left += id >= 10 ? space : step;
        }
    }
} face;
