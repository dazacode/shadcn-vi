// shadcn-vi data components: dates (Calendar, Date Picker), Data Table (sorting, filtering, selection, pagination) and
// Charts (bar, line, area) with shadcn's chart tooltip.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <compare>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "overlays.hpp"

namespace shadcn_vi {

// ---- dates -----------------------------------------------------------------------------------------------------------
struct Date {
    int y = 0, m = 0, d = 0;   // m 1..12, d 1..31; all 0: no date
    constexpr bool Valid() const { return m >= 1 && m <= 12 && d >= 1; }
    constexpr auto operator<=>(const Date&) const = default;
};
constexpr bool IsLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
constexpr int DaysInMonth(int y, int m) {
    constexpr int k[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && IsLeapYear(y) ? 29 : k[(m - 1 + 12) % 12];
}
// Days since 1970-01-01 (proleptic Gregorian; Howard Hinnant's days_from_civil).
constexpr long DaysFromCivil(Date dt) {
    const int y = dt.y - (dt.m <= 2 ? 1 : 0);
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned mp = static_cast<unsigned>(dt.m > 2 ? dt.m - 3 : dt.m + 9);
    const unsigned doy = (153 * mp + 2) / 5 + static_cast<unsigned>(dt.d) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long>(doe) - 719468;
}
constexpr Date CivilFromDays(long z) {
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const int d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    const int m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    const int y = static_cast<int>(static_cast<long>(yoe) + era * 400) + (m <= 2 ? 1 : 0);
    return {y, m, d};
}
// 0 = Sunday ... 6 = Saturday.
constexpr int Weekday(Date dt) {
    const long z = DaysFromCivil(dt);
    return static_cast<int>(z >= -4 ? (z + 4) % 7 : (z + 5) % 7 + 6);
}
constexpr Date AddDays(Date dt, int n) { return CivilFromDays(DaysFromCivil(dt) + n); }
// Months later (or earlier), the day clamped to the month's length (Jan 31 + 1 month = Feb 28 / 29).
constexpr Date AddMonths(Date dt, int n) {
    int idx = dt.y * 12 + (dt.m - 1) + n;
    const int y = idx >= 0 ? idx / 12 : (idx - 11) / 12;
    const int m = idx - y * 12 + 1;
    return {y, m, std::min(dt.d, DaysInMonth(y, m))};
}
inline constexpr std::string_view kMonthNames[] = {"January", "February", "March",     "April",   "May",      "June",
                                                   "July",    "August",   "September", "October", "November", "December"};
inline constexpr std::string_view kWeekdayShort[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
// "June 1st, 2025" (date-fns "PPP").
inline std::string FormatDate(Date dt) {
    if (!dt.Valid()) return {};
    const int d = dt.d;
    const char* suf = (d % 100 >= 11 && d % 100 <= 13) ? "th" : d % 10 == 1 ? "st" : d % 10 == 2 ? "nd" : d % 10 == 3 ? "rd" : "th";
    return std::string(kMonthNames[dt.m - 1]) + " " + std::to_string(d) + suf + ", " + std::to_string(dt.y);
}

// ---- Calendar --------------------------------------------------------------------------------------------------------
enum class CalendarMode { Single, Range };
struct CalendarState {
    Date month;                 // any day of the month shown
    Date cursor;                // the day the keys are on
    Date selected;              // Single
    Date rangeStart, rangeEnd;  // Range
};
struct CalendarProps {
    CalendarMode mode = CalendarMode::Single;
    Date today;                 // drawn bg-accent (not read from the clock, so tests and previews are stable)
    bool border = true;         // rounded-md border, as in the examples
};
inline constexpr float kCalendarW = 12 + 7 * 32 + 12, kCalendarH = 12 + 32 + 8 + 20 + 8 + 6 * 32 + 5 * 8 + 12;
// The month's grid starts on the Sunday on or before its first day; six weeks are shown (outside days muted).
inline Date CalendarGridStart(Date month) {
    const Date first{month.y, month.m, 1};
    return AddDays(first, -Weekday(first));
}
// Calendar (react-day-picker): p-3, a caption with ghost chevron buttons, weekday names (text-[0.8rem] muted), days
// size-8: selected bg-primary, today bg-accent, a range's middle bg-accent. The focused grid takes the arrows (a day /
// a week; it gives Up / Down back from its first / last week), Page Up / Down (a month), Home / End (the week's ends)
// and Enter (select). Returns true when the selection changed.
inline bool Calendar(Ctx& c, std::string_view id, Vec2 pos, CalendarState& st, const CalendarProps& p = {}) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    if (!st.month.Valid()) st.month = p.today.Valid() ? p.today : Date{2025, 1, 1};
    if (!st.cursor.Valid()) st.cursor = st.selected.Valid() ? st.selected : Date{st.month.y, st.month.m, 1};
    const Rect r{pos.x, pos.y, kCalendarW, kCalendarH};
    if (p.border) {
        ui.RoundedRect(r, t.RadiusMd(), t.background);
        ui.RoundedBorder(r, t.RadiusMd(), t.border);
    }
    c.PushID(id);
    // Caption and month buttons.
    const Rect cap{r.x + 12, r.y + 12, 7 * 32, 32};
    const std::string title = std::string(kMonthNames[st.month.m - 1]) + " " + std::to_string(st.month.y);
    ui.DrawText(title, cap.CenterX(), cap.y + 6, text::sm.Medium(), t.foreground, Align::Center);
    ButtonProps nav{ButtonVariant::Ghost, ButtonSize::IconSm, {}, "chevron-left"};
    if (Button(c, Rect{cap.x, cap.y, 32, 32}, nav, "prev")) st.month = AddMonths(st.month, -1), st.cursor = AddMonths(st.cursor, -1);
    nav.icon = "chevron-right";
    if (Button(c, Rect{cap.Right() - 32, cap.y, 32, 32}, nav, "next")) st.month = AddMonths(st.month, 1), st.cursor = AddMonths(st.cursor, 1);
    // Weekdays.
    const float wy = cap.Bottom() + 8;
    for (int i = 0; i < 7; ++i)
        ui.DrawText(kWeekdayShort[i], cap.x + 16 + 32 * static_cast<float>(i), wy + 2, text::xs.Leading(16), t.mutedForeground, Align::Center);
    // The grid.
    const Date start = CalendarGridStart(st.month);
    const float gy = wy + 28;
    const Rect grid{cap.x, gy, 7 * 32, 6 * 32 + 5 * 8};
    const long cur = DaysFromCivil(st.cursor) - DaysFromCivil(start);
    const int curRow = static_cast<int>(cur / 7);
    std::uint32_t flags = kFocusable | kWantsLeftRight | kWantsPage | kDefaultFocus;
    if (curRow > 0) flags |= kWantsUp;
    if (curRow < 5) flags |= kWantsDown;
    const ItemState s = c.Item(c.GetID("grid"), grid, flags);
    bool changed = false;
    auto choose = [&](Date d) {
        if (p.mode == CalendarMode::Single) {
            st.selected = st.selected == d ? Date{} : d;
        } else if (!st.rangeStart.Valid() || st.rangeEnd.Valid()) {
            st.rangeStart = d, st.rangeEnd = {};
        } else {
            st.rangeEnd = d;
            if (st.rangeEnd < st.rangeStart) std::swap(st.rangeStart, st.rangeEnd);
        }
        changed = true;
    };
    if (s.focused) {
        if (c.in.left) st.cursor = AddDays(st.cursor, -1), c.in.left = false;
        if (c.in.right) st.cursor = AddDays(st.cursor, 1), c.in.right = false;
        if (c.in.up) st.cursor = AddDays(st.cursor, -7), c.in.up = false;
        if (c.in.down) st.cursor = AddDays(st.cursor, 7), c.in.down = false;
        if (c.in.pageUp) st.cursor = AddMonths(st.cursor, -1), c.in.pageUp = false;
        if (c.in.pageDown) st.cursor = AddMonths(st.cursor, 1), c.in.pageDown = false;
        if (c.in.home) st.cursor = AddDays(st.cursor, -Weekday(st.cursor)), c.in.home = false;
        if (c.in.end) st.cursor = AddDays(st.cursor, 6 - Weekday(st.cursor)), c.in.end = false;
        if (st.cursor.y != st.month.y || st.cursor.m != st.month.m) st.month = {st.cursor.y, st.cursor.m, 1};
        if (s.activated && !(c.in.hasMouse && c.in.mouseReleased)) choose(st.cursor);
    }
    const Date start2 = CalendarGridStart(st.month);
    for (int i = 0; i < 42; ++i) {
        const Date d = AddDays(start2, i);
        const Rect cell{grid.x + 32 * static_cast<float>(i % 7), grid.y + 40 * static_cast<float>(i / 7), 32, 32};
        const bool outside = d.m != st.month.m;
        const bool sel = p.mode == CalendarMode::Single ? d == st.selected
                                                        : (d == st.rangeStart || d == st.rangeEnd);
        const bool inRange = p.mode == CalendarMode::Range && st.rangeStart.Valid() && st.rangeEnd.Valid() &&
                             d > st.rangeStart && d < st.rangeEnd;
        if (c.in.hasMouse && s.hovered && cell.Contains(c.in.mouse)) {
            if (c.in.mousePressed) st.cursor = d;
            if (c.in.mouseReleased) choose(d);
        }
        Color fg = outside ? t.mutedForeground : t.foreground;
        if (inRange) {
            const bool rowStart = i % 7 == 0, rowEnd = i % 7 == 6;
            ui.RoundedRect(cell, t.RadiusMd(), t.accent, (rowStart ? Ui::kLeft : 0u) | (rowEnd ? Ui::kRight : 0u));
            fg = t.accentForeground;
        } else if (sel) {
            if (p.mode == CalendarMode::Range && st.rangeEnd.Valid() && st.rangeStart != st.rangeEnd) {
                // The range continues under the next / previous day.
                const bool isStart = d == st.rangeStart;
                if ((isStart && i % 7 != 6) || (!isStart && i % 7 != 0))
                    ui.FillRect(isStart ? Rect{cell.CenterX(), cell.y, 16, 32} : Rect{cell.x, cell.y, 16, 32}, t.accent);
            }
            ui.RoundedRect(cell, t.RadiusMd(), t.primary);
            fg = t.primaryForeground;
        } else if (d == p.today) {
            ui.RoundedRect(cell, t.RadiusMd(), t.accent);
            fg = t.accentForeground;
        } else if (c.in.hasMouse && s.hovered && cell.Contains(c.in.mouse)) {
            ui.RoundedRect(cell, t.RadiusMd(), t.accent);
        }
        ui.DrawText(std::to_string(d.d), cell.CenterX(), cell.y + 6, text::sm, outside && !sel ? Alpha(fg, 0.8f) : fg, Align::Center);
        if (s.focusVisible && d == st.cursor) FocusRing(ui, cell, t.RadiusMd());
    }
    c.PopID();
    return changed;
}

// ---- Date Picker -----------------------------------------------------------------------------------------------------
struct DatePickerState {
    bool open = false;
    CalendarState calendar;
};
// An outline button (w-[280px] justify-start font-normal, a calendar icon, the date as "June 1st, 2025" or a muted
// placeholder) that opens a Calendar in a popover. Picking a day closes it. Returns true on change.
inline bool DatePicker(Ctx& c, std::string_view id, Rect trigger, DatePickerState& st, const CalendarProps& p = {},
                       std::string_view placeholder = "Pick a date") {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    c.PushID(id);
    ButtonProps b{ButtonVariant::Outline, ButtonSize::Default, " "};
    b.focused = st.open;
    if (Button(c, trigger, b, "trigger")) st.open = !st.open;
    ui.Icon("calendar", {trigger.x + 12, trigger.y, 16, trigger.h}, 16, t.foreground);
    const std::string label = FormatDate(st.calendar.selected);
    ui.DrawText(label.empty() ? placeholder : std::string_view(label), trigger.x + 36, std::round(trigger.CenterY() - 10),
                text::sm, label.empty() ? t.mutedForeground : t.foreground);
    bool changed = false;
    if (st.open) {
        const Rect panel = PlacePopup(trigger, {kCalendarW, kCalendarH}, Side::Bottom, false);
        const Id scope = detail::ScopeOf(c, id);
        c.BeginOverlay(scope, kZPopover, true, panel);
        PopoverSurface(ui, panel);
        CalendarProps cp = p;
        cp.border = false;
        changed = Calendar(c, "calendar", {panel.x, panel.y}, st.calendar, cp);
        c.EndOverlay();
        if (changed || c.Dismissed(scope) || (c.ClickedOutside(panel) && !(c.in.hasMouse && trigger.Contains(c.in.mouse))))
            st.open = false;
    }
    c.PopID();
    return changed;
}

// ---- Data Table ------------------------------------------------------------------------------------------------------
struct DataColumn {
    std::string_view header;
    float width = 0;            // 0: share the rest
    Align align = Align::Left;
    bool sortable = false;      // a ghost header button with arrow-up-down
    bool numeric = false;       // sort by the number in the cell ("$316.00", "12 %")
};
struct DataTableState {
    int sortCol = -1;
    bool desc = false;
    std::vector<bool> selected; // by row index in the data
    int page = 0, pageSize = 5;
    int cursor = 0;             // the row on the page the keys are on; -1: the header
    int headerCol = 0;          // with cursor -1: the column (-1: select all)
    TextState filter;
    int filterCol = 0;          // the column the filter searches
};
// The number in a cell: digits, '.', '-' kept; "$1,250.50" -> 1250.5. No number: 0.
inline double CellNumber(std::string_view s) {
    std::string n;
    for (char ch : s)
        if ((ch >= '0' && ch <= '9') || ch == '.' || (ch == '-' && n.empty())) n += ch;
    return n.empty() ? 0 : std::strtod(n.c_str(), nullptr);
}
// Row indices whose `col` contains `query` (case-insensitive), sorted by `sortCol` (stable; numbers by value).
inline std::vector<int> DataTableRows(std::span<const std::vector<std::string>> rows, std::span<const DataColumn> cols,
                                      std::string_view query, int filterCol, int sortCol, bool desc) {
    auto lower = [](std::string_view s) {
        std::string o(s);
        for (char& ch : o) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return o;
    };
    const std::string q = lower(query);
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const auto& row = rows[static_cast<std::size_t>(i)];
        if (!q.empty() && (filterCol < 0 || filterCol >= static_cast<int>(row.size()) ||
                           lower(row[static_cast<std::size_t>(filterCol)]).find(q) == std::string::npos))
            continue;
        out.push_back(i);
    }
    if (sortCol >= 0 && sortCol < static_cast<int>(cols.size())) {
        const bool num = cols[static_cast<std::size_t>(sortCol)].numeric;
        const auto sc = static_cast<std::size_t>(sortCol);
        std::stable_sort(out.begin(), out.end(), [&](int a, int b) {
            const auto& x = rows[static_cast<std::size_t>(a)][sc];
            const auto& y = rows[static_cast<std::size_t>(b)][sc];
            if (num) {
                const double u = CellNumber(x), v = CellNumber(y);
                return desc ? u > v : u < v;
            }
            const std::string lx = lower(x), ly = lower(y);
            return desc ? lx > ly : lx < ly;
        });
    }
    return out;
}
struct DataTableResult {
    bool changed = false;       // sorting, filtering, selection or page changed
    int activated = -1;         // unused by the table itself; rows toggle selection
};
// The tasks / payments data table: a filter input, a bordered table with a select column (Checkbox), sortable headers,
// rows (selected: bg-muted), "N of M row(s) selected." and Previous / Next. The table is one focusable grid: Up / Down
// move between the header and the rows, Left / Right pick a header column, Enter / Space sorts by it (again: reverse)
// or toggles the row's selection. Fits `r` (rows of 49 px; pageSize from the caller).
inline DataTableResult DataTable(Ctx& c, std::string_view id, Rect r, std::span<const DataColumn> cols,
                                 std::span<const std::vector<std::string>> rows, DataTableState& st,
                                 std::string_view filterPlaceholder = "Filter...") {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    DataTableResult out;
    st.selected.resize(rows.size(), false);
    c.PushID(id);
    // Toolbar.
    InputProps ip;
    ip.placeholder = filterPlaceholder;
    if (TextInput(c, "filter", Rect{r.x, r.y, std::min(384.0f, r.w * 0.45f), 36}, st.filter, ip).changed) st.page = 0, out.changed = true;
    const auto order = DataTableRows(rows, cols, st.filter.text, st.filterCol, st.sortCol, st.desc);
    const int total = static_cast<int>(order.size());
    const int pages = std::max(1, (total + st.pageSize - 1) / st.pageSize);
    st.page = std::clamp(st.page, 0, pages - 1);
    const int first = st.page * st.pageSize, onPage = std::min(st.pageSize, total - first);
    // Table frame.
    const float headH = 40, rowH = 49;
    const Rect tr{r.x, r.y + 52, r.w, headH + rowH * static_cast<float>(std::max(onPage, 1))};
    ui.RoundedBorder(tr, t.RadiusMd(), t.border);
    std::vector<TableColumn> tc{{"", 40}};
    for (const auto& col : cols) tc.push_back({col.header, col.width, col.align});
    const auto colR = TableColumns(tr, tc);
    std::uint32_t flags = kFocusable | kWantsPage;
    if (st.cursor > -1) flags |= kWantsUp;
    if (st.cursor < onPage - 1) flags |= kWantsDown;
    if (st.cursor == -1) flags |= kWantsLeftRight;
    const ItemState s = c.Item(c.GetID("grid"), tr, flags);
    if (s.focused) {
        if (c.in.up) --st.cursor, c.in.up = false;
        if (c.in.down) ++st.cursor, c.in.down = false;
        if (st.cursor == -1 && c.in.left) --st.headerCol, c.in.left = false;
        if (st.cursor == -1 && c.in.right) ++st.headerCol, c.in.right = false;
        if (c.in.pageDown && st.page < pages - 1) ++st.page, out.changed = true, c.in.pageDown = false;
        if (c.in.pageUp && st.page > 0) --st.page, out.changed = true, c.in.pageUp = false;
    }
    st.cursor = std::clamp(st.cursor, -1, std::max(-1, onPage - 1));
    st.headerCol = std::clamp(st.headerCol, -1, static_cast<int>(cols.size()) - 1);
    auto toggleAll = [&] {
        bool all = onPage > 0;
        for (int i = 0; i < onPage; ++i) all = all && st.selected[static_cast<std::size_t>(order[static_cast<std::size_t>(first + i)])];
        for (int i = 0; i < onPage; ++i) st.selected[static_cast<std::size_t>(order[static_cast<std::size_t>(first + i)])] = !all;
        out.changed = true;
    };
    auto sortBy = [&](int col) {
        if (!cols[static_cast<std::size_t>(col)].sortable) return;
        if (st.sortCol == col) st.desc = !st.desc;
        else st.sortCol = col, st.desc = false;
        out.changed = true;
    };
    if (s.activated && !(c.in.hasMouse && c.in.mouseReleased)) {
        if (st.cursor == -1) st.headerCol < 0 ? toggleAll() : sortBy(st.headerCol);
        else if (onPage > 0) {
            const auto k = static_cast<std::size_t>(order[static_cast<std::size_t>(first + st.cursor)]);
            st.selected[k] = !st.selected[k];
            out.changed = true;
        }
    }
    // Header.
    auto checkbox = [&](Rect cell, bool on, bool some) {
        const Rect box{std::round(cell.CenterX() - 8), std::round(cell.CenterY() - 8), 16, 16};
        if (on || some) {
            ui.RoundedRect(box, 4, t.primary);
            ui.Icon(on ? "check" : "minus", box, 14, t.primaryForeground);
        } else {
            if (t.dark) ui.RoundedRect(box, 4, Alpha(t.input, 0.3f));
            ui.RoundedBorder(box, 4, t.input);
        }
        return box;
    };
    int nSel = 0, pageSel = 0;
    for (std::size_t i = 0; i < st.selected.size(); ++i) nSel += st.selected[i] ? 1 : 0;
    for (int i = 0; i < onPage; ++i) pageSel += st.selected[static_cast<std::size_t>(order[static_cast<std::size_t>(first + i)])] ? 1 : 0;
    const Rect hb = checkbox({colR[0].x, tr.y, 40, headH}, onPage > 0 && pageSel == onPage, pageSel > 0 && pageSel < onPage);
    if (s.focusVisible && st.cursor == -1 && st.headerCol == -1) FocusRing(ui, hb, 4);
    if (c.in.hasMouse && s.hovered && c.in.mouseReleased && Rect{colR[0].x, tr.y, 40, headH}.Contains(c.in.mouse)) toggleAll();
    for (std::size_t k = 0; k < cols.size(); ++k) {
        const Rect cell{colR[k + 1].x, tr.y, colR[k + 1].w, headH};
        const auto& col = cols[k];
        if (col.sortable) {
            const float w = ui.TextWidth(col.header, text::sm.Medium()) + 16 + 8 + 16;
            const Rect b{col.align == Align::Right ? cell.Right() - 4 - w : cell.x + 4, cell.y + 4, w, 32};
            const bool on = s.focusVisible && st.cursor == -1 && st.headerCol == static_cast<int>(k);
            const bool hov = c.in.hasMouse && s.hovered && b.Contains(c.in.mouse);
            if (on || hov) ui.RoundedRect(b, t.RadiusMd(), Alpha(t.accent, t.dark ? 0.6f : 1.0f));
            ui.DrawText(col.header, b.x + 12, b.y + 6, text::sm.Medium(), t.foreground);
            const char* icon = st.sortCol == static_cast<int>(k) ? (st.desc ? "arrow-down" : "arrow-up") : "arrow-up-down";
            ui.Icon(icon, {b.Right() - 28, b.y, 16, 32}, 16, st.sortCol == static_cast<int>(k) ? t.foreground : t.mutedForeground);
            if (on) FocusRing(ui, b, t.RadiusMd());
            if (hov && c.in.mouseReleased) sortBy(static_cast<int>(k));
        } else {
            Text(ui, {TableCellX(cell, col.align), cell.y + 10}, col.header, {text::sm.Medium(), t.foreground, col.align, cell.w - 16});
        }
    }
    ui.FillRect({tr.x + 1, tr.y + headH - 1, tr.w - 2, 1}, t.border);
    // Rows.
    if (onPage <= 0) {
        ui.DrawText("No results.", tr.CenterX(), tr.y + headH + 14, text::sm, t.foreground, Align::Center);
    }
    for (int i = 0; i < onPage; ++i) {
        const int row = order[static_cast<std::size_t>(first + i)];
        const Rect rr{tr.x + 1, tr.y + headH + rowH * static_cast<float>(i), tr.w - 2, rowH};
        const bool sel = st.selected[static_cast<std::size_t>(row)];
        const bool cur = s.focused && st.cursor == i;
        const bool hov = c.in.hasMouse && s.hovered && rr.Contains(c.in.mouse);
        if (hov && c.in.mouseReleased) st.selected[static_cast<std::size_t>(row)] = !sel, out.changed = true;
        if (sel) ui.FillRect(rr.Inset(0, 0, 0, 1), t.muted);
        else if (cur || hov) ui.FillRect(rr.Inset(0, 0, 0, 1), Alpha(t.muted, 0.5f));
        const Rect box = checkbox({colR[0].x, rr.y, 40, rowH}, sel, false);
        if (s.focusVisible && cur) FocusRing(ui, box, 4);
        const auto& cells = rows[static_cast<std::size_t>(row)];
        for (std::size_t k = 0; k < cols.size() && k < cells.size(); ++k) {
            const Rect cell{colR[k + 1].x, rr.y, colR[k + 1].w, rowH};
            const float x = cols[k].sortable && cols[k].align == Align::Left ? cell.x + 16 : TableCellX(cell, cols[k].align);
            Text(ui, {x, cell.y + 14}, cells[k],
                 {cols[k].numeric ? text::sm.Medium() : text::sm, t.foreground, cols[k].align, cell.w - 24});
        }
        if (i + 1 < onPage) ui.FillRect({rr.x, rr.Bottom() - 1, rr.w, 1}, t.border);
    }
    // Footer.
    const float fy = tr.Bottom() + 16;
    const std::string info = std::to_string(nSel) + " of " + std::to_string(rows.size()) + " row(s) selected.";
    ui.DrawText(info, r.x, fy + 6, text::sm, t.mutedForeground);
    ButtonProps nb{ButtonVariant::Outline, ButtonSize::Sm, "Next"}, pb{ButtonVariant::Outline, ButtonSize::Sm, "Previous"};
    nb.disabled = st.page >= pages - 1;
    pb.disabled = st.page <= 0;
    const float nw = ButtonWidth(ui, nb), pw = ButtonWidth(ui, pb);
    if (Button(c, Rect{r.Right() - nw, fy, nw, 32}, nb, "next") && st.page < pages - 1) ++st.page, out.changed = true;
    if (Button(c, Rect{r.Right() - nw - 8 - pw, fy, pw, 32}, pb, "prev") && st.page > 0) --st.page, out.changed = true;
    c.PopID();
    return out;
}

// ---- Charts ----------------------------------------------------------------------------------------------------------
struct ChartSeries {
    std::string_view name;
    std::span<const float> values;
    Color color = 0;            // 0: theme.chart[i]
};
struct ChartProps {
    std::span<const ChartSeries> series;
    std::span<const std::string_view> labels;   // x axis (one per value)
    float yMax = 0;             // 0: the data's maximum, rounded up
    bool grid = true;           // CartesianGrid vertical={false}
    bool legend = false;        // ChartLegend under the plot
    int highlight = -1;         // the x index with the tooltip (-1: none)
    bool stacked = false;       // Area: stack the series
    bool dots = false;          // Line: a dot on each point
    float barRadius = 4;
};
namespace detail {
inline float NiceMax(float v) {
    if (v <= 0) return 1;
    const float p = std::pow(10.0f, std::floor(std::log10(v)));
    for (float m : {1.0f, 2.0f, 2.5f, 5.0f, 10.0f})
        if (v <= m * p) return m * p;
    return 10 * p;
}
inline Color SeriesColor(const Ui& ui, const ChartSeries& s, std::size_t i) { return s.color ? s.color : ui.theme.chart[i % 5]; }
struct Plot {
    Rect area;
    float yMax;
    int n;
};
inline Plot ChartFrame(Ui& ui, Rect r, const ChartProps& p, bool bars) {
    const Theme& t = ui.theme;
    int n = 0;
    float mx = 0;
    for (const auto& s : p.series) {
        n = std::max(n, static_cast<int>(s.values.size()));
        for (float v : s.values) mx = std::max(mx, v);
    }
    if (p.stacked) {
        mx = 0;
        for (int i = 0; i < n; ++i) {
            float sum = 0;
            for (const auto& s : p.series)
                if (i < static_cast<int>(s.values.size())) sum += s.values[static_cast<std::size_t>(i)];
            mx = std::max(mx, sum);
        }
    }
    const float yMax = p.yMax > 0 ? p.yMax : NiceMax(mx * 1.05f);
    Rect area = r;
    area.CutBottom(p.legend ? 56.0f : 28.0f);
    if (p.grid)
        for (int k = 0; k <= 4; ++k) {
            const float y = std::round(area.Bottom() - area.h * static_cast<float>(k) / 4);
            ui.FillRect({area.x, y, area.w, 1}, Alpha(t.border, k == 0 ? 1.0f : 0.7f));
        }
    // X labels (tickLine={false} axisLine={false} tickMargin={10}): every one that fits.
    const float slot = n > 0 ? area.w / static_cast<float>(bars ? n : std::max(1, n - 1)) : area.w;
    int every = 1;
    float widest = 0;
    for (const auto& l : p.labels) widest = std::max(widest, ui.TextWidth(l, text::xs));
    while (static_cast<float>(every) * slot < widest + 12 && every < n) ++every;
    for (int i = 0; i < static_cast<int>(p.labels.size()) && i < n; i += every) {
        const float x = bars ? area.x + slot * (static_cast<float>(i) + 0.5f) : area.x + slot * static_cast<float>(i);
        const Align a = !bars && i == 0 ? Align::Left : !bars && i == n - 1 ? Align::Right : Align::Center;
        ui.DrawText(p.labels[static_cast<std::size_t>(i)], x, area.Bottom() + 8, text::xs, t.mutedForeground, a);
    }
    if (p.legend) {
        float w = 0;
        for (const auto& s : p.series) w += 10 + 6 + ui.TextWidth(s.name, text::xs) + 16;
        float x = std::round(r.CenterX() - (w - 16) / 2);
        for (std::size_t i = 0; i < p.series.size(); ++i) {
            ui.RoundedRect({x, area.Bottom() + 40, 10, 10}, 2, SeriesColor(ui, p.series[i], i));
            ui.DrawText(p.series[i].name, x + 16, area.Bottom() + 37, text::xs, t.foreground);
            x += 16 + ui.TextWidth(p.series[i].name, text::xs) + 16;
        }
    }
    return {area, yMax, n};
}
// A monotone cubic through the points (recharts' type="monotone"), sampled at x.
inline float MonotoneAt(std::span<const Vec2> pts, float x) {
    const int n = static_cast<int>(pts.size());
    if (n == 0) return 0;
    if (n == 1 || x <= pts[0].x) return pts[0].y;
    if (x >= pts[static_cast<std::size_t>(n - 1)].x) return pts[static_cast<std::size_t>(n - 1)].y;
    int i = 0;
    while (i < n - 2 && x > pts[static_cast<std::size_t>(i + 1)].x) ++i;
    auto P = [&](int k) { return pts[static_cast<std::size_t>(std::clamp(k, 0, n - 1))]; };
    auto slope = [&](int k) {
        const Vec2 a = P(k), b = P(k + 1);
        return b.x != a.x ? (b.y - a.y) / (b.x - a.x) : 0.0f;
    };
    auto tangent = [&](int k) {
        if (k == 0) return slope(0);
        if (k == n - 1) return slope(n - 2);
        const float s0 = slope(k - 1), s1 = slope(k);
        if (s0 * s1 <= 0) return 0.0f;
        return 2 / (1 / s0 + 1 / s1);
    };
    const Vec2 a = P(i), b = P(i + 1);
    const float h = b.x - a.x, tt = (x - a.x) / h;
    const float h00 = 2 * tt * tt * tt - 3 * tt * tt + 1, h10 = tt * tt * tt - 2 * tt * tt + tt;
    const float h01 = -2 * tt * tt * tt + 3 * tt * tt, h11 = tt * tt * tt - tt * tt;
    return h00 * a.y + h10 * h * tangent(i) + h01 * b.y + h11 * h * tangent(i + 1);
}
inline void Tooltip(Ui& ui, Rect area, float x, std::string_view label, std::span<const ChartSeries> series, int i) {
    const Theme& t = ui.theme;
    float w = ui.TextWidth(label, text::xs.Medium());
    for (const auto& s : series) {
        const std::string v = i < static_cast<int>(s.values.size()) ? std::to_string(static_cast<int>(std::round(s.values[static_cast<std::size_t>(i)]))) : "";
        w = std::max(w, 10 + 8 + ui.TextWidth(s.name, text::xs) + 24 + ui.TextWidth(v, text::xs.Medium()));
    }
    w = std::max(128.0f, std::round(w + 20));
    const float h = 12 + 16 + 4 + 18 * static_cast<float>(series.size());
    Rect r{x + 12, area.y + 8, w, h};
    if (r.Right() > area.Right()) r.x = x - 12 - w;
    ui.Shadow(r, 6, 24, t.dark ? 0.5f : 0.15f);
    ui.RoundedRect(r, t.RadiusLg(), t.background);
    ui.RoundedBorder(r, t.RadiusLg(), Alpha(t.border, 1));
    ui.DrawText(label, r.x + 10, r.y + 6, text::xs.Medium(), t.foreground);
    float y = r.y + 26;
    for (std::size_t k = 0; k < series.size(); ++k) {
        const auto& s = series[k];
        ui.RoundedRect({r.x + 10, y + 4, 10, 10}, 2, SeriesColor(ui, s, k));
        ui.DrawText(s.name, r.x + 28, y, text::xs, t.mutedForeground);
        if (i < static_cast<int>(s.values.size()))
            ui.DrawText(std::to_string(static_cast<int>(std::round(s.values[static_cast<std::size_t>(i)]))), r.Right() - 10, y,
                        text::xs.Medium(), t.foreground, Align::Right);
        y += 18;
    }
}
}  // namespace detail

// Bars per x, the series side by side (gap 4), rounded tops (radius 4).
inline Rect BarChart(Ui& ui, Rect r, const ChartProps& p) {
    const auto pl = detail::ChartFrame(ui, r, p, true);
    if (pl.n == 0) return r;
    const float slot = pl.area.w / static_cast<float>(pl.n);
    const float groupW = slot * 0.8f, ns = static_cast<float>(p.series.size());
    const float barW = std::max(2.0f, std::floor((groupW - 4 * (ns - 1)) / ns));
    if (p.highlight >= 0 && p.highlight < pl.n)
        ui.FillRect({pl.area.x + slot * static_cast<float>(p.highlight), pl.area.y, slot, pl.area.h}, Alpha(ui.theme.muted, 0.6f));
    for (int i = 0; i < pl.n; ++i) {
        float x = std::round(pl.area.x + slot * static_cast<float>(i) + (slot - (barW * ns + 4 * (ns - 1))) / 2);
        for (std::size_t s = 0; s < p.series.size(); ++s) {
            const auto& se = p.series[s];
            if (i < static_cast<int>(se.values.size())) {
                const float h = std::round(pl.area.h * se.values[static_cast<std::size_t>(i)] / pl.yMax);
                if (h > 0)
                    ui.RoundedRect({x, pl.area.Bottom() - h, barW, h}, std::min(p.barRadius, barW / 2),
                                   detail::SeriesColor(ui, se, s), Ui::kTop);
            }
            x += barW + 4;
        }
    }
    if (p.highlight >= 0 && p.highlight < pl.n)
        detail::Tooltip(ui, pl.area, pl.area.x + slot * (static_cast<float>(p.highlight) + 0.5f),
                        p.highlight < static_cast<int>(p.labels.size()) ? p.labels[static_cast<std::size_t>(p.highlight)] : "",
                        p.series, p.highlight);
    return r;
}

namespace detail {
inline void LineOrArea(Ui& ui, Rect r, const ChartProps& p, bool area) {
    const auto pl = ChartFrame(ui, r, p, false);
    if (pl.n == 0) return;
    const float dx = pl.n > 1 ? pl.area.w / static_cast<float>(pl.n - 1) : 0;
    std::vector<float> base(static_cast<std::size_t>(pl.area.w) + 2, pl.area.Bottom());
    if (p.highlight >= 0 && p.highlight < pl.n) {
        const float x = std::round(pl.area.x + dx * static_cast<float>(p.highlight));
        ui.FillRect({x, pl.area.y, 1, pl.area.h}, ui.theme.border);
    }
    // Stacked areas draw bottom series first; plain ones draw the first series last (on top), like recharts.
    const int ns = static_cast<int>(p.series.size());
    for (int s = 0; s < ns; ++s) {
        const int si = p.stacked ? s : ns - 1 - s;
        const auto& se = p.series[static_cast<std::size_t>(si)];
        const Color col = SeriesColor(ui, se, static_cast<std::size_t>(si));
        std::vector<Vec2> pts;
        for (int i = 0; i < static_cast<int>(se.values.size()); ++i)
            pts.push_back({pl.area.x + dx * static_cast<float>(i), pl.area.h * se.values[static_cast<std::size_t>(i)] / pl.yMax});
        std::vector<float> top(base.size());
        for (std::size_t k = 0; k < base.size(); ++k) {
            const float x = pl.area.x + static_cast<float>(k);
            const float v = MonotoneAt(pts, x);
            top[k] = p.stacked ? base[k] - v : pl.area.Bottom() - v;
        }
        if (area) {
            // Fill: 2 px columns, a vertical gradient from 0.8 (top) to 0.1 (bottom) in four bands.
            for (std::size_t k = 0; k + 1 < top.size(); k += 2) {
                const float x = pl.area.x + static_cast<float>(k);
                const float y0 = top[k], y1 = p.stacked ? base[k] : pl.area.Bottom();
                if (y1 - y0 < 1) continue;
                for (int b = 0; b < 4; ++b) {
                    const float a0 = y0 + (y1 - y0) * static_cast<float>(b) / 4, a1 = y0 + (y1 - y0) * static_cast<float>(b + 1) / 4;
                    const float alpha = (p.stacked ? 0.4f : 0.8f - 0.7f * (static_cast<float>(b) + 0.5f) / 4) * (p.stacked ? 1.0f : 0.5f);
                    ui.backend().Rect(x / Ui::kRefW, a0 / Ui::kRefH, 2 / Ui::kRefW, (a1 - a0) / Ui::kRefH, ui.Fade(Alpha(col, alpha)));
                }
            }
        }
        // The stroke (2 px): discs every pixel along the curve.
        for (std::size_t k = 0; k + 1 < top.size(); ++k) {
            const float x = pl.area.x + static_cast<float>(k);
            const float y0 = top[k], y1 = top[k + 1];
            const int steps = std::max(1, static_cast<int>(std::ceil(std::fabs(y1 - y0))));
            for (int q = 0; q < steps; ++q) {
                const float f = static_cast<float>(q) / static_cast<float>(steps);
                ui.Disc({x + f, y0 + (y1 - y0) * f}, 2.5f, col);
            }
        }
        if (p.dots || (p.highlight >= 0 && p.highlight < static_cast<int>(pts.size())))
            for (int i = 0; i < static_cast<int>(pts.size()); ++i) {
                if (!p.dots && i != p.highlight) continue;
                const auto k = static_cast<std::size_t>(std::clamp(pts[static_cast<std::size_t>(i)].x - pl.area.x, 0.0f, static_cast<float>(top.size() - 1)));
                const Vec2 c{pts[static_cast<std::size_t>(i)].x, top[k]};
                ui.Disc(c, i == p.highlight ? 10.0f : 8.0f, col);
                ui.Disc(c, i == p.highlight ? 6.0f : 4.0f, ui.theme.background);
            }
        if (p.stacked) base = top;
    }
    if (p.highlight >= 0 && p.highlight < pl.n)
        Tooltip(ui, pl.area, pl.area.x + dx * static_cast<float>(p.highlight),
                p.highlight < static_cast<int>(p.labels.size()) ? p.labels[static_cast<std::size_t>(p.highlight)] : "",
                p.series, p.highlight);
}
}  // namespace detail
// A monotone line per series, 2 px.
inline Rect LineChart(Ui& ui, Rect r, const ChartProps& p) {
    detail::LineOrArea(ui, r, p, false);
    return r;
}
// Filled areas under monotone lines (gradient fill; stacked: fill-opacity 0.4).
inline Rect AreaChart(Ui& ui, Rect r, const ChartProps& p) {
    detail::LineOrArea(ui, r, p, true);
    return r;
}
enum class ChartKind { Bar, Line, Area };
// A chart that takes focus: Left / Right move the highlighted x (the tooltip), a pointer over it highlights the nearest.
// `highlight` is the caller's (-1 when the chart is not focused or hovered).
inline ItemState Chart(Ctx& c, std::string_view id, Rect r, ChartKind kind, ChartProps p, int& highlight) {
    int n = 0;
    for (const auto& s : p.series) n = std::max(n, static_cast<int>(s.values.size()));
    const ItemState s = c.Item(c.GetID(id), r, kFocusable | kWantsLeftRight);
    if (s.focused) {
        if (highlight < 0) highlight = n - 1;
        if (c.in.left) highlight = std::max(0, highlight - 1), c.in.left = false;
        if (c.in.right) highlight = std::min(n - 1, highlight + 1), c.in.right = false;
    } else if (s.hovered && n > 0) {
        const float k = (c.in.mouse.x - r.x) / r.w;
        highlight = std::clamp(static_cast<int>(kind == ChartKind::Bar ? k * static_cast<float>(n) : std::round(k * static_cast<float>(n - 1))), 0, n - 1);
    } else {
        highlight = -1;
    }
    p.highlight = highlight;
    if (kind == ChartKind::Bar) BarChart(c.ui, r, p);
    else if (kind == ChartKind::Line) LineChart(c.ui, r, p);
    else AreaChart(c.ui, r, p);
    if (s.focusVisible) FocusRing(c.ui, r.Inset(-8), c.ui.theme.RadiusLg());
    return s;
}

}  // namespace shadcn_vi
