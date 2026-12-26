#pragma once
constexpr int PW = 806, PH = 584;
enum Item {
    Study = 10,
    Report,
    Schedule,
    PrevMonth,
    NextMonth,
    Today,
    BackPlans,
    MorePlans,
    Go,
    Finish,
    FinishDay,
    Pause,
    Log,
    RemoveLog,
    BackTotals,
    MoreTotals,
    ClearLog,
    Exam,
    Block,
    SavePlan,
    RemovePlan,
    NewPlan,
    DoBlock,
    Date = 100,
    Event = 200,
    Subject = 300,
    Row = 400,
    Weekday = 500
};
namespace ui {
int tab = 0, editing = -1, listPage = 0, totalsPage = 0, mouse = 0, held = 0;
Day day = 0;
bool block = false;
wstring selected, message;
HWND fields[4] = {};
HFONT font = nullptr;
HBRUSH brush = nullptr;
std::vector<std::pair<int, Area>> hits;
std::vector<wstring> subjects;
std::vector<std::pair<wstring, Tick>> totals;
std::vector<int> events;
wstring get(int i) {
    wchar_t data[2100] = {};
    GetWindowTextW(fields[i], data, 2100);
    return trim(data);
}
void set(int i, const wstring &s) {
    SetWindowTextW(fields[i], s.c_str());
}
void field(int i, int x, int y, int w, int h, int limit, const wstring &value) {
    float s = scaleOf(planner);
    auto px = [s](int a) { return scalePx(float(a), s); };
    MoveWindow(fields[i], px(x + 10), px(y + 7), px(w - 20), px(h - 12), TRUE);
    SendMessageW(fields[i], EM_SETLIMITTEXT, limit, 0);
    set(i, value);
    ShowWindow(fields[i], SW_SHOW);
}
void layout() {
    for (auto h : fields)
        ShowWindow(h, SW_HIDE);
    if (tab == 1 && day > today()) {
        repaintPlanner();
        schedule();
        return;
    }
    if (tab == 0) {
        field(0, 380, 226, 276, 36, 48, active);
        field(1, 668, 226, 96, 36, 3,
              to_wstring(timer.focusOverride ? timer.focusOverride : timer.cfg.mins[0]));
    } else if (tab == 1) {
        field(0, 380, 413, 276, 36, 48, selected);
        field(1, 668, 413, 96, 36, 4,
              selected.empty() ? L"" : to_wstring(book.days[day][selected] / 60000));
    } else {
        Plan p;
        if (editing >= 0)
            p = book.plans[editing];
        field(0, 380, 213, block ? 234 : 276, 36, 48, p.subject);
        field(2, block ? 626 : 668, 213, block ? 66 : 96, 36, 5, p.at);
        if (block)
            field(1, 704, 213, 60, 36, 3, to_wstring(p.minutes ? p.minutes : 25));
        field(3, 380, 285, 384, 116, 2000, p.notes);
    }
    repaintPlanner();
    schedule();
}
void reset(int page, Day when, int event = -1) {
    tab = page;
    day = when;
    editing = event;
    selected.clear();
    message.clear();
    mouse = held = 0;
    totalsPage = listPage = 0;
    block = event >= 0 && book.plans[event].minutes > 0;
    layout();
}
void refreshLists() {
    subjects.clear();
    totals.clear();
    events.clear();
    auto add = [](const wstring &v) {
        if (subjects.size() >= 3)
            return;
        if (std::find(subjects.begin(), subjects.end(), v) == subjects.end())
            subjects.push_back(v);
    };
    for (int i = 0; i < int(book.plans.size()); i++) {
        auto &e = book.plans[i];
        if (e.date >= day) {
            events.push_back(i);
            add(e.subject);
        }
    }
    for (auto i = book.days.rbegin(); i != book.days.rend() && subjects.size() < 3; ++i)
        for (auto &v : i->second)
            add(v.first);
    auto it = book.days.find(day);
    if (it != book.days.end())
        for (auto &v : it->second)
            if (v.second)
                totals.push_back(v);
    std::sort(totals.begin(), totals.end(), [](auto &a, auto &b) { return a.second > b.second; });
    totalsPage = std::min(totalsPage, std::max(0, (int(totals.size()) - 1) / 5));
    listPage = std::min(listPage, std::max(0, (int(events.size()) - 1) / 3));
}
void hitbox(int id, Area a) {
    hits.emplace_back(id, a);
}
int hit(float x, float y) {
    for (auto &v : hits)
        if (v.second.contains(x, y))
            return v.first;
    return 0;
}
void textFit(Draw &d, const wstring &str, float x, float y, float width, float size, DWORD color,
             bool bold = true) {
    GraphicsState st = d.g.Save();
    d.g.SetClip(RectF(x - 1, y - 15, width + 1, 31), CombineModeIntersect);
    Font f(bold ? L"Segoe UI Semibold" : L"Segoe UI", size, FontStyleRegular, UnitPixel);
    SolidBrush b(color);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    d.g.DrawString(str.c_str(), -1, &f, RectF(x, y - 15, width, 30), &fmt, &b);
    d.g.Restore(st);
}
void btn(Draw &d, int id, const wstring &label, float x, float y, float w, float h, bool primary = false,
         bool enabled = true, bool danger = false) {
    if (enabled)
        hitbox(id, {x, y, w, h});
    bool hotBtn = enabled && mouse == id;
    DWORD color = primary ? (hotBtn ? white : mint) : hotBtn ? line : 0xff30433b;
    d.box(x, y, w, h, 9, enabled ? color : 0xff26352f);
    d.txt(label, x + w / 2, y + h / 2 - 1, 14,
          !enabled  ? low
          : primary ? ink
          : danger  ? peach
                    : white,
          true);
}
void input(Draw &d, const wstring &label, float x, float y, float w, float h = 36) {
    d.txt(label, x, y - 15, 13, dim);
    HWND focused = GetFocus();
    int slot = h > 60 ? 3 : y == 213 && x > 380 && x < 700 ? 2 : x == 380 ? 0 : 1;
    d.box(x, y, w, h, 9, 0xff101d18, focused && focused == fields[slot] ? mint : line);
}
void leftSide(Draw &d) {
    d.box(20, 74, 320, 314, 16, surface);
    d.txt(dateText(day, L"MMMM yyyy"), 38, 101, 17, white);
    btn(d, PrevMonth, L"‹", 259, 86, 30, 30);
    btn(d, NextMonth, L"›", 294, 86, 30, 30);
    const wchar_t *week[] = {L"M", L"T", L"W", L"T", L"F", L"S", L"S"};
    for (int i = 0; i < 7; i++)
        d.txt(week[i], 54.f + i * 42, 137, 12, dim, true);
    Day first = monthStart(day), start = first - (dateOf(first).wDay + 6) % 7, last = stepMonth(day, 1),
        now = today();
    for (int i = 0; i < 42; i++) {
        Day date = start + i;
        float x = 54.f + (i % 7) * 42, y = 167.f + (i / 7) * 32;
        hitbox(Date + i, {x - 20, y - 15, 40, 32});
        bool chosen = day == date;
        if (chosen || mouse == Date + i || date == now)
            d.box(x - 17, y - 14, 34, 30, 10, chosen ? mint : line, date == now ? mint : 0);
        d.txt(to_wstring(dateOf(date).wDay), x, y - 2, 13,
              chosen                         ? ink
              : date < first || date >= last ? low
                                             : white,
              true);
        bool exam = false, prep = false;
        for (auto &p : book.plans) {
            if (p.date > date)
                break;
            if (p.date == date) {
                if (p.minutes)
                    prep = true;
                else
                    exam = true;
            }
        }
        if (exam || prep)
            d.dot(x - 4, y + 9, 2.4f, chosen ? ink : exam ? peach : 0xff9acbff);
        if (book.total(date))
            d.dot(x + 4, y + 9, 2.4f, chosen ? ink : mint);
    }
    d.dot(40, 364, 3, peach);
    d.txt(L"Exam", 49, 363, 12, dim);
    d.dot(92, 364, 3, 0xff9acbff);
    d.txt(L"Plan", 101, 363, 12, dim);
    d.dot(142, 364, 3, mint);
    d.txt(L"Studied", 151, 363, 12, dim);
    btn(d, Today, L"Today", 255, 350, 68, 27);
    d.txt(day == today() ? L"Coming up" : L"From " + dateText(day, L"MMM d"), 24, 416, 16, white);
    if (events.size() > 3) {
        btn(d, BackPlans, L"‹", 269, 402, 30, 27, false, listPage > 0);
        btn(d, MorePlans, L"›", 304, 402, 30, 27, false, (listPage + 1) * 3 < int(events.size()));
    }
    if (events.empty()) {
        d.txt(L"No upcoming exams or study blocks.", 24, 456, 14, dim, false, false);
        btn(d, NewPlan, L"+  Add a plan", 24, 480, 142, 36);
    }
    for (int i = 0; i < 3 && listPage * 3 + i < int(events.size()); i++) {
        int idx = events[listPage * 3 + i];
        auto &p = book.plans[idx];
        float y = 437.f + 44 * i;
        hitbox(Event + i, {20, y, 320, 42});
        if (mouse == Event + i || editing == idx)
            d.box(20, y, 320, 42, 9, surface);
        DWORD color = p.minutes ? 0xffa5d4ff : peach;
        d.box(23, y + 3, 53, 36, 9, p.minutes ? 0xff223940 : 0xff3c3429);
        d.txt(dateText(p.date, L"MMM"), 49, y + 11, 10, color, true);
        d.txt(dateText(p.date, L"d"), 49, y + 26, 15, color, true);
        textFit(d, p.subject, 92, y + 10, 228, 14, white);
        wstring line2 = p.minutes ? to_wstring(p.minutes) + L" min study block" : L"Exam";
        if (!p.at.empty())
            line2 += L"  ·  " + p.at;
        int diff = p.date - now;
        if (diff >= 0)
            line2 += diff == 0   ? L"  ·  Today"
                     : diff == 1 ? L"  ·  Tomorrow"
                                 : L"  ·  In " + to_wstring(diff) + L" days";
        d.txt(line2, 92, y + 29, 12, dim, false, false);
    }
}
void liveStatus(Draw &d) {
    bool live = !active.empty();
    textFit(d,
            live ? active + L"   ·   " + duration(sessionMs) + L" studied"
                 : L"Choose a subject and a focus interval.",
            380, 149, 378, 16, mint);
    wstring status = wstring(timer.label()) + L"   " + timer.time();
    if (live)
        status += timer.running() ? L"   ·   Running" : L"   ·   Paused";
    d.txt(status, 380, 177, 14, dim);
    d.txt(duration(book.total(today())), 380, 507, 25, white);
}
void studyView(Draw &d) {
    bool live = !active.empty();
    d.txt(live ? L"Current session" : L"Study session", 380, 107, 21, white);
    d.txt(dateText(today()), 706, 108, 13, dim, true);
    liveStatus(d);
    input(d, L"Subject", 380, 226, 276);
    input(d, L"Focus (min)", 668, 226, 96);
    if (subjects.empty())
        d.txt(L"Type a subject to start your first session.", 380, 291, 13, dim, false, false);
    for (int i = 0; i < 3 && i < int(subjects.size()); i++) {
        float x = 380.f + i * 130;
        hitbox(Subject + i, {x, 275, 124, 31});
        d.box(x, 275, 124, 31, 9, mouse == Subject + i ? line : 0xff2b3f36);
        textFit(d, subjects[i], x + 9, 289, 106, 13, dim);
    }
    btn(d, Go, live ? L"Switch subject" : L"Start study session", 380, 325, live ? 220.f : 384.f, 42,
        !live);
    if (live) {
        btn(d, Pause, timer.running() ? L"Pause" : L"Resume", 612, 325, 152, 42, true);
        btn(d, Finish, L"End study session", 380, 379, 384, 38);
    } else {
        d.dot(387, 396, 4, mint);
        d.txt(timer.cfg.single ? L"One countdown" : L"Breaks and pauses don’t count toward study time.",
              401, 395, 13, dim, false, false);
    }
    d.stroke(380, 441, 764, 441, 1, line);
    d.txt(L"Studied today", 380, 471, 14, dim);

    btn(d, FinishDay, L"End day", 622, 465, 142, 48);
}
void reportView(Draw &d) {
    d.txt(dateText(day, L"ddd, MMM d, yyyy"), 380, 105, 17, white);
    // Select any weekday to open its breakdown.
    Day monday = day - (dateOf(day).wDay + 6) % 7;
    const wchar_t *letters[] = {L"M", L"T", L"W", L"T", L"F", L"S", L"S"};
    Tick peak = 1;
    for (int k = 0; k < 7; k++)
        peak = std::max(peak, book.total(monday + k));
    for (int k = 0; k < 7; k++) {
        float x = 561.f + 19 * k;
        Tick value = book.total(monday + k);
        bool selectedDay = day == monday + k;
        if (monday + k <= today())
            hitbox(Weekday + k, {x - 9, 94, 18, 84});
        d.box(x - 5, 105, 10, 51, 5, mouse == Weekday + k ? 0xff557260 : line);
        if (value) {
            float bar = std::max(10.f, 51.f * float(value) / float(peak));
            d.box(x - 5, 156 - bar, 10, bar, 5, selectedDay ? mint : 0xff73b697);
        }
        d.txt(letters[k], x, 169, 11, selectedDay ? mint : dim, true);
    }
    d.txt(duration(book.total(day)), 380, 148, 28, mint);
    d.txt(L"Total focus time", 380, 176, 13, dim);
    if (totals.size() > 5) {
        btn(d, BackTotals, L"‹", 698, 134, 30, 28, false, totalsPage > 0);
        btn(d, MoreTotals, L"›", 734, 134, 30, 28, false, (totalsPage + 1) * 5 < int(totals.size()));
    }
    if (totals.empty()) {
        d.plant(570, 245, 1.1f);
        d.txt(L"No study time yet", 570, 289, 16, white, true);
        if (day <= today())
            d.txt(L"Log a subject below or start a session.", 570, 317, 14, dim, true, false);
    }
    for (int i = 0; i < 5 && totalsPage * 5 + i < int(totals.size()); i++) {
        auto &v = totals[totalsPage * 5 + i];
        float y = 192.f + 36 * i;
        hitbox(Row + i, {374, y, 398, 34});
        if (mouse == Row + i || selected == v.first)
            d.box(374, y, 398, 34, 8, line);
        textFit(d, v.first, 380, y + 15, 145, 14, white);
        d.box(531, y + 13, 132, 6, 3, 0xff44594f);
        float len = 132.f * float(v.second) / float(totals.front().second);
        constexpr DWORD colors[] = {mint, 0xffa6d2ff, peach, 0xffd3c3ff, 0xfff6db89};
        d.box(531, y + 13, std::max(6.f, len), 6, 3, colors[i]);
        d.txt(duration(v.second), 719, y + 15, 14, dim, true);
    }
    if (day > today()) {
        d.txt(L"Use Exams & plans to schedule future study.", 380, 427, 14, dim);
        return;
    }
    input(d, selected.empty() ? L"Subject" : L"Editing daily total", 380, 413, 276);
    input(d, L"Minutes", 668, 413, 96);
    btn(d, Log, selected.empty() ? L"Add time" : L"Save total", 380, 463, 164, 39, true);
    btn(d, ClearLog, L"Clear", 555, 463, 92, 39);
    btn(d, RemoveLog, L"Delete", 658, 463, 106, 39, false, !selected.empty(), true);
    if (message.empty() && !storeError)
        d.txt(L"Select a row to change its subject or total minutes.", 380, 532, 13, dim, false, false);
}
void planView(Draw &d) {
    d.txt(editing < 0 ? L"New plan" : L"Edit plan", 380, 105, 21, white);
    d.txt(dateText(day, L"MMM d, yyyy"), 696, 106, 14, mint, true);
    btn(d, Exam, L"Exam", 380, 138, 184, 36, !block);
    btn(d, Block, L"Study block", 576, 138, 188, 36, block);
    input(d, L"Subject", 380, 213, block ? 234.f : 276.f);
    input(d, L"HH:mm", block ? 626.f : 668.f, 213, block ? 66.f : 96.f);
    if (block)
        input(d, L"Min", 704, 213, 60);
    input(d, L"Topics, revision plan or location", 380, 285, 384, 116);
    btn(d, SavePlan, editing < 0 ? L"Add to calendar" : L"Save changes", 380, 422, 188, 40, true);
    btn(d, NewPlan, L"New", 578, 422, 82, 40);
    btn(d, RemovePlan, L"Delete", 670, 422, 94, 40, false, editing >= 0, true);
    if (block)
        btn(d, DoBlock, L"Start this study block", 380, 475, 384, 35);
    else
        d.txt(L"Choose the exam date on the calendar. Time is optional.", 380, 490, 13, dim, false, false);
}
void paint(Graphics &g) {
    Draw d(g);
    g.Clear(bg);
    hits.clear();
    refreshLists();
    d.plant(38, 36, .9f);
    d.txt(L"Sprig", 63, 34, 23, white);
    d.stroke(139, 25, 139, 45, 1, line);
    d.txt(L"Study planner", 155, 36, 14, dim, false, false);
    btn(d, Study, L"Session", 356, 17, 115, 38, tab == 0);
    btn(d, Report, L"Day report", 479, 17, 133, 38, tab == 1);
    btn(d, Schedule, L"Exams & plans", 620, 17, 166, 38, tab == 2);
    leftSide(d);
    d.box(356, 74, 430, 490, 16, surface);
    if (tab == 0)
        studyView(d);
    else if (tab == 1)
        reportView(d);
    else
        planView(d);
    if (storeError || !message.empty())
        textFit(d, storeError ? L"Couldn’t save history. Check your local storage." : message, 380, 532,
                384, 13, peach);
}
void fail(const wstring &why) {
    message = why;
    repaintPlanner();
}
bool confirm(const wstring &prompt) {
    return IDYES ==
           MessageBoxW(planner, prompt.c_str(), L"Sprig", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
}
bool validTime(const wstring &t) {
    if (t.empty())
        return true;
    return t.size() == 5 && t[2] == L':' && iswdigit(t[0]) && iswdigit(t[1]) && iswdigit(t[3]) &&
           iswdigit(t[4]) && _wtoi(t.c_str()) < 24 && _wtoi(t.c_str() + 3) < 60;
}
void changePlan(bool makeBlock) {
    if (makeBlock == block)
        return;
    auto name = get(0), at = get(2), notes = get(3);
    block = makeBlock;
    layout();
    set(0, name);
    set(2, at);
    set(3, notes);
}
void doItem(int id) {
    message.clear();
    repaintPlanner();
    wstring name = book.canonical(get(0));
    auto raw = get(1);
    int mins = _wtoi(raw.c_str());
    if (raw.find_first_not_of(L"0123456789") != wstring::npos)
        mins = -1;
    if (id >= Weekday && id < Weekday + 7) {
        reset(1, day - (dateOf(day).wDay + 6) % 7 + id - Weekday);
        return;
    }
    if (id == Study || id == Report || id == Schedule) {
        if (timer.running())
            tick();
        if (tab != id - Study) {
            reset(id - Study, id == Study ? today() : day);
            if (IsWindowVisible(fields[0]))
                SetFocus(fields[0]);
        }
        return;
    }
    if (id == Date || (id > Date && id < Date + 42) || id == PrevMonth || id == NextMonth || id == Today) {
        Day start = monthStart(day);
        Day target = id == Today       ? today()
                     : id == PrevMonth ? stepMonth(day, -1)
                     : id == NextMonth ? stepMonth(day, 1)
                                       : start - (dateOf(start).wDay + 6) % 7 + id - Date;
        if (target < 1 || target > 3000000)
            return;
        if (tab == 2) {
            day = target;
            listPage = 0;
        } else
            reset(target > today() ? 2 : 1, target);
        return;
    }
    if (id >= Event && id < Event + 3) {
        if (id - Event + listPage * 3 >= int(events.size()))
            return;
        int idx = events[id - Event + listPage * 3];
        if (idx >= int(book.plans.size()))
            return;
        reset(2, book.plans[idx].date, idx);
        return;
    }
    if (id >= Subject && id < Subject + int(subjects.size()) && id < Subject + 3) {
        set(0, subjects[id - Subject]);
        return;
    }
    if (id >= Row && id < Row + 5) {
        if (id - Row + totalsPage * 5 >= int(totals.size()))
            return;
        selected = totals[id - Row + totalsPage * 5].first;
        layout();
        return;
    }
    switch (id) {
    case BackPlans:
        listPage = std::max(0, listPage - 1);
        break;
    case MorePlans:
        ++listPage;
        break;
    case BackTotals:
        totalsPage = std::max(0, totalsPage - 1);
        break;
    case MoreTotals:
        ++totalsPage;
        break;
    case Exam:
        changePlan(false);
        break;
    case Block:
        changePlan(true);
        break;
    case NewPlan:
        reset(2, day);
        break;
    case SavePlan: {
        if (name.empty())
            return fail(L"Enter a subject.");
        if (!validTime(get(2)))
            return fail(L"Use 24-hour time like 09:30 or leave it empty.");
        if (block && (mins < 1 || mins > 180))
            return fail(L"Choose a study block of 1 to 180 minutes.");
        Plan p{day, name, get(2), get(3), block ? mins : 0};
        if (editing < 0)
            book.plans.push_back(p);
        else
            book.plans[editing] = p;
        book.order();
        dirty = true;
        checkpoint();
        reset(2, day);
        message = L"Saved. Select the entry on the left to edit it.";
        break;
    }
    case RemovePlan:
        if (editing >= 0 && confirm(L"Delete this calendar entry?")) {
            book.plans.erase(book.plans.begin() + editing);
            dirty = true;
            checkpoint();
            reset(2, day);
        }
        break;
    case Go:
    case DoBlock:
        if (name.empty())
            return fail(L"Enter a subject.");
        if (mins < 1 || mins > MaxMinutes)
            return fail(L"Choose a focus interval of 1 to 180 minutes.");
        if (!active.empty() && !confirm(L"Save the current session and start a new one?"))
            return;
        startSession(name, mins);
        visible(true);
        closePlanner();
        return;
    case Pause:
        action(Start);
        break;
    case Finish:
        endSession(false);
        reset(1, today());
        message = L"Session saved.";
        break;
    case FinishDay:
        endSession(true);
        break;
    case ClearLog:
        selected.clear();
        layout();
        break;
    case Log:
    case RemoveLog: {
        if (day > today())
            return;
        if (id == Log && name.empty())
            return fail(L"Enter a subject.");
        if (id == Log && (mins < 1 || mins > 1440))
            return fail(L"Enter 1 to 1,440 minutes.");
        if (day == today() && !active.empty() && !_wcsicmp(selected.c_str(), active.c_str()))
            return fail(L"End your session before correcting its total.");
        if (id == RemoveLog && !confirm(L"Remove this subject’s total for the selected day?"))
            return;
        Tick amount = Tick(mins) * 60000;
        auto &values = book.days[day];
        if (id == Log) {
            Tick prior = selected.empty() ? 0 : values[selected];
            if (book.total(day) - prior + amount > dayMs)
                return fail(L"The total can’t exceed 24 hours.");
        }
        if (!selected.empty())
            values.erase(selected);
        if (id == Log)
            values[name] += amount;
        dirty = true;
        checkpoint();
        selected.clear();
        layout();
        message = id == Log ? L"Study time saved." : L"Time removed.";
        break;
    }
    }
}
void fonts() {
    HFONT next = CreateFontW(-scalePx(15, scaleOf(planner)), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                             0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    for (auto h : fields)
        SendMessageW(h, WM_SETFONT, (WPARAM)next, TRUE);
    if (font)
        DeleteObject(font);
    font = next;
}
void resize(POINT center) {
    float s = scaleOf(planner);
    RECT r = {0, 0, scalePx(PW, s), scalePx(PH, s)};
    AdjustWindowRectExForDpi(&r, GetWindowLongW(planner, GWL_STYLE), FALSE, 0, GetDpiForWindow(planner));
    int w = r.right - r.left, h = r.bottom - r.top;
    auto pt = fit(workArea(center), {center.x - w / 2, center.y - h / 2}, w, h);
    SetWindowPos(planner, nullptr, pt.x, pt.y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    float s = scaleOf(h);
    auto target = [&]() { return hit(GET_X_LPARAM(l) / s, GET_Y_LPARAM(l) / s); };
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        if (tab == 0 && ps.rcPaint.left == scalePx(377, s) && ps.rcPaint.top == scalePx(129, s) &&
            ps.rcPaint.bottom == scalePx(529, s) && ps.rcPaint.right == scalePx(761, s)) {
            Graphics g(dc);
            g.ScaleTransform(s, s);
            Draw d(g);
            SolidBrush fill(surface);
            g.FillRectangle(&fill, 375, 124, 390, 70);
            g.FillRectangle(&fill, 375, 483, 235, 47);
            liveStatus(d);
        } else if (r.right > 0 && r.bottom > 0) {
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
    case WM_DPICHANGED:
        if (planner) {
            RECT *r = (RECT *)l;
            wstring vals[4];
            for (int i = 0; i < 4; i++)
                vals[i] = get(i);
            resize({(r->left + r->right) / 2, (r->top + r->bottom) / 2});
            fonts();
            layout();
            for (int i = 0; i < 4; i++)
                set(i, vals[i]);
        }
        return 0;
    case WM_SIZE:
        if (planner)
            schedule();
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_COMMAND:
        if (HIWORD(w) == EN_SETFOCUS || HIWORD(w) == EN_KILLFOCUS)
            repaintPlanner();
        break;
    case WM_CTLCOLOREDIT:
        SetBkColor((HDC)w, RGB(16, 29, 24));
        SetTextColor((HDC)w, RGB(246, 250, 247));
        return (LRESULT)brush;
    case WM_MOUSEMOVE: {
        int id = target();
        track(h);
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        if (mouse != id) {
            mouse = id;
            repaintPlanner();
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        mouse = 0;
        repaintPlanner();
        return 0;
    case WM_LBUTTONDOWN:
        held = target();
        SetCapture(h);
        return 0;
    case WM_CAPTURECHANGED:
        held = 0;
        return 0;
    case WM_LBUTTONUP: {
        int id = held;
        ReleaseCapture();
        if (id && id == target())
            doItem(id);
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) {
            DestroyWindow(h);
            return 0;
        }
        break;
    case WM_DESTROY:
        planner = nullptr;
        schedule();
        DeleteObject(brush);
        DeleteObject(font);
        brush = nullptr;
        font = nullptr;
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
} // namespace ui
bool detailedClock() {
    return (IsWindowVisible(widget) && !timer.minuteView()) || (quick::handle && !quick::options) ||
           (planner && !IsIconic(planner) && ui::tab == 0);
}
void updatePlanner() {
    if (planner && !IsIconic(planner) && ui::tab != 2) {
        if (!secondTick)
            repaintPlanner();
        else if (ui::tab == 0) {
            float s = scaleOf(planner);
            RECT status = {scalePx(377, s), scalePx(129, s), scalePx(761, s), scalePx(192, s)};
            RECT total = {scalePx(377, s), scalePx(484, s), scalePx(608, s), scalePx(529, s)};
            InvalidateRect(planner, &status, FALSE);
            InvalidateRect(planner, &total, FALSE);
        } else if (ui::day == today() && timer.phase == Focus &&
                   (!detailedClock() || timer.left / 1000 % 15 == 0))
            repaintPlanner();
    }
    if (quick::handle && !quick::options) {
        if (!secondTick)
            quick::build();
        InvalidateRect(quick::handle, nullptr, FALSE);
    }
}
void openPlanner(int page) {
    using namespace ui;
    if (!graphicsReady())
        return;
    if (timer.running())
        tick();
    if (!planner) {
        WNDCLASSW wc = {};
        wc.hInstance = instance;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"Sprig.Planner.1";
        wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassW(&wc);
        RECT r = workArea(position);
        POINT c = {(r.right + r.left) / 2, (r.top + r.bottom) / 2};
        planner = CreateWindowExW(0, wc.lpszClassName, L"Sprig   •   Study planner",
                                  WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, c.x, c.y, 10,
                                  10, nullptr, nullptr, instance, nullptr);
        if (!planner)
            return;
        BOOL dark = TRUE;
        DwmSetWindowAttribute(planner, 20, &dark, sizeof(dark));
        brush = CreateSolidBrush(RGB(16, 29, 24));
        for (int i = 0; i < 4; i++) {
            DWORD flags =
                WS_CHILD | WS_TABSTOP |
                (i == 3 ? (ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL) : ES_AUTOHSCROLL);
            fields[i] = CreateWindowExW(0, L"EDIT", L"", flags, 0, 0, 1, 1, planner,
                                        (HMENU)(INT_PTR)(i + 1), instance, nullptr);
        }
        fonts();
        resize(c);
    }
    reset(page, today());

    ShowWindow(planner, SW_RESTORE);
    SetForegroundWindow(planner);
    if (page == 0 || page == 2)
        SetFocus(fields[0]);
    schedule();
}
