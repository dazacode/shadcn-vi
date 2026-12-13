// shadcn-vi popups: Dropdown Menu, Context Menu, Menubar, Navigation Menu, Select, Combobox, Command, Popover, Hover
// Card, Tooltip, Dialog, Alert Dialog, Sheet and Drawer.
//
// Each draws its popup into a deferred layer (Ctx::BeginOverlay) so it lands on top of everything drawn in the frame,
// and the open ones capture the keys and the pointer: focus moves into them and Esc / Circle closes them, then focus
// goes back to the trigger. Open / highlight state is the caller's (MenuState, SelectState, bool& open ...).
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "controls.hpp"

namespace shadcn_vi {

inline constexpr int kZDialog = 50, kZPopover = 100, kZTooltip = 200, kZToast = 300;

enum class Side { Top, Right, Bottom, Left };
// Where a popup of `size` goes next to `anchor` (sideOffset px away, aligned to its start or centre), flipped to the
// other side and nudged to stay on the 1920x1080 screen.
inline Rect PlacePopup(Rect anchor, Vec2 size, Side side = Side::Bottom, bool alignCenter = false, float offset = 4) {
    auto place = [&](Side s) {
        Rect r{0, 0, size.x, size.y};
        if (s == Side::Bottom || s == Side::Top) {
            r.x = alignCenter ? anchor.CenterX() - size.x / 2 : anchor.x;
            r.y = s == Side::Bottom ? anchor.Bottom() + offset : anchor.y - offset - size.y;
        } else {
            r.y = alignCenter ? anchor.CenterY() - size.y / 2 : anchor.y;
            r.x = s == Side::Right ? anchor.Right() + offset : anchor.x - offset - size.x;
        }
        return r;
    };
    Rect r = place(side);
    const Side flip = side == Side::Bottom ? Side::Top : side == Side::Top ? Side::Bottom : side == Side::Left ? Side::Right : Side::Left;
    if (r.y < 0 || r.Bottom() > Ui::kRefH || r.x < 0 || r.Right() > Ui::kRefW) {
        const Rect f = place(flip);
        if (f.y >= 0 && f.Bottom() <= Ui::kRefH && f.x >= 0 && f.Right() <= Ui::kRefW) r = f;
    }
    r.x = std::round(std::clamp(r.x, 8.0f, Ui::kRefW - 8 - r.w));
    r.y = std::round(std::clamp(r.y, 8.0f, Ui::kRefH - 8 - r.h));
    return r;
}

// The popover surface: bg-popover, border, rounded-md, shadow-md.
inline void PopoverSurface(Ui& ui, Rect r, float radius = -1) {
    const Theme& t = ui.theme;
    const float rad = radius < 0 ? t.RadiusMd() : radius;
    ui.Shadow(r, 4, 16, t.dark ? 0.45f : 0.12f);
    ui.RoundedRect(r, rad, t.popover);
    ui.RoundedBorder(r, rad, t.border);
}

// ---- menus -----------------------------------------------------------------------------------------------------------
enum class MenuItemKind { Item, Checkbox, Radio, Option, Label, Separator };
struct MenuItem {
    std::string_view label;
    std::string_view icon;              // Lucide name, before the label
    std::string_view shortcut;          // DropdownMenuShortcut (ml-auto text-xs tracking-widest muted)
    MenuItemKind kind = MenuItemKind::Item;
    bool checked = false;               // Checkbox / Radio / Option
    bool disabled = false;
    bool destructive = false;           // variant="destructive"
};
struct MenuState {
    bool open = false;
    int highlight = -1;
    Vec2 at{};                          // where a context menu opened
};
inline bool Selectable(const MenuItem& m) {
    return m.kind != MenuItemKind::Label && m.kind != MenuItemKind::Separator && !m.disabled;
}
inline float MenuItemHeight(const MenuItem& m) { return m.kind == MenuItemKind::Separator ? 9.0f : 32.0f; }
inline Vec2 MenuSize(Ui& ui, std::span<const MenuItem> items, float minW = 128) {
    float w = minW, h = 8;
    for (const auto& m : items) {
        float iw = 16 + ui.TextWidth(m.label, m.kind == MenuItemKind::Label ? text::sm.Medium() : text::sm);
        if (!m.icon.empty() || m.kind == MenuItemKind::Checkbox || m.kind == MenuItemKind::Radio) iw += 24;
        if (m.kind == MenuItemKind::Option) iw += 24;
        if (!m.shortcut.empty()) iw += 24 + ui.TextWidth(m.shortcut, text::xs);
        w = std::max(w, iw + 8);
        h += MenuItemHeight(m);
    }
    return {std::round(w), h};
}
// The menu's panel at r (p-1; items h-8 px-2 rounded-sm, the highlighted one bg-accent). One focusable item takes Up /
// Down (skipping labels, separators and disabled items); Enter or a click activates. Returns the index activated, or -1.
inline int MenuPanel(Ctx& c, std::string_view id, Rect r, std::span<const MenuItem> items, int& highlight) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const int n = static_cast<int>(items.size());
    const ItemState s = c.Item(c.GetID(id), r, kFocusable | kWantsUpDown | kWantsPage | kDefaultFocus);
    auto step = [&](int from, int dir) {
        for (int k = 1; k <= n; ++k) {
            const int i = ((from + dir * k) % n + n) % n;
            if (Selectable(items[static_cast<std::size_t>(i)])) return i;
        }
        return from;
    };
    if (highlight < 0 || highlight >= n || !Selectable(items[static_cast<std::size_t>(highlight)]))
        highlight = (s.focused && (c.in.up || c.in.down)) ? -1 : highlight;
    if (s.focused) {
        if (c.in.down) highlight = step(highlight < 0 ? -1 : highlight, +1), c.in.down = false;
        if (c.in.up) highlight = step(highlight < 0 ? n : highlight, -1), c.in.up = false;
        if (c.in.home) highlight = step(-1, +1), c.in.home = false;
        if (c.in.end) highlight = step(n, -1), c.in.end = false;
    }
    PopoverSurface(ui, r);
    float y = r.y + 4;
    int hit = -1;
    for (int i = 0; i < n; ++i) {
        const MenuItem& m = items[static_cast<std::size_t>(i)];
        const float h = MenuItemHeight(m);
        const Rect row{r.x + 4, y, r.w - 8, h};
        y += h;
        if (m.kind == MenuItemKind::Separator) {
            ui.FillRect({r.x + 1, row.y + 4, r.w - 2, 1}, t.border);
            continue;
        }
        if (m.kind == MenuItemKind::Label) {
            ui.DrawText(m.label, row.x + 8, row.y + 6, text::sm.Medium(), t.foreground);
            continue;
        }
        if (c.in.hasMouse && row.Contains(c.in.mouse) && Selectable(m)) {
            highlight = i;
            if (c.in.mouseReleased) hit = i;
        }
        ScopedOpacity fade(ui, m.disabled ? 0.5f : 1.0f);
        const bool hl = highlight == i;
        Color fg = m.destructive ? t.destructive : hl ? t.accentForeground : t.popoverForeground;
        if (hl) ui.RoundedRect(row, t.RadiusSm(), m.destructive ? Alpha(t.destructive, t.dark ? 0.2f : 0.1f) : t.accent);
        float x = row.x + 8;
        if (m.kind == MenuItemKind::Checkbox || m.kind == MenuItemKind::Radio) {
            if (m.checked) {
                if (m.kind == MenuItemKind::Checkbox) ui.Icon("check", {x, row.y, 16, h}, 16, fg);
                else ui.Disc({x + 8, row.CenterY()}, 8, fg);
            }
            x += 24;
        }
        if (!m.icon.empty()) {
            ui.Icon(m.icon, {x, row.y, 16, h}, 16, m.destructive ? fg : t.mutedForeground);
            x += 24;
        }
        ui.DrawText(m.label, x, row.y + 6, text::sm, fg);
        if (!m.shortcut.empty()) ui.DrawText(m.shortcut, row.Right() - 8, row.y + 8, text::xs, t.mutedForeground, Align::Right);
        if (m.kind == MenuItemKind::Option && m.checked) ui.Icon("check", {row.Right() - 24, row.y, 16, h}, 16, fg);
    }
    if (s.activated && highlight >= 0 && highlight < n && Selectable(items[static_cast<std::size_t>(highlight)])) hit = highlight;
    return hit;
}

namespace detail {
inline Id ScopeOf(Ctx& c, std::string_view id) { return c.GetID(id) ^ 0x51ED270Bu; }
// Opens / closes a menu-like popup and draws its panel. Returns the item activated.
inline int MenuPopup(Ctx& c, std::string_view id, Rect panel, std::span<const MenuItem> items, MenuState& st,
                     Rect trigger) {
    const Id scope = ScopeOf(c, id);
    c.BeginOverlay(scope, kZPopover, true, panel);
    c.PushID(id);
    const int hit = MenuPanel(c, "menu", panel, items, st.highlight);
    c.PopID();
    c.EndOverlay();
    if (hit >= 0 || c.Dismissed(scope) || (c.ClickedOutside(panel) && !(c.in.hasMouse && trigger.Contains(c.in.mouse))))
        st.open = false, st.highlight = -1;
    return hit;
}
}  // namespace detail

// ---- Dropdown Menu ---------------------------------------------------------------------------------------------------
// A trigger button that opens a menu under it (align start, 4 px). Returns the index activated, or -1.
inline int DropdownMenu(Ctx& c, std::string_view id, Rect trigger, const ButtonProps& button, MenuState& st,
                        std::span<const MenuItem> items, float minWidth = 128) {
    c.PushID(id);
    ButtonProps b = button;
    b.focused = b.focused || st.open;
    const bool clicked = Button(c, trigger, b, "trigger");
    c.PopID();
    if (clicked) st.open = !st.open, st.highlight = -1;
    if (!st.open) return -1;
    const Rect panel = PlacePopup(trigger, MenuSize(c.ui, items, std::max(minWidth, 128.0f)));
    return detail::MenuPopup(c, id, panel, items, st, trigger);
}

// ---- Context Menu ----------------------------------------------------------------------------------------------------
// An area (dashed, with a hint) that opens a menu with the context-menu key or a right click (at the pointer, else at the
// area's centre). Returns the index activated, or -1.
inline int ContextMenu(Ctx& c, std::string_view id, Rect area, std::string_view hint, MenuState& st,
                       std::span<const MenuItem> items) {
    Ui& ui = c.ui;
    c.PushID(id);
    const ItemState s = c.Item(c.GetID("area"), area);
    c.PopID();
    DashedBorder(ui, area, ui.theme.RadiusMd(), ui.theme.border);
    ui.DrawText(hint, area.CenterX(), std::round(area.CenterY() - 10), text::sm, ui.theme.foreground, Align::Center);
    if (s.focusVisible) FocusRing(ui, area, ui.theme.RadiusMd());
    if ((s.focused && (c.in.menu || s.activated)) || (s.hovered && c.in.mouseRightPressed)) {
        st.open = true;
        st.highlight = -1;
        st.at = s.hovered ? c.in.mouse : Vec2{area.CenterX(), area.CenterY()};
    }
    if (!st.open) return -1;
    const Vec2 size = MenuSize(ui, items, 208);
    const Rect panel = PlacePopup({st.at.x, st.at.y, 0, 0}, size, Side::Bottom, false, 2);
    return detail::MenuPopup(c, id, panel, items, st, {});
}

// ---- Menubar ---------------------------------------------------------------------------------------------------------
struct MenubarMenu {
    std::string_view title;
    std::span<const MenuItem> items;
};
struct MenubarState {
    int open = -1;
    int highlight = -1;
};
struct MenubarHit {
    int menu = -1, item = -1;
};
// h-9 rounded-md border bg-background p-1 shadow-xs; triggers px-2 py-1 text-sm font-medium rounded-sm (bg-accent while
// open). While a menu is open Left / Right move to the next menu.
inline MenubarHit Menubar(Ctx& c, std::string_view id, Vec2 pos, std::span<const MenubarMenu> menus, MenubarState& st) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    MenubarHit out;
    const int n = static_cast<int>(menus.size());
    std::vector<Rect> trig;
    float w = 4;
    for (const auto& m : menus) {
        const float tw = ui.TextWidth(m.title, text::sm.Medium()) + 16;
        trig.push_back({pos.x + w, pos.y + 4, tw, 28});
        w += tw + 4;
    }
    const Rect bar{pos.x, pos.y, w, 36};
    ui.Shadow(bar, 1, 4, 0.08f);
    ui.RoundedRect(bar, t.RadiusMd(), t.background);
    ui.RoundedBorder(bar, t.RadiusMd(), t.border);
    c.PushID(id);
    for (int i = 0; i < n; ++i) {
        c.PushID(i);
        const ItemState s = c.Item(c.GetID("trigger"), trig[static_cast<std::size_t>(i)]);
        c.PopID();
        if (s.activated) st.open = st.open == i ? -1 : i, st.highlight = -1;
        if (s.hovered && st.open >= 0 && st.open != i) st.open = i, st.highlight = -1;
        const bool on = st.open == i;
        if (on || s.Highlight()) ui.RoundedRect(trig[static_cast<std::size_t>(i)], t.RadiusSm(), t.accent);
        ui.DrawText(menus[static_cast<std::size_t>(i)].title, trig[static_cast<std::size_t>(i)].x + 8, pos.y + 8,
                    text::sm.Medium(), on || s.Highlight() ? t.accentForeground : t.foreground);
        if (s.focusVisible) FocusRing(ui, trig[static_cast<std::size_t>(i)], t.RadiusSm());
    }
    c.PopID();
    if (st.open >= 0 && st.open < n) {
        const Id scope = detail::ScopeOf(c, id);
        if (c.Capture() == scope && (c.in.left || c.in.right)) {
            st.open = ((st.open + (c.in.right ? 1 : -1)) % n + n) % n;
            st.highlight = -1;
            c.in.left = c.in.right = false;
        }
        const auto& m = menus[static_cast<std::size_t>(st.open)];
        const Rect panel = PlacePopup(trig[static_cast<std::size_t>(st.open)], MenuSize(ui, m.items, 192), Side::Bottom, false, 8);
        c.BeginOverlay(scope, kZPopover, true, panel);
        c.PushID(id);
        c.PushID(st.open);
        const int hit = MenuPanel(c, "menu", panel, m.items, st.highlight);
        c.PopID();
        c.PopID();
        c.EndOverlay();
        if (hit >= 0) out = {st.open, hit};
        if (hit >= 0 || c.Dismissed(scope) || (c.ClickedOutside(panel) && !(c.in.hasMouse && bar.Contains(c.in.mouse))))
            st.open = -1, st.highlight = -1;
    }
    return out;
}

// ---- Navigation Menu -------------------------------------------------------------------------------------------------
struct NavLink {
    std::string_view title, description;
};
struct NavMenuItem {
    std::string_view title;
    std::span<const NavLink> links;     // empty: a plain link
    float width = 500;                  // the content panel's width
    int columns = 2;
};
struct NavMenuState {
    int open = -1;
};
// Triggers (h-9 px-4 rounded-md text-sm font-medium, chevron-down size-3 turning up when open) and, for the open one, a
// panel under it with its links in a grid (p-3 rounded-md: title font-medium, description muted, two lines). Each
// link takes focus; the d-pad moves around the grid. Returns {item, link} activated (link -1: a plain link).
inline MenubarHit NavigationMenu(Ctx& c, std::string_view id, Vec2 pos, std::span<const NavMenuItem> items, NavMenuState& st) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    MenubarHit out;
    float x = pos.x;
    std::vector<Rect> trig;
    c.PushID(id);
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& it = items[static_cast<std::size_t>(i)];
        const bool sub = !it.links.empty();
        const float w = ui.TextWidth(it.title, text::sm.Medium()) + 32 + (sub ? 16 : 0);
        const Rect r{x, pos.y, w, 36};
        trig.push_back(r);
        c.PushID(i);
        const ItemState s = c.Item(c.GetID("trigger"), r);
        c.PopID();
        if (s.activated) {
            if (sub) st.open = st.open == i ? -1 : i;
            else out = {i, -1};
        }
        const bool on = st.open == i;
        if (on || s.Highlight()) ui.RoundedRect(r, t.RadiusMd(), on ? Alpha(t.accent, 0.5f) : t.accent);
        ui.DrawText(it.title, r.x + 16, r.y + 8, text::sm.Medium(), t.foreground);
        if (sub) ui.Icon(on ? "chevron-up" : "chevron-down", {r.Right() - 28, r.y + 1, 12, 36}, 12, t.foreground);
        if (s.focusVisible) FocusRing(ui, r, t.RadiusMd());
        x += w + 4;
    }
    if (st.open >= 0 && st.open < static_cast<int>(items.size())) {
        const auto& it = items[static_cast<std::size_t>(st.open)];
        const int cols = std::max(1, it.columns);
        const int rows = (static_cast<int>(it.links.size()) + cols - 1) / cols;
        const float cellW = (it.width - 8 - static_cast<float>(cols - 1) * 8) / static_cast<float>(cols), cellH = 72;
        const Vec2 size{it.width, 8 + static_cast<float>(rows) * cellH + static_cast<float>(rows - 1) * 8 + 8};
        const Rect panel = PlacePopup({pos.x, pos.y, 0, 36}, size, Side::Bottom, false, 6);
        const Id scope = detail::ScopeOf(c, id);
        c.BeginOverlay(scope, kZPopover, true, panel);
        PopoverSurface(ui, panel);
        c.PushID(st.open);
        for (int k = 0; k < static_cast<int>(it.links.size()); ++k) {
            const auto& l = it.links[static_cast<std::size_t>(k)];
            const Rect cell{panel.x + 4 + static_cast<float>(k % cols) * (cellW + 8),
                            panel.y + 4 + static_cast<float>(k / cols) * (cellH + 8), cellW, cellH};
            c.PushID(k);
            const ItemState s = c.Item(c.GetID("link"), cell);
            c.PopID();
            if (s.activated) out = {st.open, k};
            if (s.Highlight()) ui.RoundedRect(cell, t.RadiusMd(), t.accent);
            Text(ui, {cell.x + 12, cell.y + 12}, l.title, {text::sm.Medium(), t.foreground, Align::Left, cell.w - 24});
            Paragraph(ui, {cell.x + 12, cell.y + 34, cell.w - 24, 0}, l.description, text::sm.Leading(18), t.mutedForeground, 2);
            if (s.focusVisible) FocusRing(ui, cell, t.RadiusMd());
        }
        c.PopID();
        c.EndOverlay();
        if (out.item >= 0 || c.Dismissed(scope) || c.ClickedOutside(panel)) {
            bool onTrigger = false;
            for (const Rect& r : trig) onTrigger = onTrigger || (c.in.hasMouse && r.Contains(c.in.mouse));
            if (out.item >= 0 || c.Dismissed(scope) || !onTrigger) st.open = -1;
        }
    }
    c.PopID();
    return out;
}

// ---- Select ----------------------------------------------------------------------------------------------------------
struct SelectState {
    bool open = false;
    int highlight = -1;
};
// SelectTrigger: like an Input (h-9 rounded-md border-input px-3 text-sm, dark bg-input/30) with the value (or a muted
// placeholder) and a chevron-down at 50 %. SelectContent: a list as wide as the trigger, the selected option checked on
// the right. Returns true when the selection changed.
inline bool Select(Ctx& c, std::string_view id, Rect trigger, std::span<const std::string_view> options, int& selected,
                   SelectState& st, std::string_view placeholder = "Select...") {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    c.PushID(id);
    const ItemState s = c.Item(c.GetID("trigger"), trigger);
    c.PopID();
    if (s.activated) st.open = !st.open, st.highlight = selected;
    ItemState frame = s;
    frame.focused = s.focusVisible || st.open;
    detail::FieldFrame(c, trigger, frame, false);
    if (s.hovered && t.dark) ui.RoundedRect(trigger, t.RadiusMd(), Alpha(t.input, 0.2f));
    const bool has = selected >= 0 && selected < static_cast<int>(options.size());
    Text(ui, {trigger.x + 12, std::round(trigger.CenterY() - 10)}, has ? options[static_cast<std::size_t>(selected)] : placeholder,
         {text::sm, has ? t.foreground : t.mutedForeground, Align::Left, trigger.w - 48});
    ui.Icon("chevron-down", {trigger.Right() - 28, trigger.y, 16, trigger.h}, 16, Alpha(t.mutedForeground, 0.8f));
    if (!st.open) return false;
    std::vector<MenuItem> items;
    for (int i = 0; i < static_cast<int>(options.size()); ++i)
        items.push_back({options[static_cast<std::size_t>(i)], {}, {}, MenuItemKind::Option, i == selected});
    Vec2 size = MenuSize(ui, items, trigger.w);
    size.x = std::max(size.x, trigger.w);
    const Rect panel = PlacePopup(trigger, size);
    MenuState ms{st.open, st.highlight, {}};
    const int hit = detail::MenuPopup(c, id, panel, items, ms, trigger);
    st.open = ms.open;
    st.highlight = ms.highlight;
    if (hit >= 0 && hit != selected) {
        selected = hit;
        return true;
    }
    return false;
}

// ---- Command ---------------------------------------------------------------------------------------------------------
// How well `query` matches `label` (cmdk's idea, simplified): 0 when the query's characters are not all in the label in
// order (case-insensitive); higher for a prefix, word starts and runs of consecutive characters, lower for gaps.
inline float CommandScore(std::string_view label, std::string_view query) {
    if (query.empty()) return 1;
    auto lower = [](char ch) { return static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); };
    // Greedy from one start; the best over every place the first character matches.
    auto from = [&](std::size_t start) {
        float score = 0;
        std::size_t li = start;
        int prev = -2;
        for (std::size_t qi = 0; qi < query.size(); ++qi) {
            const char q = lower(query[qi]);
            bool found = false;
            for (; li < label.size(); ++li) {
                if (lower(label[li]) != q) continue;
                const int at = static_cast<int>(li);
                float sc;
                if (at == 0) sc = 1.0f;
                else if (label[li - 1] == ' ' || label[li - 1] == '-' || label[li - 1] == '_') sc = 0.9f;
                else if (at == prev + 1) sc = 0.8f;
                else sc = 0.2f - 0.01f * static_cast<float>(std::min(10, at - prev - 1));
                score += sc;
                prev = at;
                ++li;
                found = true;
                break;
            }
            if (!found) return 0.0f;
        }
        return std::max(0.001f, score / static_cast<float>(query.size()));
    };
    float best = 0;
    for (std::size_t i = 0; i < label.size(); ++i)
        if (lower(label[i]) == lower(query[0])) best = std::max(best, from(i));
    return best;
}
struct CommandItem {
    std::string_view icon, label, shortcut;
    bool disabled = false;
};
struct CommandGroup {
    std::string_view heading;
    std::span<const CommandItem> items;
};
struct CommandState {
    TextState query;
    int highlight = 0;      // in the filtered list
    int top = 0;            // first row shown
};
struct CommandHit {
    int group = -1, item = -1;
    bool Any() const { return item >= 0; }
};
// The filtered rows: group, item (-1: the group's heading) by group order, items by score.
inline std::vector<std::pair<int, int>> CommandFilter(std::span<const CommandGroup> groups, std::string_view query) {
    std::vector<std::pair<int, int>> rows;
    for (int g = 0; g < static_cast<int>(groups.size()); ++g) {
        std::vector<std::pair<float, int>> hits;
        const auto& items = groups[static_cast<std::size_t>(g)].items;
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            const float s = CommandScore(items[static_cast<std::size_t>(i)].label, query);
            if (s > 0) hits.push_back({s, i});
        }
        if (hits.empty()) continue;
        if (!query.empty())
            std::stable_sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        rows.push_back({g, -1});
        for (const auto& h : hits) rows.push_back({g, h.second});
    }
    return rows;
}
// Command: a search input (border-b, search icon) over a list of groups (headings text-xs font-medium muted; items
// rounded-sm px-2 py-1.5 text-sm, the highlighted one bg-accent). Typing filters; Up / Down move the highlight; Enter
// runs it. Draws in r (bg-popover rounded-md border unless bare). Returns the item run.
inline CommandHit Command(Ctx& c, std::string_view id, Rect r, CommandState& st, std::span<const CommandGroup> groups,
                          std::string_view placeholder = "Type a command or search...",
                          std::string_view empty = "No results found.", bool bare = false) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    CommandHit out;
    if (!bare) {
        ui.RoundedRect(r, t.RadiusMd(), t.popover);
        ui.RoundedBorder(r, t.RadiusMd(), t.border);
    }
    c.PushID(id);
    const Rect inputRow{r.x, r.y, r.w, 44};
    ui.Icon("search", {r.x + 12, r.y, 16, 44}, 16, Alpha(t.foreground, 0.5f));
    InputProps ip;
    ip.placeholder = placeholder;
    ip.bare = true;
    ip.padLeft = 36;
    ip.extraFlags = kWantsUpDown | kDefaultFocus;
    const std::string before = st.query.text;
    const InputResult in = TextInput(c, "search", inputRow, st.query, ip);
    if (st.query.text != before) st.highlight = 0, st.top = 0;
    ui.FillRect({r.x + 1, r.y + 44, r.w - 2, 1}, t.border);
    const auto rows = CommandFilter(groups, st.query.text);
    std::vector<int> selectable;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
        if (rows[static_cast<std::size_t>(i)].second >= 0) selectable.push_back(i);
    const int n = static_cast<int>(selectable.size());
    if (in.focused && n > 0) {
        if (c.in.down) st.highlight = (st.highlight + 1) % n, c.in.down = false;
        if (c.in.up) st.highlight = (st.highlight + n - 1) % n, c.in.up = false;
    }
    st.highlight = n ? std::clamp(st.highlight, 0, n - 1) : 0;
    const Rect list = r.Inset(4, 49, 4, 4);
    if (rows.empty()) {
        ui.DrawText(empty, list.CenterX(), list.y + 20, text::sm, t.foreground, Align::Center);
    } else {
        // Rows: headings 28 px (with an 8 px separator gap before all but the first group), items 32 px.
        auto rowH = [&](int i) {
            const auto [g, it] = rows[static_cast<std::size_t>(i)];
            if (it >= 0) return 32.0f;
            const bool named = !groups[static_cast<std::size_t>(g)].heading.empty();
            return (i == 0 ? 0.0f : 9.0f) + (named ? 28.0f : 0.0f);
        };
        const int hlRow = n ? selectable[static_cast<std::size_t>(st.highlight)] : 0;
        st.top = std::min(st.top, hlRow);
        auto fits = [&](int from, int to) {
            float h = 0;
            for (int i = from; i <= to; ++i) h += rowH(i);
            return h <= list.h;
        };
        while (!fits(st.top, hlRow)) ++st.top;
        if (hlRow > 0 && st.top == hlRow && rows[static_cast<std::size_t>(hlRow - 1)].second < 0 && fits(hlRow - 1, hlRow)) --st.top;
        float y = list.y;
        for (int i = st.top; i < static_cast<int>(rows.size()); ++i) {
            const float h = rowH(i);
            if (y + h > list.Bottom() + 0.5f) break;
            const auto [g, it] = rows[static_cast<std::size_t>(i)];
            const auto& grp = groups[static_cast<std::size_t>(g)];
            if (it < 0) {
                if (i > 0) ui.FillRect({r.x + 1, y + 4, r.w - 2, 1}, t.border);
                ui.DrawText(grp.heading, list.x + 8, y + h - 22, text::xs.Medium(), t.mutedForeground);
            } else {
                const auto& item = grp.items[static_cast<std::size_t>(it)];
                const Rect row{list.x, y, list.w, h};
                const int sel = static_cast<int>(std::find(selectable.begin(), selectable.end(), i) - selectable.begin());
                if (c.in.hasMouse && row.Contains(c.in.mouse)) {
                    st.highlight = sel;
                    if (c.in.mouseReleased) out = {g, it};
                }
                const bool hl = sel == st.highlight;
                ScopedOpacity fade(ui, item.disabled ? 0.5f : 1.0f);
                if (hl) ui.RoundedRect(row, t.RadiusSm(), t.accent);
                const Color fg = hl ? t.accentForeground : t.popoverForeground;
                float x = row.x + 8;
                if (!item.icon.empty()) {
                    ui.Icon(item.icon, {x, row.y, 16, h}, 16, t.mutedForeground);
                    x += 24;
                }
                ui.DrawText(item.label, x, row.y + 6, text::sm, fg);
                if (!item.shortcut.empty())
                    ui.DrawText(item.shortcut, row.Right() - 8, row.y + 8, text::xs, t.mutedForeground, Align::Right);
            }
            y += h;
        }
    }
    if (in.submitted && n > 0) {
        const auto [g, it] = rows[static_cast<std::size_t>(selectable[static_cast<std::size_t>(st.highlight)])];
        if (!groups[static_cast<std::size_t>(g)].items[static_cast<std::size_t>(it)].disabled) out = {g, it};
    }
    c.PopID();
    return out;
}

// ---- Combobox --------------------------------------------------------------------------------------------------------
struct ComboboxState {
    bool open = false;
    CommandState command;
};
// An outline button (the value or placeholder, chevrons-up-down) opening a Command in a popover as wide as the button;
// running an option selects it (again: clears it, as in shadcn's example). Returns true on change.
inline bool Combobox(Ctx& c, std::string_view id, Rect trigger, std::span<const std::string_view> options, int& selected,
                     ComboboxState& st, std::string_view placeholder = "Select...", std::string_view search = "Search...") {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    c.PushID(id);
    ButtonProps b{ButtonVariant::Outline, ButtonSize::Default, " "};
    b.focused = st.open;
    if (Button(c, trigger, b, "trigger")) {
        st.open = !st.open;
        st.command = {};
    }
    const bool has = selected >= 0 && selected < static_cast<int>(options.size());
    Text(ui, {trigger.x + 12, std::round(trigger.CenterY() - 10)}, has ? options[static_cast<std::size_t>(selected)] : placeholder,
         {text::sm.Medium(), has ? t.foreground : t.mutedForeground, Align::Left, trigger.w - 48});
    ui.Icon("chevrons-up-down", {trigger.Right() - 28, trigger.y, 16, trigger.h}, 16, Alpha(t.foreground, 0.5f));
    bool changed = false;
    if (st.open) {
        std::vector<CommandItem> items;
        for (int i = 0; i < static_cast<int>(options.size()); ++i)
            items.push_back({i == selected ? "check" : "", options[static_cast<std::size_t>(i)]});
        const CommandGroup group{{}, items};
        const float h = std::min(300.0f, 49 + 8 + 32 * static_cast<float>(items.size()));
        const Rect panel = PlacePopup(trigger, {std::max(trigger.w, 200.0f), h});
        const Id scope = detail::ScopeOf(c, id);
        c.BeginOverlay(scope, kZPopover, true, panel);
        PopoverSurface(ui, panel);
        const CommandHit hit = Command(c, "command", panel, st.command, std::span<const CommandGroup>(&group, 1), search,
                                       "No option found.", true);
        c.EndOverlay();
        if (hit.Any()) {
            selected = hit.item == selected ? -1 : hit.item;
            changed = true;
        }
        if (hit.Any() || c.Dismissed(scope) || (c.ClickedOutside(panel) && !(c.in.hasMouse && trigger.Contains(c.in.mouse))))
            st.open = false;
    }
    c.PopID();
    return changed;
}

// ---- Popover ---------------------------------------------------------------------------------------------------------
struct PopupFrame {
    bool visible = false;
    Rect panel, body;     // body: the panel inset by its padding
    Id scope = 0;
    float savedOpacity = 1;
};
// A w-72 p-4 popover next to `anchor` while `open` (it takes the keys; Esc closes it). Draw its content in frame.body,
// then call EndPopup(c) when frame.visible.
inline PopupFrame BeginPopover(Ctx& c, std::string_view id, Rect anchor, bool& open, Vec2 size = {288, 160},
                               Side side = Side::Bottom, bool alignCenter = true) {
    PopupFrame f;
    if (!open) return f;
    f.scope = detail::ScopeOf(c, id);
    f.panel = PlacePopup(anchor, size, side, alignCenter);
    f.body = f.panel.Inset(16);
    f.visible = true;
    if (c.Dismissed(f.scope) || (c.ClickedOutside(f.panel) && !(c.in.hasMouse && anchor.Contains(c.in.mouse)))) {
        open = false;
        f.visible = false;
        return f;
    }
    c.BeginOverlay(f.scope, kZPopover, true, f.panel);
    PopoverSurface(c.ui, f.panel);
    return f;
}
inline void EndPopup(Ctx& c) { c.EndOverlay(); }

// ---- Hover Card ------------------------------------------------------------------------------------------------------
// Opens after `anchorId` has been focused or hovered for 400 ms (w-64 p-4, centred under it); it does not take the
// keys. Draw in frame.body, then EndPopup(c) when visible.
inline PopupFrame BeginHoverCard(Ctx& c, Id anchorId, Rect anchor, bool anchorActive, Vec2 size = {256, 140},
                                 float delayMs = 400) {
    PopupFrame f;
    const float held = c.HoverTime(anchorId ^ 0x0C0FFEEu, anchorActive);
    const float k = c.Animate(anchorId ^ 0xCA5Du, held >= delayMs ? 1.0f : 0.0f, 120);
    if (k <= 0) return f;
    f.scope = anchorId ^ 0xCA5Du;
    f.panel = PlacePopup(anchor, size, Side::Bottom, true, 4 + 4 * (1 - k));
    f.body = f.panel.Inset(16);
    f.visible = true;
    c.BeginOverlay(f.scope, kZPopover, false, f.panel);
    f.savedOpacity = c.ui.opacity;
    c.ui.opacity *= k;
    PopoverSurface(c.ui, f.panel);
    return f;
}
inline void EndHoverCard(Ctx& c, const PopupFrame& f) {
    c.ui.opacity = f.savedOpacity;
    c.EndOverlay();
}

// ---- Tooltip ---------------------------------------------------------------------------------------------------------
// After `anchorId` has been focused or hovered for `delayMs`: bg-foreground text-background rounded-md px-3 py-1.5
// text-xs with an arrow, on `side` of the anchor.
inline void Tooltip(Ctx& c, Id anchorId, Rect anchor, bool anchorActive, std::string_view text_, Side side = Side::Top,
                    float delayMs = 300) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const float held = c.HoverTime(anchorId ^ 0x7001u, anchorActive);
    const float k = c.Animate(anchorId ^ 0x7002u, held >= delayMs ? 1.0f : 0.0f, 100);
    if (k <= 0) return;
    const Vec2 size{std::round(ui.TextWidth(text_, text::xs) + 24), 28};
    const Rect r = PlacePopup(anchor, size, side, true, 8);
    c.BeginOverlay(anchorId ^ 0x7003u, kZTooltip, false);
    {
        ScopedOpacity fade(ui, k);
        ui.RoundedRect(r, t.RadiusMd(), t.foreground);
        ui.DrawText(text_, r.CenterX(), r.y + 6, text::xs, t.background, Align::Center);
        // The arrow: a 10 px wide triangle of 1 px rows pointing at the anchor.
        const bool below = r.y > anchor.CenterY(), right = r.x > anchor.CenterX() && side == Side::Right;
        if (side == Side::Top || side == Side::Bottom) {
            for (int i = 0; i < 5; ++i) {
                const float w = static_cast<float>(10 - 2 * i), y = below ? r.y - 1 - static_cast<float>(i) : r.Bottom() + static_cast<float>(i);
                ui.FillRect({std::round(anchor.CenterX() - w / 2), y, w, 1}, t.foreground);
            }
        } else {
            for (int i = 0; i < 5; ++i) {
                const float h = static_cast<float>(10 - 2 * i), x = right ? r.x - 1 - static_cast<float>(i) : r.Right() + static_cast<float>(i);
                ui.FillRect({x, std::round(r.CenterY() - h / 2), 1, h}, t.foreground);
            }
        }
    }
    c.EndOverlay();
}

// ---- Dialog / Alert Dialog / Sheet / Drawer --------------------------------------------------------------------------
struct DialogProps {
    std::string_view title;             // text-lg font-semibold leading-none
    std::string_view description;       // text-sm muted
    float width = 512;                  // sm:max-w-lg
    float bodyHeight = 0;               // room for the caller's content between the header and the footer
    bool footer = true;                 // a 36 px footer row (DialogFooter)
    bool closeButton = true;            // the x at top-4 right-4
};
struct DialogFrame : PopupFrame {
    Rect footer;                        // lay DialogFooter's buttons out in it (right-aligned)
    bool closing = false;               // fading out: draw, but do not act
};
namespace detail {
inline void Scrim(Ui& ui, float k) { ui.FillRect({0, 0, Ui::kRefW, Ui::kRefH}, Alpha(0x000000FFu, 0.5f * k)); }
inline float Header(Ui& ui, Rect r, std::string_view title, std::string_view desc, Align a = Align::Left) {
    const float x = a == Align::Center ? r.CenterX() : r.x;
    Text(ui, {x, r.y}, title, {text::lg.Medium().Leading(18), ui.theme.foreground, a, r.w});
    if (desc.empty()) return 18;
    const Rect d = Paragraph(ui, {r.x, r.y + 26, r.w, 0}, desc, text::sm, ui.theme.mutedForeground, 0, a);
    return 26 + d.h;
}
}  // namespace detail
inline float DialogHeight(Ui& ui, const DialogProps& p) {
    const float inner = p.width - 48;
    float h = 24 + 18 + (p.description.empty() ? 0 : 8 + ParagraphHeight(ui, p.description, inner, text::sm));
    if (p.bodyHeight > 0) h += 16 + p.bodyHeight;
    if (p.footer) h += 16 + 36;
    return h + 24;
}
// A centred modal: the scrim (black/50), bg-background border rounded-lg p-6 shadow-lg, the header, `bodyHeight` of
// room for the caller, a footer row. Esc or the x closes it. Draw content in frame.body and buttons in frame.footer
// (DialogFooter), then EndDialog(c) when frame.visible.
inline DialogFrame BeginDialog(Ctx& c, std::string_view id, bool& open, const DialogProps& p) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    DialogFrame f;
    f.scope = detail::ScopeOf(c, id);
    const float k = c.Animate(f.scope, open ? 1.0f : 0.0f, 150);
    if (k <= 0) return f;
    f.visible = true;
    f.closing = !open;
    const float h = DialogHeight(ui, p);
    f.panel = {std::round((Ui::kRefW - p.width) / 2), std::round((Ui::kRefH - h) / 2 + 8 * (1 - k)), p.width, h};
    c.BeginOverlay(f.scope, kZDialog, true, {0, 0, Ui::kRefW, Ui::kRefH});
    f.savedOpacity = ui.opacity;
    ui.opacity *= anim::EaseOutCubic(k);
    detail::Scrim(ui, 1);
    ui.Shadow(f.panel, 10, 40, 0.35f);
    ui.RoundedRect(f.panel, t.RadiusLg(), t.background);
    ui.RoundedBorder(f.panel, t.RadiusLg(), t.border);
    Rect in = f.panel.Inset(24);
    const float hh = detail::Header(ui, {in.x, in.y, in.w - 24, 0}, p.title, p.description);
    in.CutTop(hh + 16);
    if (p.bodyHeight > 0) {
        f.body = in.CutTop(p.bodyHeight);
        in.CutTop(16);
    } else {
        f.body = {in.x, in.y, in.w, 0};
    }
    if (p.footer) f.footer = {in.x, f.panel.Bottom() - 24 - 36, in.w, 36};
    if (p.closeButton) {
        const Rect x{f.panel.Right() - 16 - 16, f.panel.y + 16, 16, 16};
        c.PushID(id);
        const ItemState s = c.Item(c.GetID("close"), x.Inset(-4));
        c.PopID();
        ui.Icon("x", x, 16, Alpha(t.foreground, s.Highlight() ? 1.0f : 0.7f));
        if (s.focusVisible) FocusRing(ui, x.Inset(-2), t.RadiusSm());
        if (s.activated && !f.closing) open = false;
    }
    if (c.Dismissed(f.scope) && !f.closing) open = false;
    return f;
}
// The footer's buttons right-aligned, 8 px apart (the first is leftmost). Returns the index activated, or -1.
inline int DialogFooter(Ctx& c, Rect footer, std::span<const ButtonProps> buttons, bool stacked = false) {
    int hit = -1;
    if (stacked) {
        float y = footer.y;
        for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
            c.PushID(i);
            if (Button(c, Rect{footer.x, y, footer.w, 36}, buttons[static_cast<std::size_t>(i)], "footer")) hit = i;
            c.PopID();
            y += 44;
        }
        return hit;
    }
    float total = 0;
    for (const auto& b : buttons) total += ButtonWidth(c.ui, b) + 8;
    float x = footer.Right() - total + 8;
    for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
        const float w = ButtonWidth(c.ui, buttons[static_cast<std::size_t>(i)]);
        c.PushID(i);
        if (Button(c, Rect{x, footer.y, w, 36}, buttons[static_cast<std::size_t>(i)], "footer")) hit = i;
        c.PopID();
        x += w + 8;
    }
    return hit;
}
inline void EndDialog(Ctx& c, const DialogFrame& f) {
    c.ui.opacity = f.savedOpacity;
    c.EndOverlay();
}

enum class AlertDialogResult { None, Cancel, Action };
// A modal that asks: title, description, Cancel (outline; focused first) and the action (default, or destructive).
inline AlertDialogResult AlertDialog(Ctx& c, std::string_view id, bool& open, std::string_view title,
                                     std::string_view description, std::string_view cancel = "Cancel",
                                     std::string_view action = "Continue", bool destructive = false) {
    DialogProps p{title, description, 512, 0, true, false};
    const DialogFrame f = BeginDialog(c, id, open, p);
    if (!f.visible) return AlertDialogResult::None;
    ButtonProps b[2] = {{ButtonVariant::Outline, ButtonSize::Default, cancel},
                        {destructive ? ButtonVariant::Destructive : ButtonVariant::Default, ButtonSize::Default, action}};
    b[0].defaultFocus = true;
    c.PushID(id);
    const int hit = DialogFooter(c, f.footer, b);
    c.PopID();
    EndDialog(c, f);
    if (f.closing) return AlertDialogResult::None;
    if (hit == 0 || c.Dismissed(f.scope)) {
        open = false;
        return AlertDialogResult::Cancel;
    }
    if (hit == 1) {
        open = false;
        return AlertDialogResult::Action;
    }
    return AlertDialogResult::None;
}

struct SheetProps {
    Side side = Side::Right;
    float size = 384;                   // sm:max-w-sm (left / right) or the height (top / bottom)
    std::string_view title, description;
    float footerHeight = 36;            // 0: none
    Rect screen{0, 0, Ui::kRefW, Ui::kRefH};   // the edges it slides from
};
// A panel sliding in from a screen edge over the scrim: bg-background, a border on its inner edge, shadow-lg; header
// p-4 (title font-semibold, description muted); the footer at the bottom (mt-auto p-4). Esc or the x closes it.
inline DialogFrame BeginSheet(Ctx& c, std::string_view id, bool& open, const SheetProps& p) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    DialogFrame f;
    f.scope = detail::ScopeOf(c, id);
    const float k = anim::EaseOutCubic(c.Animate(f.scope, open ? 1.0f : 0.0f, 250));
    if (k <= 0) return f;
    f.visible = true;
    f.closing = !open;
    const float off = (1 - k) * p.size;
    const Rect S = p.screen;
    switch (p.side) {
        case Side::Right: f.panel = {S.Right() - p.size + off, S.y, p.size, S.h}; break;
        case Side::Left: f.panel = {S.x - off, S.y, p.size, S.h}; break;
        case Side::Top: f.panel = {S.x, S.y - off, S.w, p.size}; break;
        case Side::Bottom: f.panel = {S.x, S.Bottom() - p.size + off, S.w, p.size}; break;
    }
    f.panel.x = std::round(f.panel.x), f.panel.y = std::round(f.panel.y);
    c.BeginOverlay(f.scope, kZDialog, true, {0, 0, Ui::kRefW, Ui::kRefH});
    f.savedOpacity = ui.opacity;
    detail::Scrim(ui, k);
    ui.Shadow(f.panel, 0, 40, 0.3f);
    ui.FillRect(f.panel, t.background);
    switch (p.side) {
        case Side::Right: ui.FillRect({f.panel.x, S.y, 1, S.h}, t.border); break;
        case Side::Left: ui.FillRect({f.panel.Right() - 1, S.y, 1, S.h}, t.border); break;
        case Side::Top: ui.FillRect({S.x, f.panel.Bottom() - 1, S.w, 1}, t.border); break;
        case Side::Bottom: ui.FillRect({S.x, f.panel.y, S.w, 1}, t.border); break;
    }
    Rect in = f.panel.Inset(16);
    const float hh = detail::Header(ui, {in.x, in.y, in.w - 24, 0}, p.title, p.description);
    in.CutTop(hh + 16);
    if (p.footerHeight > 0) f.footer = in.CutBottom(p.footerHeight);
    f.body = in;
    const Rect x{f.panel.Right() - 32, f.panel.y + 16, 16, 16};
    c.PushID(id);
    const ItemState s = c.Item(c.GetID("close"), x.Inset(-4));
    c.PopID();
    ui.Icon("x", x, 16, Alpha(t.foreground, s.Highlight() ? 1.0f : 0.7f));
    if (s.focusVisible) FocusRing(ui, x.Inset(-2), t.RadiusSm());
    if ((s.activated || c.Dismissed(f.scope)) && !f.closing) open = false;
    return f;
}

struct DrawerProps {
    std::string_view title, description;
    float height = 0;                   // 0: fit the content (bodyHeight + header + footer)
    float bodyHeight = 120;
    float contentWidth = 384;           // mx-auto w-full max-w-sm
    float footerHeight = 80;            // stacked buttons (Submit, Cancel): 2 x 36 + 8
    Rect screen{0, 0, Ui::kRefW, Ui::kRefH};   // the bottom edge it rises from
};
// A bottom sheet: rounded-t-lg border-t bg-background with the grab handle (h-2 w-[100px] rounded-full bg-muted),
// a centred header, the body and a footer of stacked buttons, all max-w-sm in the middle.
inline DialogFrame BeginDrawer(Ctx& c, std::string_view id, bool& open, const DrawerProps& p) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    DialogFrame f;
    f.scope = detail::ScopeOf(c, id);
    const float k = anim::EaseOutCubic(c.Animate(f.scope, open ? 1.0f : 0.0f, 300));
    if (k <= 0) return f;
    f.visible = true;
    f.closing = !open;
    const float descH = ParagraphHeight(ui, p.description, p.contentWidth - 32, text::sm);
    const float headH = 16 + 18 + (p.description.empty() ? 0 : 8 + descH) + 16;
    const float h = p.height > 0 ? p.height : 24 + 8 + headH + p.bodyHeight + 16 + p.footerHeight + 16;
    const Rect S = p.screen;
    f.panel = {S.x, std::round(S.Bottom() - h * k), S.w, h + 16};
    c.BeginOverlay(f.scope, kZDialog, true, {0, 0, Ui::kRefW, Ui::kRefH});
    f.savedOpacity = ui.opacity;
    detail::Scrim(ui, k);
    ui.RoundedRect(f.panel, t.RadiusLg(), t.background, Ui::kTop);
    ui.RoundedBorder(f.panel, t.RadiusLg(), t.border, Ui::kTop, 1 | 2 | 8);
    ui.RoundedRect({std::round(S.CenterX() - 50), f.panel.y + 16, 100, 8}, 4, t.muted);
    const Rect col{std::round(S.CenterX() - p.contentWidth / 2), f.panel.y + 32, p.contentWidth, h - 32};
    Rect in = col.Inset(16, 16, 16, 0);
    const float hh = detail::Header(ui, {in.x, in.y, in.w, 0}, p.title, p.description, Align::Center);
    in.CutTop(hh + 16);
    f.body = in.CutTop(p.bodyHeight);
    in.CutTop(16);
    f.footer = in.CutTop(p.footerHeight);
    if (c.Dismissed(f.scope) && !f.closing) open = false;
    return f;
}

}  // namespace shadcn_vi
