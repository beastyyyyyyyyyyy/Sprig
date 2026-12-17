#pragma once
#include <map>
#include <set>
#include <cstdint>
#include <cwctype>
using Day = int;
constexpr Tick dayMs = 86400000;
Tick calendarMs(const SYSTEMTIME &st) {
    FILETIME ft = {};
    SystemTimeToFileTime(&st, &ft);
    return ((Tick(ft.dwHighDateTime) << 32) | ft.dwLowDateTime) / 10000;
}
Tick localMs() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    return calendarMs(t);
}
Day today() {
    return Day(localMs() / dayMs);
}
SYSTEMTIME dateOf(Day day) {
    Tick ticks = Tick(day) * dayMs * 10000;
    FILETIME ft = {DWORD(ticks), DWORD(ticks >> 32)};
    SYSTEMTIME t = {};
    FileTimeToSystemTime(&ft, &t);
    return t;
}
Day monthStart(Day d) {
    return d - dateOf(d).wDay + 1;
}
Day stepMonth(Day d, int dir) {
    Day start = monthStart(d);
    return monthStart(start + (dir > 0 ? 32 : -1));
}
wstring dateText(Day d, LPCWSTR format = L"ddd, MMM d") {
    auto t = dateOf(d);
    wchar_t buf[80] = {};
    GetDateFormatEx(L"en-US", 0, &t, format, buf, 80, nullptr);
    return buf;
}
wstring trim(wstring s) {
    auto a = s.find_first_not_of(L" \r\n\t");
    return a == wstring::npos ? L"" : s.substr(a, s.find_last_not_of(L" \r\n\t") - a + 1);
}
wstring duration(Tick ms) {
    auto h = ms / 3600000, m = ms / 60000 % 60, sec = ms / 1000 % 60;
    if (h)
        return to_wstring(h) + L"h " + to_wstring(m) + L"m";
    if (m)
        return to_wstring(m) + L"m" + (sec ? L" " + to_wstring(sec) + L"s" : L"");
    return to_wstring(sec) + L"s";
}
struct Plan {
    Day date = 0;
    wstring subject, at, notes;
    int minutes = 0; // zero marks an exam
};
struct Ledger {
    std::map<Day, std::map<wstring, Tick>> days;
    std::vector<Plan> plans;
    Tick total(Day date) const {
        Tick sum = 0;
        auto it = days.find(date);
        if (it != days.end())
            for (auto &p : it->second)
                sum += p.second;
        return sum;
    }
    wstring canonical(const wstring &name) const {
        for (auto i = days.rbegin(); i != days.rend(); ++i)
            for (auto &v : i->second)
                if (!_wcsicmp(v.first.c_str(), name.c_str()))
                    return v.first;
        for (auto &p : plans)
            if (!_wcsicmp(p.subject.c_str(), name.c_str()))
                return p.subject;
        return name;
    }
    void credit(const wstring &subject, Tick end, Tick amount) {
        while (amount) {
            Day date = Day((end - 1) / dayMs);
            Tick chunk = std::min(amount, end - Tick(date) * dayMs);
            days[date][subject] += chunk;
            end -= chunk;
            amount -= chunk;
        }
    }
    void order() {
        std::stable_sort(plans.begin(), plans.end(), [](const Plan &a, const Plan &b) {
            return a.date != b.date ? a.date < b.date : a.at < b.at;
        });
    }
} book;
wstring dataPath, active;
Tick sessionMs = 0, lastWrite = 0;
bool dirty = false, storeError = false, readError = false;
HWND planner = nullptr;
void repaintPlanner() {
    if (planner)
        InvalidateRect(planner, nullptr, FALSE);
}
bool storeBook() {
    if (dataPath.empty() || readError)
        return false;
    wstring tmp = dataPath + L".tmp";
    FILE *f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb"))
        return false;
    auto put = [&](auto value) { fwrite(&value, sizeof(value), 1, f); };
    auto str = [&](const wstring &s) {
        put(DWORD(s.size()));
        fwrite(s.data(), sizeof(wchar_t), s.size(), f);
    };
    put(DWORD(0x31525053));
    for (auto &d : book.days)
        for (auto &v : d.second) {
            put(DWORD(1));
            put(d.first);
            str(v.first);
            put(v.second);
        }
    for (auto &p : book.plans) {
        put(DWORD(2));
        put(p.date);
        str(p.subject);
        str(p.at);
        str(p.notes);
        put(p.minutes);
    }
    put(DWORD(0));
    bool ok = !ferror(f);
    if (fclose(f) != 0)
        ok = false;
    return ok &&
           MoveFileExW(tmp.c_str(), dataPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
void checkpoint(bool force = true) {
    if (!dirty || (!force && GetTickCount64() - lastWrite < 30000))
        return;
    lastWrite = GetTickCount64();
    storeError = !storeBook();
    dirty = storeError;
    if (storeError)
        repaintPlanner();
}
bool loadBook() {
    FILE *f = nullptr;
    if (_wfopen_s(&f, dataPath.c_str(), L"rb"))
        return errno == ENOENT;
    Ledger tmp;
    auto get = [&](auto &v) {
        if (fread(&v, sizeof(v), 1, f) != 1)
            throw 1;
    };
    auto str = [&]() {
        DWORD len;
        get(len);
        if (len > 8192)
            throw 1;
        wstring s(len, L' ');
        if (fread(s.data(), sizeof(wchar_t), len, f) != len)
            throw 1;
        return s;
    };
    try {
        DWORD code;
        get(code);
        if (code != 0x31525053)
            throw 1;
        for (int i = 0;; ++i) {
            get(code);
            if (!code)
                break;
            Day d;
            get(d);
            wstring name = str();
            if (i > 200000 || d <= 0 || d > 3000000 || name.empty() || name.size() > 60)
                throw 1;
            if (code == 1) {
                Tick ms;
                get(ms);
                tmp.days[d][name] = ms;
            } else if (code == 2) {
                Plan p{d, name, str(), str()};
                get(p.minutes);
                tmp.plans.push_back(p);
            } else
                throw 1;
        }
    } catch (...) {
        fclose(f);
        return false;
    }
    fclose(f);
    book = std::move(tmp);
    return true;
}
void initBook() {
    dataPath = file.substr(0, file.find_last_of(L"\\") + 1) + L"study.dat";
    readError = !loadBook();
    storeError = readError;
    if (readError)
        MessageBoxW(nullptr,
                    L"Sprig couldn’t read your study history. It will keep the original file untouched. "
                    L"Changes can only be kept in memory this time.",
                    L"Sprig", MB_ICONWARNING);
}
// Account only for the part of the current focus interval that elapsed since
// the last observation. Call before changing the deadline or current phase.
void account(Tick now, Tick wall) {
    if (!timer.running() || timer.phase != Focus)
        return;
    Tick from = timer.due - timer.left, end = std::min(now, timer.due);
    if (end <= from)
        return;
    if (active.empty())
        active = L"General";
    Tick elapsed = end - from;
    timer.left -= elapsed;
    sessionMs += elapsed;
    book.credit(active, wall - (now - end), elapsed);
    dirty = true;
}
void accountNow() {
    Tick now = GetTickCount64();
    account(now, localMs());
}
void openPlanner(int page = 0);
void updatePlanner();
void endSession(bool dayEnd);
void closePlanner() {
    if (planner)
        DestroyWindow(planner);
}
void syncUI();
void tick();
void startSession(wstring name, int minutes) {
    accountNow();
    checkpoint();
    active = book.canonical(name);
    sessionMs = 0;
    timer.focusOverride = minutes;
    timer.restart();
    timer.toggle(GetTickCount64());
    syncUI();
}
void endSession(bool dayEnd) {
    accountNow();
    timer.focusOverride = 0;
    timer.restart();
    active.clear();
    sessionMs = 0;
    checkpoint();
    syncUI();
    if (dayEnd)
        openPlanner(1);
}
