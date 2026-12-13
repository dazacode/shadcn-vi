// shadcn-vi interactive controls: Button (+ Button Group), Checkbox, Switch, Radio Group, Toggle (+ Toggle Group),
// Slider (+ range), Input, Input Group, Input OTP, Textarea, Tabs, Accordion, Collapsible, Pagination, Breadcrumb, Item,
// Carousel, Resizable, Scroll Area and Sidebar.
//
// Each takes the Ctx (input.hpp), an ID label (unique among its siblings; "##suffix" disambiguates equal labels) and
// state the caller owns (bool& checked, int& selected, TextState& ...). They return what happened this frame.
#pragma once
#include <cmath>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "display.hpp"
#include "input.hpp"

namespace shadcn_vi {

namespace detail {
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float Ms(double t) { return static_cast<float>(t); }
inline bool CaretOn(const Ctx& c) { return std::fmod(c.Now(), 1060.0) < 530.0; }
}  // namespace detail

// ---- Button ----------------------------------------------------------------------------------------------------------
// The interactive Button: focus, hover and press drive the drawn states, and the focus ring shows when focus came from
// the keyboard / pad. Returns true when activated. `id` defaults to the label (or icon).
inline bool Button(Ctx& c, Rect r, ButtonProps p, std::string_view id = {}) {
    const std::string_view key = !id.empty() ? id : !p.label.empty() ? p.label : p.icon;
    const ItemState s =
        c.Item(c.GetID(key), r, kFocusable | (p.disabled ? kDisabled : 0u) | (p.defaultFocus ? kDefaultFocus : 0u));
    p.focused = p.focused || s.Highlight();
    p.pressed = p.pressed || s.held;
    p.label = VisibleLabel(p.label);
    Button(c.ui, r, p);
    if (s.focusVisible) FocusRing(c.ui, r, p.round ? std::min(r.w, r.h) / 2 : c.ui.theme.RadiusMd());
    return s.activated;
}
inline bool Button(Ctx& c, Vec2 pos, const ButtonProps& p, std::string_view id = {}) {
    return Button(c, Rect{pos.x, pos.y, ButtonWidth(c.ui, p), ButtonHeight(p.size)}, p, id);
}

// ---- Button Group ----------------------------------------------------------------------------------------------------
// Buttons joined edge to edge: only the ends are rounded and neighbours share a border. Returns the index activated.
inline int ButtonGroup(Ctx& c, Vec2 pos, std::span<const ButtonProps> buttons, bool vertical = false) {
    int hit = -1;
    float x = pos.x, y = pos.y;
    const int n = static_cast<int>(buttons.size());
    float maxW = 0;
    if (vertical)
        for (const auto& b : buttons) maxW = std::max(maxW, ButtonWidth(c.ui, b));
    for (int i = 0; i < n; ++i) {
        ButtonProps b = buttons[static_cast<std::size_t>(i)];
        const bool first = i == 0, last = i == n - 1;
        b.corners = vertical ? (first ? Ui::kTop : 0u) | (last ? Ui::kBottom : 0u)
                             : (first ? Ui::kLeft : 0u) | (last ? Ui::kRight : 0u);
        b.sides = vertical ? (first ? 15u : 14u) : (first ? 15u : 7u);   // drop the shared top / left edge
        const float w = vertical ? maxW : ButtonWidth(c.ui, b), h = ButtonHeight(b.size);
        const Rect r{x, y, w, h};
        c.PushID(i);
        if (Button(c, r, b)) hit = i;
        c.PopID();
        if (vertical) y += h - 1;
        else x += w - 1;
    }
    return hit;
}

// ---- Checkbox --------------------------------------------------------------------------------------------------------
struct CheckboxProps {
    std::string_view description;   // muted, under the label
    bool disabled = false, invalid = false;
};
// size-4 rounded-[4px] border-input (dark: bg-input/30); checked: bg-primary with a check. The label (text-sm
// font-medium leading-none) sits 12 px right of it (gap-3). Returns true when it toggled.
inline bool Checkbox(Ctx& c, Vec2 pos, std::string_view label, bool& checked, const CheckboxProps& p = {}) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const std::string_view vis = VisibleLabel(label);
    const float labelW = vis.empty() ? 0 : 12 + ui.TextWidth(vis, text::sm.Medium());
    float h = 16;
    if (!p.description.empty()) h = 14 + 8 + 20;
    const Rect box{pos.x, pos.y + (vis.empty() ? 0 : -1), 16, 16};
    const Rect hit{pos.x - 4, pos.y - 4, 16 + labelW + 8, h + 8};
    const ItemState s = c.Item(c.GetID(label), hit, kFocusable | (p.disabled ? kDisabled : 0u));
    const bool changed = s.activated;
    if (changed) checked = !checked;
    ScopedOpacity fade(ui, p.disabled ? 0.5f : 1.0f);
    const float rad = 4;
    if (checked) {
        ui.RoundedRect(box, rad, t.primary);
        ui.Icon("check", box, 14, t.primaryForeground);
    } else {
        if (t.dark) ui.RoundedRect(box, rad, Alpha(t.input, 0.3f));
        ui.RoundedBorder(box, rad, p.invalid ? t.destructive : s.hovered ? t.ring : t.input);
    }
    if (s.focusVisible) FocusRing(ui, box, rad);
    if (!vis.empty()) {
        Text(ui, {box.Right() + 12, pos.y}, vis, {text::sm.Medium().Leading(14)});
        if (!p.description.empty())
            MutedText(ui, {box.Right() + 12, pos.y + 22}, p.description, {text::sm});
    }
    return changed;
}

// ---- Switch ----------------------------------------------------------------------------------------------------------
// h-[1.15rem] w-8 rounded-full; on: bg-primary, off: bg-input (dark: input/80); a size-4 thumb (bg-background; dark:
// foreground off, primary-foreground on). The label sits 8 px right. Returns true when it toggled.
inline bool Switch(Ctx& c, Vec2 pos, std::string_view label, bool& on, bool disabled = false) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const std::string_view vis = VisibleLabel(label);
    const Rect track{pos.x, pos.y, 32, 18};
    const float labelW = vis.empty() ? 0 : 8 + ui.TextWidth(vis, text::sm.Medium());
    const Id id = c.GetID(label);
    const ItemState s = c.Item(id, {pos.x - 4, pos.y - 4, 32 + labelW + 8, 26}, kFocusable | (disabled ? kDisabled : 0u));
    if (s.activated) on = !on;
    const float k = c.Animate(id, on ? 1.0f : 0.0f, 120);
    ScopedOpacity fade(ui, disabled ? 0.5f : 1.0f);
    const Color off = t.dark ? Alpha(t.input, 0.8f) : t.input;
    ui.RoundedRect(track, 9, Mix(off, t.primary, k));
    const Color thumb = t.dark ? Mix(t.foreground, t.primaryForeground, k) : t.background;
    ui.Disc({track.x + 9 + 14 * k, track.CenterY()}, 16, thumb);
    if (s.focusVisible) FocusRing(ui, track, 9);
    if (!vis.empty()) Text(ui, {track.Right() + 8, pos.y + 2}, vis, {text::sm.Medium().Leading(14)});
    return s.activated;
}

// ---- Radio Group -----------------------------------------------------------------------------------------------------
struct RadioGroupProps {
    bool vertical = true;
    float gap = 12;                 // gap-3
    bool disabled = false;
};
// Each option a size-4 circle (border-input; dark: bg-input/30) with a size-2 primary dot when selected, its label 8 px
// right. Each option takes focus (arrows / d-pad move between them); Enter / Cross selects. Returns true on change.
inline bool RadioGroup(Ctx& c, std::string_view id, Vec2 pos, std::span<const std::string_view> options, int& selected,
                       const RadioGroupProps& p = {}) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    bool changed = false;
    c.PushID(id);
    float x = pos.x, y = pos.y;
    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
        const std::string_view label = options[static_cast<std::size_t>(i)];
        const float w = 16 + 8 + ui.TextWidth(label, text::sm.Medium());
        const Rect box{x, y, 16, 16};
        c.PushID(i);
        const ItemState s = c.Item(c.GetID("radio"), {x - 4, y - 4, w + 8, 24}, kFocusable | (p.disabled ? kDisabled : 0u));
        c.PopID();
        if (s.activated && selected != i) selected = i, changed = true;
        ScopedOpacity fade(ui, p.disabled ? 0.5f : 1.0f);
        const Vec2 ctr{box.CenterX(), box.CenterY()};
        if (t.dark) ui.Disc(ctr, 16, Alpha(t.input, 0.3f));
        ui.Disc(ctr, 16, s.hovered ? t.ring : t.input, true);
        if (selected == i) ui.Disc(ctr, 8, t.primary);
        if (s.focusVisible) FocusRing(ui, box, 8);
        Text(ui, {box.Right() + 8, y + 1}, label, {text::sm.Medium().Leading(14)});
        if (p.vertical) y += 16 + p.gap;
        else x += w + p.gap + 12;
    }
    c.PopID();
    return changed;
}

// ---- Toggle / Toggle Group -------------------------------------------------------------------------------------------
enum class ToggleVariant { Default, Outline };
struct ToggleProps {
    std::string_view label;
    std::string_view icon;
    ToggleVariant variant = ToggleVariant::Default;
    ButtonSize size = ButtonSize::Default;   // Sm h-8, Default h-9, Lg h-10
    bool disabled = false;
    unsigned corners = Ui::kAll, sides = 15;
};
inline float ToggleWidth(Ui& ui, const ToggleProps& p) {
    const float h = ButtonHeight(p.size);
    const float pad = p.size == ButtonSize::Sm ? 6.0f : p.size == ButtonSize::Lg ? 10.0f : 8.0f;
    const float content = (p.icon.empty() ? 0 : 16) + (p.label.empty() ? 0 : ui.TextWidth(p.label, text::sm.Medium())) +
                          (!p.icon.empty() && !p.label.empty() ? 8 : 0);
    return std::round(std::max(h, content + 2 * pad));
}
// Draws a toggle in r (no input).
inline void DrawToggle(Ui& ui, Rect r, const ToggleProps& p, bool on, bool hover, bool focusRing) {
    const Theme& t = ui.theme;
    ScopedOpacity fade(ui, p.disabled ? 0.5f : 1.0f);
    const float rad = t.RadiusMd();
    Color bg = 0, fg = t.foreground;
    if (on) bg = t.accent, fg = t.accentForeground;
    else if (hover) bg = t.muted, fg = t.mutedForeground;
    if (p.variant == ToggleVariant::Outline && !bg && !t.dark) bg = t.background;
    if (p.variant == ToggleVariant::Outline && !on && !hover && t.dark) bg = Alpha(t.input, 0.3f);
    if (bg) ui.RoundedRect(r, rad, bg, p.corners);
    if (p.variant == ToggleVariant::Outline) ui.RoundedBorder(r, rad, t.input, p.corners, p.sides);
    const Type ty = text::sm.Medium();
    const float tw = p.label.empty() ? 0 : ui.TextWidth(p.label, ty);
    const float cw = (p.icon.empty() ? 0 : 16) + tw + (!p.icon.empty() && tw > 0 ? 8 : 0);
    float x = std::round(r.CenterX() - cw / 2);
    if (!p.icon.empty()) {
        ui.Icon(p.icon, {x, r.y, 16, r.h}, 16, fg);
        x += 24;
    }
    if (tw > 0) ui.DrawText(p.label, x, std::round(r.CenterY() - 10), ty, fg);
    if (focusRing) FocusRing(ui, r, rad);
}
inline bool Toggle(Ctx& c, Vec2 pos, std::string_view id, const ToggleProps& p, bool& on) {
    const Rect r{pos.x, pos.y, ToggleWidth(c.ui, p), ButtonHeight(p.size)};
    const ItemState s = c.Item(c.GetID(id), r, kFocusable | (p.disabled ? kDisabled : 0u));
    if (s.activated) on = !on;
    DrawToggle(c.ui, r, p, on, s.Highlight(), s.focusVisible);
    return s.activated;
}
struct ToggleItem {
    std::string_view label;
    std::string_view icon;
};
// Items joined like a Button Group (outline) or spaced (default). `mask` has bit i set when item i is on; with
// multiple = false at most one is. Returns true on change.
inline bool ToggleGroup(Ctx& c, std::string_view id, Vec2 pos, std::span<const ToggleItem> items, unsigned& mask,
                        bool multiple = false, ToggleVariant variant = ToggleVariant::Outline,
                        ButtonSize size = ButtonSize::Default) {
    bool changed = false;
    c.PushID(id);
    float x = pos.x;
    const int n = static_cast<int>(items.size());
    const bool joined = variant == ToggleVariant::Outline;
    for (int i = 0; i < n; ++i) {
        ToggleProps p{items[static_cast<std::size_t>(i)].label, items[static_cast<std::size_t>(i)].icon, variant, size};
        if (joined) {
            p.corners = (i == 0 ? Ui::kLeft : 0u) | (i == n - 1 ? Ui::kRight : 0u);
            p.sides = i == 0 ? 15u : 7u;
        }
        const float w = std::max(ToggleWidth(c.ui, p), ButtonHeight(size));
        const Rect r{x, pos.y, w, ButtonHeight(size)};
        c.PushID(i);
        const ItemState s = c.Item(c.GetID("item"), r);
        c.PopID();
        const unsigned bit = 1u << i;
        if (s.activated) {
            mask = multiple ? mask ^ bit : (mask & bit ? 0u : bit);
            changed = true;
        }
        DrawToggle(c.ui, r, p, (mask & bit) != 0, s.Highlight(), s.focusVisible);
        x += joined ? w - 1 : w + 4;
    }
    c.PopID();
    return changed;
}

// ---- Slider ----------------------------------------------------------------------------------------------------------
struct SliderRange {
    float min = 0, max = 100, step = 1;
    bool disabled = false;
};
namespace detail {
inline float Step(float v, const SliderRange& r, float steps) {
    const float s = r.step > 0 ? r.step : (r.max - r.min) / 100;
    v += s * steps;
    if (r.step > 0) v = r.min + std::round((v - r.min) / r.step) * r.step;
    return Clamp(v, r.min, r.max);
}
// Keys on a focused thumb; the pointer drags it. Returns true when v changed.
inline bool SliderInput(Ctx& c, Id id, const ItemState& s, Rect track, float& v, const SliderRange& rg, float thumb) {
    const float before = v;
    if (s.focused) {
        if (c.in.left || c.in.down) v = Step(v, rg, -1), c.in.left = c.in.down = false;
        if (c.in.right || c.in.up) v = Step(v, rg, +1), c.in.right = c.in.up = false;
        if (c.in.pageDown) v = Step(v, rg, -10), c.in.pageDown = false;
        if (c.in.pageUp) v = Step(v, rg, +10), c.in.pageUp = false;
        if (c.in.home) v = rg.min, c.in.home = false;
        if (c.in.end) v = rg.max, c.in.end = false;
    }
    if (c.PointerHeld(id) && track.w > thumb) {
        const float k = Clamp((c.in.mouse.x - track.x - thumb / 2) / (track.w - thumb), 0, 1);
        v = Step(rg.min + k * (rg.max - rg.min), rg, 0);
    }
    return v != before;
}
}  // namespace detail
// Slider: track h-1.5 bg-muted, range bg-primary, thumb size-4 (white, border-primary, ring-4 ring-ring/50 when
// focused). Left / Right (and Down / Up) step, Page Up / Down step by 10, Home / End jump. Returns true on change.
inline bool Slider(Ctx& c, std::string_view id, Rect r, float& value, const SliderRange& rg = {}) {
    const Id iid = c.GetID(id);
    const ItemState s = c.Item(iid, r.Inset(0, -6), kFocusable | kWantsLeftRight | kWantsPage | (rg.disabled ? kDisabled : 0u));
    const bool changed = detail::SliderInput(c, iid, s, r, value, rg, 16);
    ScopedOpacity fade(c.ui, rg.disabled ? 0.5f : 1.0f);
    SliderProps sp;
    sp.focused = s.focusVisible || c.PointerHeld(iid);
    Slider(c.ui, r, rg.max > rg.min ? (value - rg.min) / (rg.max - rg.min) : 0, sp);
    return changed;
}
// Two thumbs (each takes focus); the range between them is filled. lo <= hi is kept.
inline bool RangeSlider(Ctx& c, std::string_view id, Rect r, float& lo, float& hi, const SliderRange& rg = {}) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    c.PushID(id);
    const float span = rg.max > rg.min ? rg.max - rg.min : 1;
    auto cx = [&](float v) { return r.x + 8 + (r.w - 16) * (v - rg.min) / span; };
    const Id a = c.GetID("lo"), b = c.GetID("hi");
    const std::uint32_t f = kFocusable | kWantsLeftRight | kWantsPage | (rg.disabled ? kDisabled : 0u);
    const ItemState sa = c.Item(a, {cx(lo) - 12, r.y - 6, 24, r.h + 12}, f);
    const ItemState sb = c.Item(b, {cx(hi) - 12, r.y - 6, 24, r.h + 12}, f);
    bool changed = detail::SliderInput(c, a, sa, r, lo, rg, 16);
    changed |= detail::SliderInput(c, b, sb, r, hi, rg, 16);
    if (lo > hi) (sa.focused || c.PointerHeld(a)) ? lo = hi : hi = lo;
    c.PopID();
    ScopedOpacity fade(ui, rg.disabled ? 0.5f : 1.0f);
    const Rect track{r.x, std::round(r.CenterY() - 3), r.w, 6};
    ui.RoundedRect(track, 3, t.muted);
    ui.FillRect({cx(lo), track.y, cx(hi) - cx(lo), 6}, t.primary);
    for (int k = 0; k < 2; ++k) {
        const float x = cx(k ? hi : lo);
        const ItemState& s = k ? sb : sa;
        if (s.focusVisible || c.PointerHeld(k ? b : a)) ui.Disc({x, r.CenterY()}, 24, Alpha(t.ring, 0.5f));
        ui.Disc({x, r.CenterY()}, 16, 0xFFFFFFFFu);
        ui.Disc({x, r.CenterY()}, 16, t.primary, true);
    }
    return changed;
}

// ---- text fields -----------------------------------------------------------------------------------------------------
struct InputProps {
    std::string_view placeholder;
    bool password = false;
    bool disabled = false, invalid = false;
    std::size_t maxChars = 0;
    bool bare = false;              // no border or background (inside an Input Group)
    float padLeft = 12, padRight = 12;
    Type type = text::sm;
    bool digitsOnly = false;
    std::uint32_t extraFlags = 0;   // e.g. kWantsUpDown: a Command's input moves its list
};
struct InputResult {
    bool changed = false;     // the text changed
    bool submitted = false;   // Enter
    bool focused = false;
    ItemState item;
};
namespace detail {
// The single-line text of a field in `area`: scrolled so the caret shows, selection, caret, placeholder.
inline void FieldText(Ctx& c, Rect area, TextState& st, bool focused, std::string_view placeholder, bool password, Type ty) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const float lineTop = std::round(area.CenterY() - ty.lineHeight / 2);
    if (st.text.empty()) {
        if (!placeholder.empty()) Text(ui, {area.x, lineTop}, placeholder, {ty, t.mutedForeground, Align::Left, area.w});
        if (focused && CaretOn(c)) ui.FillRect({area.x, lineTop + 2, 1, ty.lineHeight - 4}, t.foreground);
        return;
    }
    const std::string& s = st.text;
    if (password) {
        const float dot = 6, pitch = 10;
        const std::size_t n = textedit::CodePoints(s);
        std::size_t caretN = textedit::CodePoints(std::string_view(s).substr(0, st.caret));
        const float maxN = std::floor(area.w / pitch);
        const std::size_t first = caretN > maxN ? caretN - static_cast<std::size_t>(maxN) : 0;
        for (std::size_t i = first; i < n && (static_cast<float>(i - first) + 1) * pitch <= area.w; ++i)
            ui.Disc({area.x + static_cast<float>(i - first) * pitch + pitch / 2, area.CenterY()}, dot, t.foreground);
        if (focused && CaretOn(c))
            ui.FillRect({area.x + static_cast<float>(caretN - first) * pitch, lineTop + 2, 1, ty.lineHeight - 4}, t.foreground);
        return;
    }
    const float caretX = ui.PrefixWidth(s, st.caret, ty);
    if (caretX - st.scroll > area.w - 1) st.scroll = caretX - area.w + 1;
    if (caretX < st.scroll) st.scroll = caretX;
    // The first character at or after the scroll, so text starts flush with the field.
    std::size_t b0 = 0;
    float x0 = 0;
    while (b0 < s.size()) {
        const float w = ui.PrefixWidth(s, b0, ty);
        if (w >= st.scroll - 0.5f) { x0 = w; break; }
        b0 = textedit::Next(s, b0);
        x0 = ui.PrefixWidth(s, b0, ty);
    }
    std::size_t b1 = b0;
    while (b1 < s.size()) {
        const std::size_t nx = textedit::Next(s, b1);
        if (ui.PrefixWidth(s, nx, ty) - x0 > area.w) break;
        b1 = nx;
    }
    if (st.HasSelection() && focused) {
        const float sx = ui.PrefixWidth(s, st.SelStart(), ty) - x0, ex = ui.PrefixWidth(s, st.SelEnd(), ty) - x0;
        const float a = Clamp(sx, 0, area.w), b = Clamp(ex, 0, area.w);
        if (b > a) ui.FillRect({area.x + a, lineTop + 1, b - a, ty.lineHeight - 2}, Alpha(t.primary, 0.3f));
    }
    ui.DrawText(std::string_view(s).substr(b0, b1 - b0), area.x, lineTop, ty, t.foreground);
    if (focused && CaretOn(c)) ui.FillRect({area.x + std::round(caretX - x0), lineTop + 2, 1, ty.lineHeight - 4}, t.foreground);
}
inline void FieldFrame(Ctx& c, Rect r, const ItemState& s, bool invalid, unsigned corners = Ui::kAll) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const float rad = t.RadiusMd();
    if (t.dark) ui.RoundedRect(r, rad, Alpha(t.input, 0.3f), corners);
    else ui.RoundedRect(r, rad, t.background, corners);
    if (s.focused) {
        const Color ring = invalid ? Alpha(t.destructive, t.dark ? 0.4f : 0.2f) : Alpha(t.ring, 0.5f);
        for (int k = 1; k <= 3; ++k) {
            const float f = static_cast<float>(k);
            ui.RoundedBorder(r.Inset(-f, -f, -f, -f), rad + f, ring, corners);
        }
        ui.RoundedBorder(r, rad, invalid ? t.destructive : t.ring, corners);
    } else {
        ui.RoundedBorder(r, rad, invalid ? t.destructive : t.input, corners);
    }
}
}  // namespace detail

// TextInput (shadcn's Input; the name Input is the per-frame input struct): h-9 rounded-md border-input px-3 text-sm (dark: bg-input/30); focus: border-ring ring-[3px] ring-ring/50;
// aria-invalid: border-destructive. Left / Right move the caret (Ctrl: by word, Shift: select), Home / End, Backspace /
// Delete, Ctrl+A; Enter submits. Typed text comes from Input::text.
inline InputResult TextInput(Ctx& c, std::string_view id, Rect r, TextState& st, const InputProps& p = {}) {
    InputResult out;
    const std::uint32_t flags =
        kFocusable | kWantsText | kWantsLeftRight | kWantsPage | p.extraFlags | (p.disabled ? kDisabled : 0u);
    const Id iid = c.GetID(id);
    // Enter is the field's own (submit), not an activation: look at it before Item() takes it.
    const bool enter = c.IsFocused(iid) && c.in.accept && !c.in.space;
    out.item = c.Item(iid, r, flags);
    out.focused = out.item.focused;
    if (out.focused) {
        if (enter) out.submitted = true;
        EditOptions eo;
        eo.maxChars = p.maxChars;
        eo.digitsOnly = p.digitsOnly;
        out.changed = ApplyEdit(st, c.in, eo);
    }
    ScopedOpacity fade(c.ui, p.disabled ? 0.5f : 1.0f);
    if (!p.bare) detail::FieldFrame(c, r, out.item, p.invalid);
    const Rect area = r.Inset(p.padLeft, 0, p.padRight, 0);
    detail::FieldText(c, area, st, out.focused, p.placeholder, p.password, p.type);
    return out;
}

// ---- Input Group -----------------------------------------------------------------------------------------------------
struct InputGroupProps {
    std::string_view leadingIcon;   // InputGroupAddon align="inline-start" with an icon ("search")
    std::string_view leadingText;   // or text ("https://")
    std::string_view trailingText;  // InputGroupText at the end ("12 results")
    std::string_view trailingButton;// an InputGroupButton (ghost xs) at the end; its activation is in `buttonClicked`
    InputProps input;
};
struct InputGroupResult : InputResult {
    bool buttonClicked = false;
};
// One bordered field holding addons and a bare Input; the ring shows while the input has focus.
inline InputGroupResult InputGroup(Ctx& c, std::string_view id, Rect r, TextState& st, const InputGroupProps& p) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    InputGroupResult out;
    c.PushID(id);
    const Id iid = c.GetID("input");
    ItemState frame;
    frame.focused = c.IsFocused(iid);
    detail::FieldFrame(c, r, frame, p.input.invalid);
    float left = 12, right = 12;
    if (!p.leadingIcon.empty()) {
        ui.Icon(p.leadingIcon, {r.x + 12, r.y, 16, r.h}, 16, t.mutedForeground);
        left = 12 + 16 + 8;
    } else if (!p.leadingText.empty()) {
        const float w = ui.TextWidth(p.leadingText, text::sm);
        ui.DrawText(p.leadingText, r.x + 12, std::round(r.CenterY() - 10), text::sm, t.mutedForeground);
        left = 12 + w + 2;
    }
    if (!p.trailingButton.empty()) {
        ButtonProps b;
        b.variant = ButtonVariant::Ghost;
        b.size = ButtonSize::Sm;
        b.label = p.trailingButton;
        const float w = ButtonWidth(ui, b) - 8, h = 24;
        const Rect br{r.Right() - 6 - w, std::round(r.CenterY() - h / 2), w, h};
        out.buttonClicked = Button(c, br, b, "button");
        right = 6 + w + 6;
    } else if (!p.trailingText.empty()) {
        const float w = ui.TextWidth(p.trailingText, text::sm);
        ui.DrawText(p.trailingText, r.Right() - 12, std::round(r.CenterY() - 10), text::sm, t.mutedForeground, Align::Right);
        right = 12 + w + 8;
    }
    InputProps ip = p.input;
    ip.bare = true;
    ip.padLeft = left;
    ip.padRight = right;
    static_cast<InputResult&>(out) = TextInput(c, "input", r, st, ip);
    c.PopID();
    return out;
}

// ---- Input OTP -------------------------------------------------------------------------------------------------------
// One-time code: `length` slots (h-9 w-9, border-y border-r, the group's ends rounded) in groups of `groupSize` with a
// minus between groups. Digits only; the active slot shows the ring and a caret. Returns true when it changed.
inline bool InputOTP(Ctx& c, std::string_view id, Vec2 pos, std::string& code, int length = 6, int groupSize = 3) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const int groups = groupSize > 0 ? (length + groupSize - 1) / groupSize : 1;
    const float slot = 36, sep = 24 + 8;
    const float w = static_cast<float>(length) * slot + static_cast<float>(groups - 1) * sep;
    const Id iid = c.GetID(id);
    const ItemState s = c.Item(iid, {pos.x, pos.y, w, slot}, kFocusable | kWantsText);
    bool changed = false;
    if (s.focused) {
        TextState st;
        st.Set(code);
        EditOptions eo;
        eo.maxChars = static_cast<std::size_t>(length);
        eo.digitsOnly = true;
        c.in.left = c.in.right = false;
        changed = ApplyEdit(st, c.in, eo);
        code = st.text;
    }
    const int active = s.focused ? std::min(static_cast<int>(code.size()), length - 1) : -1;
    float x = pos.x;
    for (int i = 0; i < length; ++i) {
        const int g = groupSize > 0 ? i % groupSize : i;
        const bool first = g == 0, last = groupSize > 0 ? (g == groupSize - 1 || i == length - 1) : i == length - 1;
        const unsigned corners = (first ? Ui::kLeft : 0u) | (last ? Ui::kRight : 0u);
        const Rect r{x, pos.y, slot, slot};
        if (t.dark) ui.RoundedRect(r, t.RadiusMd(), Alpha(t.input, 0.3f), corners);
        ui.RoundedBorder(r, t.RadiusMd(), t.input, corners, first ? 15u : 7u);
        if (i < static_cast<int>(code.size()))
            ui.DrawText(std::string_view(code).substr(static_cast<std::size_t>(i), 1), r.CenterX(), r.y + 8, text::sm,
                        t.foreground, Align::Center);
        if (i == active) {
            for (int k = 1; k <= 3; ++k) {
                const float f = static_cast<float>(k);
                ui.RoundedBorder(r.Inset(-f, -f, -f, -f), t.RadiusMd() + f, Alpha(t.ring, 0.5f), corners);
            }
            ui.RoundedBorder(r, t.RadiusMd(), t.ring, corners);
            if (i >= static_cast<int>(code.size()) && detail::CaretOn(c)) ui.FillRect({r.CenterX(), r.y + 10, 1, 16}, t.foreground);
        }
        x += slot - (last ? 0 : 0);
        if (last && i < length - 1) {
            ui.Icon("minus", {x, pos.y, sep, slot}, 16, t.foreground);
            x += sep;
        }
    }
    return changed;
}

// ---- Textarea --------------------------------------------------------------------------------------------------------
namespace detail {
struct VisualLine {
    std::size_t start, end;   // bytes; end excludes the '\n' or the space it broke at
};
inline std::vector<VisualLine> LayoutLines(Ui& ui, const std::string& s, float width, Type ty) {
    std::vector<VisualLine> out;
    std::size_t p = 0;
    while (true) {
        std::size_t nl = s.find('\n', p);
        if (nl == std::string::npos) nl = s.size();
        std::size_t ls = p;
        while (true) {
            if (ui.PrefixWidth(std::string_view(s).substr(ls, nl - ls), nl - ls, ty) <= width) {
                out.push_back({ls, nl});
                break;
            }
            // Break at the last space that fits, else at the last character that fits.
            std::size_t brk = ls, lastSpace = std::string::npos;
            for (std::size_t i = ls; i < nl; i = textedit::Next(s, i)) {
                if (ui.TextWidth(std::string_view(s).substr(ls, textedit::Next(s, i) - ls), ty) > width) break;
                brk = textedit::Next(s, i);
                if (s[i] == ' ') lastSpace = i;
            }
            if (lastSpace != std::string::npos && lastSpace > ls) {
                out.push_back({ls, lastSpace});
                ls = lastSpace + 1;
            } else {
                if (brk == ls) brk = textedit::Next(s, ls);
                out.push_back({ls, brk});
                ls = brk;
            }
        }
        if (nl >= s.size()) break;
        p = nl + 1;
    }
    return out;
}
}  // namespace detail
struct TextareaProps {
    std::string_view placeholder;
    bool disabled = false, invalid = false;
    std::size_t maxChars = 0;
};
// Textarea: min-h-16 rounded-md border-input px-3 py-2 text-sm, wrapping at spaces. Enter types a newline; Up / Down
// move between lines (and leave the field from its first / last line, for a pad); Tab leaves it.
inline InputResult Textarea(Ctx& c, std::string_view id, Rect r, TextState& st, const TextareaProps& p = {}) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const Type ty = text::sm;
    const Rect area = r.Inset(12, 8, 12, 8);
    const Id iid = c.GetID(id);
    auto lines = detail::LayoutLines(ui, st.text, area.w, ty);
    auto lineOf = [&](std::size_t caret) {
        int li = 0;
        for (int i = 0; i < static_cast<int>(lines.size()); ++i)
            if (caret >= lines[static_cast<std::size_t>(i)].start) li = i;
        return li;
    };
    int caretLine = lineOf(st.caret);
    std::uint32_t flags = kFocusable | kWantsText | kWantsLeftRight | kWantsPage | (p.disabled ? kDisabled : 0u);
    if (caretLine > 0) flags |= kWantsUp;
    if (caretLine + 1 < static_cast<int>(lines.size())) flags |= kWantsDown;
    InputResult out;
    out.item = c.Item(iid, r, flags);
    out.focused = out.item.focused;
    if (out.focused) {
        // Enter was taken by Item() as an activation: a newline here.
        if (out.item.activated && !c.in.space) c.in.accept = true;
        auto vertical = [&](int dir) {
            const int to = caretLine + dir;
            if (to < 0 || to >= static_cast<int>(lines.size())) return;
            const auto& cur = lines[static_cast<std::size_t>(caretLine)];
            if (st.preferredX < 0) st.preferredX = ui.TextWidth(std::string_view(st.text).substr(cur.start, st.caret - cur.start), ty);
            const auto& L = lines[static_cast<std::size_t>(to)];
            std::size_t best = L.start;
            for (std::size_t i = L.start; i <= L.end; i = textedit::Next(st.text, i)) {
                if (ui.TextWidth(std::string_view(st.text).substr(L.start, i - L.start), ty) > st.preferredX + 0.5f) break;
                best = i;
                if (i == L.end) break;
            }
            st.caret = best;
            if (!c.in.shift) st.anchor = best;
        };
        const float keepX = st.preferredX;
        if (c.in.up) vertical(-1), c.in.up = false;
        if (c.in.down) vertical(+1), c.in.down = false;
        const float px = st.preferredX;
        EditOptions eo;
        eo.multiline = true;
        eo.maxChars = p.maxChars;
        out.changed = ApplyEdit(st, c.in, eo);
        if (!out.changed && px >= 0 && keepX != px) st.preferredX = px;
        if (out.changed) lines = detail::LayoutLines(ui, st.text, area.w, ty);
        caretLine = lineOf(st.caret);
    }
    ScopedOpacity fade(ui, p.disabled ? 0.5f : 1.0f);
    detail::FieldFrame(c, r, out.item, p.invalid);
    const int visible = std::max(1, static_cast<int>(area.h / ty.lineHeight));
    int first = static_cast<int>(st.scroll);
    if (caretLine < first) first = caretLine;
    if (caretLine >= first + visible) first = caretLine - visible + 1;
    st.scroll = static_cast<float>(first);
    if (st.text.empty()) {
        if (!p.placeholder.empty()) Paragraph(ui, area, p.placeholder, ty, t.mutedForeground, visible);
    }
    for (int i = first; i < static_cast<int>(lines.size()) && i < first + visible; ++i) {
        const auto& L = lines[static_cast<std::size_t>(i)];
        const float y = area.y + static_cast<float>(i - first) * ty.lineHeight;
        if (out.focused && st.HasSelection()) {
            const std::size_t a = std::max(L.start, st.SelStart()), b = std::min(L.end, st.SelEnd());
            if (b > a) {
                const float ax = ui.TextWidth(std::string_view(st.text).substr(L.start, a - L.start), ty);
                const float bx = ui.TextWidth(std::string_view(st.text).substr(L.start, b - L.start), ty);
                ui.FillRect({area.x + ax, y + 1, bx - ax, ty.lineHeight - 2}, Alpha(t.primary, 0.3f));
            }
        }
        ui.DrawText(std::string_view(st.text).substr(L.start, L.end - L.start), area.x, y, ty, t.foreground);
        if (out.focused && i == caretLine && detail::CaretOn(c)) {
            const float cx = ui.TextWidth(std::string_view(st.text).substr(L.start, std::min(st.caret, L.end) - L.start), ty);
            ui.FillRect({std::round(area.x + cx), y + 2, 1, ty.lineHeight - 4}, t.foreground);
        }
    }
    return out;
}

// ---- Tabs ------------------------------------------------------------------------------------------------------------
// TabsList: bg-muted h-9 rounded-lg p-[3px]; each trigger flex-1, rounded-md text-sm font-medium; the active one
// bg-background (dark: bg-input/30 with border-input) and a shadow. Focus selects (Radix's automatic activation), so
// Left / Right walk the tabs. `width` 0: fit the labels. Returns true on change.
inline bool Tabs(Ctx& c, std::string_view id, Vec2 pos, std::span<const std::string_view> tabs, int& selected,
                 float width = 0) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const Type ty = text::sm.Medium();
    const int n = static_cast<int>(tabs.size());
    std::vector<float> ws;
    float total = 0;
    for (const auto& s : tabs) ws.push_back(ui.TextWidth(s, ty) + 16), total += ws.back();
    if (width > 0)
        for (auto& w : ws) w = (width - 6) / static_cast<float>(n);
    else width = total + 6;
    const Rect list{pos.x, pos.y, std::round(width), 36};
    ui.RoundedRect(list, t.RadiusLg(), t.muted);
    bool changed = false;
    c.PushID(id);
    float x = list.x + 3;
    for (int i = 0; i < n; ++i) {
        const Rect r{std::round(x), list.y + 3, std::round(ws[static_cast<std::size_t>(i)]), 29};
        c.PushID(i);
        const ItemState s = c.Item(c.GetID("tab"), r);
        c.PopID();
        if ((s.activated || (s.focused && s.focusVisible)) && selected != i) selected = i, changed = true;
        const bool on = selected == i;
        if (on) {
            ui.Shadow(r, 1, 4, 0.10f);
            ui.RoundedRect(r, t.RadiusMd(), t.dark ? Mix(t.muted, t.input | 0xFFu, 0.12f) : t.background);
            if (t.dark) ui.RoundedBorder(r, t.RadiusMd(), t.input);
        }
        const Color fg = on ? t.foreground : (t.dark ? t.mutedForeground : t.foreground);
        ui.DrawText(tabs[static_cast<std::size_t>(i)], r.CenterX(), r.y + 4, ty, s.hovered && !on ? t.foreground : fg, Align::Center);
        if (s.focusVisible) FocusRing(ui, r, t.RadiusMd());
        x += ws[static_cast<std::size_t>(i)];
    }
    c.PopID();
    return changed;
}

// ---- Accordion -------------------------------------------------------------------------------------------------------
struct AccordionItem {
    std::string_view title;
    std::string_view content;
};
// Items with border-b; a trigger (py-4 text-sm font-medium, chevron-down turning up when open) and its content (pb-4
// text-sm). One item open at a time (`open` -1: none); Enter / Cross toggles. Lines appear as the item opens (no
// clipping in the engine). Returns the height used.
inline float Accordion(Ctx& c, std::string_view id, Rect r, std::span<const AccordionItem> items, int& open) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    c.PushID(id);
    float y = r.y;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& it = items[static_cast<std::size_t>(i)];
        const Rect trig{r.x, y, r.w, 52};
        c.PushID(i);
        const Id iid = c.GetID("trigger");
        const ItemState s = c.Item(iid, trig);
        c.PopID();
        if (s.activated) open = open == i ? -1 : i;
        const float k = c.Animate(iid, open == i ? 1.0f : 0.0f, 180);
        const float tw = ui.TextWidth(it.title, text::sm.Medium());
        Text(ui, {r.x, y + 16}, it.title, {text::sm.Medium(), t.foreground, Align::Left, r.w - 32});
        if (s.hovered) ui.FillRect({r.x, y + 34, std::min(tw, r.w - 32), 1}, t.foreground);
        ui.Icon(k > 0.5f ? "chevron-up" : "chevron-down", {r.Right() - 16, y, 16, 52}, 16, t.mutedForeground);
        if (s.focusVisible) FocusRing(ui, trig.Inset(-2, 4, -2, 4), t.RadiusMd());
        y += 52;
        if (k > 0) {
            const auto lines = WrapText(ui, it.content, r.w, text::sm);
            const float full = static_cast<float>(lines.size()) * 20 + 16;
            const float shown = full * anim::EaseOutCubic(k);
            ScopedOpacity fade(ui, k);
            for (std::size_t l = 0; l < lines.size(); ++l)
                if ((static_cast<float>(l) + 1) * 20 <= shown + 0.5f)
                    ui.DrawText(lines[l], r.x, y + static_cast<float>(l) * 20, text::sm, t.foreground);
            y += std::round(shown);
        }
        ui.FillRect({r.x, y, r.w, 1}, t.border);
        y += 1;
    }
    c.PopID();
    return y - r.y;
}

// ---- Collapsible -----------------------------------------------------------------------------------------------------
// A header row (text-sm font-semibold) with a ghost icon button (chevrons-up-down) that opens and closes it. The caller
// draws the content when `open`. Returns true when it toggled.
inline bool Collapsible(Ctx& c, std::string_view id, Rect header, std::string_view title, bool& open) {
    Ui& ui = c.ui;
    Text(ui, {header.x, std::round(header.CenterY() - 10)}, title, {text::sm.Medium(), ui.theme.foreground});
    ButtonProps b;
    b.variant = ButtonVariant::Ghost;
    b.size = ButtonSize::IconSm;
    b.icon = "chevrons-up-down";
    c.PushID(id);
    const bool hit = Button(c, Rect{header.Right() - 32, std::round(header.CenterY() - 16), 32, 32}, b, "toggle");
    c.PopID();
    if (hit) open = !open;
    return hit;
}

// ---- Pagination ------------------------------------------------------------------------------------------------------
// Previous, page numbers (the current one outlined), ellipses, Next, centred on pos.x. `page` is 0-based. Returns true on
// change.
inline bool Pagination(Ctx& c, std::string_view id, Vec2 center, int pages, int& page) {
    Ui& ui = c.ui;
    std::vector<int> nums;   // -1: ellipsis
    if (pages <= 7) {
        for (int i = 0; i < pages; ++i) nums.push_back(i);
    } else {
        nums.push_back(0);
        const int a = std::clamp(page - 1, 1, pages - 4), b = std::clamp(page + 1, 3, pages - 2);
        if (a > 1) nums.push_back(-1);
        for (int i = a; i <= b; ++i) nums.push_back(i);
        if (b < pages - 2) nums.push_back(-1);
        nums.push_back(pages - 1);
    }
    ButtonProps prev{ButtonVariant::Ghost, ButtonSize::Default, "Previous", "chevron-left"};
    ButtonProps next{ButtonVariant::Ghost, ButtonSize::Default, "Next"};
    const float pw = ButtonWidth(ui, prev), nw = ButtonWidth(ui, next) + 20;
    const float total = pw + nw + static_cast<float>(nums.size()) * 36 + static_cast<float>(nums.size() + 1) * 4;
    float x = std::round(center.x - total / 2);
    const float y = center.y;
    bool changed = false;
    c.PushID(id);
    prev.disabled = page <= 0;
    if (Button(c, Rect{x, y, pw, 36}, prev, "prev") && page > 0) --page, changed = true;
    x += pw + 4;
    for (std::size_t i = 0; i < nums.size(); ++i) {
        if (nums[i] < 0) {
            ui.Icon("more-horizontal", {x, y, 36, 36}, 16, ui.theme.foreground);
        } else {
            const std::string label = std::to_string(nums[i] + 1);
            ButtonProps b{nums[i] == page ? ButtonVariant::Outline : ButtonVariant::Ghost, ButtonSize::Icon, label};
            c.PushID(nums[i]);
            if (Button(c, Rect{x, y, 36, 36}, b, "page") && page != nums[i]) page = nums[i], changed = true;
            c.PopID();
        }
        x += 40;
    }
    next.disabled = page >= pages - 1;
    const Rect nr{x, y, nw, 36};
    const ItemState s = c.Item(c.GetID("next"), nr, kFocusable | (next.disabled ? kDisabled : 0u));
    next.focused = s.Highlight();
    next.pressed = s.held;
    next.label = {};
    Button(ui, nr, next);   // the frame; the label and chevron after it
    {
        ScopedOpacity fade(ui, next.disabled ? 0.5f : 1.0f);
        const Color fg = s.Highlight() ? ui.theme.accentForeground : ui.theme.foreground;
        ui.DrawText("Next", nr.x + 10, y + 8, text::sm.Medium(), fg);
        ui.Icon("chevron-right", {nr.Right() - 26, y, 16, 36}, 16, fg);
    }
    if (s.focusVisible) FocusRing(ui, nr, ui.theme.RadiusMd());
    if (s.activated && page < pages - 1) ++page, changed = true;
    c.PopID();
    return changed;
}

// ---- Breadcrumb ------------------------------------------------------------------------------------------------------
// Links (text-sm muted, hover foreground) separated by chevron-right, the last one the current page (foreground). An
// item "..." draws BreadcrumbEllipsis. Returns the index of the link activated, or -1.
inline int Breadcrumb(Ctx& c, std::string_view id, Vec2 pos, std::span<const std::string_view> items) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    int hit = -1;
    float x = pos.x;
    c.PushID(id);
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const std::string_view s = items[static_cast<std::size_t>(i)];
        const bool last = i + 1 == static_cast<int>(items.size());
        const bool ellipsis = s == "...";
        const float w = ellipsis ? 36 : ui.TextWidth(s, text::sm);
        const Rect r{x, pos.y, w, ellipsis ? 36.0f : 20.0f};
        const Rect hitR = ellipsis ? r : r.Inset(-2, -2);
        if (last) {
            ui.DrawText(s, x, pos.y, text::sm, t.foreground);
        } else {
            c.PushID(i);
            const ItemState st = c.Item(c.GetID("link"), hitR);
            c.PopID();
            if (st.activated) hit = i;
            if (ellipsis) ui.Icon("more-horizontal", {x, pos.y - 8, 36, 36}, 16, st.Highlight() ? t.foreground : t.mutedForeground);
            else ui.DrawText(s, x, pos.y, text::sm, st.Highlight() ? t.foreground : t.mutedForeground);
            if (st.focusVisible) FocusRing(ui, ellipsis ? Rect{x + 6, pos.y - 2, 24, 24} : hitR, t.RadiusSm());
        }
        x += w;
        if (!last) {
            ui.Icon("chevron-right", {x + 10, pos.y, 14, 20}, 14, t.mutedForeground);
            x += 34;
        }
    }
    c.PopID();
    return hit;
}

// ---- Item ------------------------------------------------------------------------------------------------------------
enum class ItemVariant { Default, Outline, Muted };
struct ItemProps {
    ItemVariant variant = ItemVariant::Outline;
    bool compact = false;               // size="sm": py-3 px-4 gap-2.5
    std::string_view icon;              // ItemMedia variant="icon": size-8 rounded-sm border bg-muted
    Texture image;                      // ItemMedia variant="image": size-10 rounded-sm
    std::string_view title, description;
    std::string_view action;            // an outline sm button label at the end
    bool chevron = false;               // a chevron-right at the end (a link item)
};
inline float ItemHeight(const ItemProps& p) {
    const float pad = p.compact ? 12.0f : 16.0f;
    const float textH = 20 + (p.description.empty() ? 0.0f : 24.0f);
    const float media = p.image.ok ? 40.0f : p.icon.empty() ? 0.0f : 32.0f;
    return 2 * pad + std::max({textH, media, p.action.empty() ? 0.0f : 32.0f});
}
// flex items-center rounded-md border text-sm gap-4 p-4: media, title (font-medium) and description (muted), actions.
// The whole item takes focus and activates. Returns its state.
inline ItemState Item(Ctx& c, std::string_view id, Rect r, const ItemProps& p) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    if (r.h <= 0) r.h = ItemHeight(p);
    const ItemState s = c.Item(c.GetID(id), r);
    const float rad = t.RadiusMd();
    if (p.variant == ItemVariant::Muted) ui.RoundedRect(r, rad, Alpha(t.muted, 0.5f));
    if (s.Highlight()) ui.RoundedRect(r, rad, Alpha(t.accent, 0.5f));
    if (p.variant == ItemVariant::Outline) ui.RoundedBorder(r, rad, t.border);
    const float pad = p.compact ? 16.0f : 16.0f, padY = p.compact ? 12.0f : 16.0f;
    Rect cnt = r.Inset(pad, padY, pad, padY);
    if (p.image.ok) {
        const Rect m = AlignIn(cnt.CutLeft(40), 40, 40, Align::Left, VAlign::Center);
        Image(ui, m, p.image, {t.RadiusSm(), t.background});
        cnt.CutLeft(p.compact ? 10.0f : 16.0f);
    } else if (!p.icon.empty()) {
        const Rect m = AlignIn(cnt.CutLeft(32), 32, 32, Align::Left, VAlign::Center);
        ui.RoundedRect(m, t.RadiusSm(), t.muted);
        ui.RoundedBorder(m, t.RadiusSm(), t.border);
        ui.Icon(p.icon, m, 16, t.foreground);
        cnt.CutLeft(p.compact ? 10.0f : 16.0f);
    }
    if (p.chevron) {
        ui.Icon("chevron-right", cnt.CutRight(16), 16, t.foreground);
        cnt.CutRight(16);
    }
    if (!p.action.empty()) {
        ButtonProps b{ButtonVariant::Outline, ButtonSize::Sm, p.action};
        const float w = ButtonWidth(ui, b);
        Button(ui, AlignIn(cnt.CutRight(w), w, 32, Align::Left, VAlign::Center), b);
        cnt.CutRight(16);
    }
    const float textH = 20 + (p.description.empty() ? 0.0f : 24.0f);
    float y = std::round(cnt.CenterY() - textH / 2);
    Text(ui, {cnt.x, y}, p.title, {text::sm.Medium(), t.foreground, Align::Left, cnt.w});
    if (!p.description.empty()) MutedText(ui, {cnt.x, y + 24}, p.description, {text::sm, 0, Align::Left, cnt.w});
    if (s.focusVisible) FocusRing(ui, r, rad);
    return s;
}

// ---- Carousel --------------------------------------------------------------------------------------------------------
struct CarouselProps {
    int perView = 1;                // slides shown at once
    float gap = 16;
    bool arrows = true;             // the outline round prev / next buttons outside the viewport (-left-12, -right-12)
    bool dots = false;
};
// Slides side by side in `viewport`, `index` the first shown. Left / Right on the focused viewport (or the arrows)
// move it; the slides cross-fade (the engine cannot clip a sliding strip). draw(ui, rect, i) draws slide i. Returns
// true on change.
inline bool Carousel(Ctx& c, std::string_view id, Rect viewport, int count, int& index,
                     const std::function<void(Ui&, Rect, int)>& draw, const CarouselProps& p = {}) {
    Ui& ui = c.ui;
    c.PushID(id);
    const int last = std::max(0, count - p.perView);
    const Id vid = c.GetID("viewport");
    const ItemState s = c.Item(vid, viewport, kFocusable | kWantsLeftRight);
    const int before = index;
    if (s.focused) {
        if (c.in.left) --index, c.in.left = false;
        if (c.in.right) ++index, c.in.right = false;
    }
    if (p.arrows) {
        ButtonProps b{ButtonVariant::Outline, ButtonSize::IconSm, {}, "chevron-left"};
        b.round = true;
        b.disabled = index <= 0;
        if (Button(c, Rect{viewport.x - 48, std::round(viewport.CenterY() - 16), 32, 32}, b, "prev")) --index;
        b.icon = "chevron-right";
        b.disabled = index >= last;
        if (Button(c, Rect{viewport.Right() + 16, std::round(viewport.CenterY() - 16), 32, 32}, b, "next")) ++index;
    }
    index = std::clamp(index, 0, last);
    const float pos = c.Animate(vid ^ 0x27d4eb2du, static_cast<float>(index), 200);
    const float frac = pos - std::floor(pos);
    const int base = static_cast<int>(std::floor(pos));
    const float w = (viewport.w - p.gap * static_cast<float>(p.perView - 1)) / static_cast<float>(p.perView);
    auto drawSet = [&](int first, float alpha) {
        if (alpha <= 0.01f) return;
        ScopedOpacity fade(ui, alpha);
        for (int i = 0; i < p.perView && first + i < count; ++i)
            draw(ui, {std::round(viewport.x + static_cast<float>(i) * (w + p.gap)), viewport.y, std::round(w), viewport.h}, first + i);
    };
    drawSet(base, 1 - frac);
    if (frac > 0) drawSet(base + 1, frac);
    if (p.dots) {
        const float dx = 12, x0 = viewport.CenterX() - dx * static_cast<float>(last) / 2;
        for (int i = 0; i <= last; ++i)
            ui.Disc({x0 + dx * static_cast<float>(i), viewport.Bottom() + 16}, 6,
                    i == index ? ui.theme.foreground : Alpha(ui.theme.mutedForeground, 0.5f));
    }
    if (s.focusVisible) FocusRing(ui, viewport, ui.theme.RadiusLg());
    c.PopID();
    return index != before;
}

// ---- Resizable -------------------------------------------------------------------------------------------------------
struct ResizableProps {
    bool vertical = false;          // panels stacked (the handle is horizontal)
    float min = 0.15f, max = 0.85f; // the first panel's share
    bool withHandle = true;         // the grip (h-4 w-3 rounded-xs border bg-border)
    bool border = true;             // rounded-lg border round the group
};
struct ResizableResult {
    Rect first, second;
    ItemState handle;
    bool changed = false;
};
// Two panels split at `split` (0..1) with a handle between. Without a pointer the handle is a focusable item: Left /
// Right (Up / Down when vertical) move it by 5 %, Home / End to the limits; a pointer drags it.
inline ResizableResult Resizable(Ctx& c, std::string_view id, Rect r, float& split, const ResizableProps& p = {}) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    ResizableResult out;
    const float total = p.vertical ? r.h : r.w;
    const float at = std::round(total * split);
    const Rect handle = p.vertical ? Rect{r.x, r.y + at - 4, r.w, 9} : Rect{r.x + at - 4, r.y, 9, r.h};
    const Id hid = c.GetID(id);
    out.handle = c.Item(hid, handle, kFocusable | kWantsPage | (p.vertical ? kWantsUpDown : kWantsLeftRight));
    const float before = split;
    if (out.handle.focused) {
        bool& dec = p.vertical ? c.in.up : c.in.left;
        bool& inc = p.vertical ? c.in.down : c.in.right;
        if (dec) split -= 0.05f, dec = false;
        if (inc) split += 0.05f, inc = false;
        if (c.in.home) split = p.min, c.in.home = false;
        if (c.in.end) split = p.max, c.in.end = false;
    }
    if (c.PointerHeld(hid)) split = ((p.vertical ? c.in.mouse.y - r.y : c.in.mouse.x - r.x) / total);
    split = detail::Clamp(split, p.min, p.max);
    out.changed = split != before;
    const float cut = std::round(total * split);
    out.first = p.vertical ? Rect{r.x, r.y, r.w, cut} : Rect{r.x, r.y, cut, r.h};
    out.second = p.vertical ? Rect{r.x, r.y + cut + 1, r.w, r.h - cut - 1} : Rect{r.x + cut + 1, r.y, r.w - cut - 1, r.h};
    if (p.border) ui.RoundedBorder(r, t.RadiusLg(), t.border);
    const Color line = out.handle.Highlight() || c.PointerHeld(hid) ? t.ring : t.border;
    if (out.handle.focusVisible) {   // ring-[3px] ring-ring/50 along the handle
        const Color halo = Alpha(t.ring, 0.5f);
        if (p.vertical) ui.FillRect({r.x + 1, r.y + cut - 1, r.w - 2, 3}, halo);
        else ui.FillRect({r.x + cut - 1, r.y + 1, 3, r.h - 2}, halo);
    }
    if (p.vertical) ui.FillRect({r.x + 1, r.y + cut, r.w - 2, 1}, line);
    else ui.FillRect({r.x + cut, r.y + 1, 1, r.h - 2}, line);
    if (p.withHandle) {
        const Rect g = p.vertical ? Rect{std::round(r.CenterX() - 8), r.y + cut - 6, 16, 12}
                                  : Rect{r.x + cut - 6, std::round(r.CenterY() - 8), 12, 16};
        ui.RoundedRect(g, 2, t.dark ? Mix(t.background, 0xFFFFFFFFu, 0.1f) : t.border);
        ui.RoundedBorder(g, 2, t.border);
        ui.Icon("grip-vertical", g, 10, t.foreground);
        if (out.handle.focusVisible) ui.RoundedBorder(g, 2, t.ring);
    }
    return out;
}

// ---- Scroll Area -----------------------------------------------------------------------------------------------------
struct ScrollState {
    int top = 0;        // first row shown
    int cursor = 0;     // the highlighted row
};
// A list of `count` rows of rowH in r, scrolled by whole rows (the engine cannot clip: only rows that fit are drawn,
// the rest are culled). The focused list takes Up / Down / Page Up / Down / Home / End (and gives Up / Down back at its
// ends); the wheel scrolls. A thin scrollbar shows when it overflows. draw(ui, rowRect, i, isCursor). Returns the row
// activated, or -1.
inline int ScrollArea(Ctx& c, std::string_view id, Rect r, int count, float rowH, ScrollState& st,
                      const std::function<void(Ui&, Rect, int, bool)>& draw) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const int visible = std::max(1, static_cast<int>(r.h / rowH));
    std::uint32_t flags = kFocusable | kWantsPage;
    if (st.cursor > 0) flags |= kWantsUp;
    if (st.cursor < count - 1) flags |= kWantsDown;
    const ItemState s = c.Item(c.GetID(id), r, flags);
    if (s.focused) {
        if (c.in.up) --st.cursor, c.in.up = false;
        if (c.in.down) ++st.cursor, c.in.down = false;
        if (c.in.pageUp) st.cursor -= visible, c.in.pageUp = false;
        if (c.in.pageDown) st.cursor += visible, c.in.pageDown = false;
        if (c.in.home) st.cursor = 0, c.in.home = false;
        if (c.in.end) st.cursor = count - 1, c.in.end = false;
    }
    if (s.hovered && c.in.wheel != 0) st.top -= static_cast<int>(c.in.wheel * 3);
    st.cursor = std::clamp(st.cursor, 0, std::max(0, count - 1));
    if (s.focused) {
        if (st.cursor < st.top) st.top = st.cursor;
        if (st.cursor >= st.top + visible) st.top = st.cursor - visible + 1;
    }
    st.top = std::clamp(st.top, 0, std::max(0, count - visible));
    int hovered = -1;
    for (int i = st.top; i < std::min(count, st.top + visible); ++i) {
        const Rect row{r.x, r.y + static_cast<float>(i - st.top) * rowH, r.w - (count > visible ? 10.0f : 0.0f), rowH};
        if (c.in.hasMouse && s.hovered && row.Contains(c.in.mouse)) hovered = i;
        draw(ui, row, i, (s.focused && i == st.cursor) || hovered == i);
    }
    if (count > visible) {
        const float trackH = r.h - 2, thumbH = std::max(20.0f, trackH * static_cast<float>(visible) / static_cast<float>(count));
        const float y = r.y + 1 + (trackH - thumbH) * static_cast<float>(st.top) / static_cast<float>(count - visible);
        ui.RoundedRect({r.Right() - 8, std::round(y), 6, std::round(thumbH)}, 3, t.border);
    }
    if (s.focusVisible) FocusRing(ui, r, t.RadiusMd());
    if (s.activated) return hovered >= 0 ? hovered : st.cursor;
    return -1;
}

// ---- Sidebar ---------------------------------------------------------------------------------------------------------
struct SidebarItem {
    std::string_view icon, label;
    std::string_view badge;             // SidebarMenuBadge (a count)
};
struct SidebarGroup {
    std::string_view label;             // SidebarGroupLabel (text-xs font-medium, sidebar-foreground/70)
    std::span<const SidebarItem> items;
};
struct SidebarProps {
    std::string_view title, subtitle;   // the header's SidebarMenuButton size="lg" (a logo tile and two lines)
    std::string_view logoIcon = "gamepad";
    std::span<const SidebarGroup> groups;
    std::string_view userName, userDetail; // the footer (avatar, name, detail, chevrons-up-down)
    bool collapsed = false;             // collapsible="icon": 48 px wide, icons only
};
inline constexpr float kSidebarWidth = 256, kSidebarIconWidth = 48;
// bg-sidebar border-r; items h-8 rounded-md p-2 gap-2 text-sm, the active one bg-sidebar-accent font-medium. Each item
// takes focus. `active` is the flat index of the current item. Returns the index activated, or -1.
inline int Sidebar(Ctx& c, std::string_view id, Rect r, const SidebarProps& p, int& active) {
    Ui& ui = c.ui;
    const Theme& t = ui.theme;
    const Color bg = t.dark ? t.card : Mix(t.background, t.muted, 0.6f);
    ui.FillRect(r, bg);
    ui.FillRect({r.Right() - 1, r.y, 1, r.h}, t.border);
    const bool icons = p.collapsed;
    const float pad = 8;
    Rect body = r.Inset(pad, pad, pad + 1, pad);
    int hit = -1, flat = 0;
    c.PushID(id);
    // Header.
    {
        const Rect h = body.CutTop(48);
        const Rect logo{h.x + (icons ? 0 : 8), std::round(h.CenterY() - 16), 32, 32};
        ui.RoundedRect(logo, t.RadiusLg(), t.primary);
        ui.Icon(p.logoIcon, logo, 16, t.primaryForeground);
        if (!icons) {
            Text(ui, {logo.Right() + 8, h.y + 5}, p.title, {text::sm.Medium(), t.foreground, Align::Left, h.Right() - logo.Right() - 16});
            Text(ui, {logo.Right() + 8, h.y + 23}, p.subtitle, {text::xs, t.mutedForeground, Align::Left, h.Right() - logo.Right() - 16});
        }
        body.CutTop(8);
    }
    // Footer.
    Rect foot{};
    if (!p.userName.empty()) foot = body.CutBottom(48);
    for (const auto& g : p.groups) {
        if (!g.label.empty()) {
            const Rect l = body.CutTop(32);
            if (!icons) ui.DrawText(g.label, l.x + 8, l.y + 8, text::xs.Medium(), Alpha(t.foreground, 0.7f));
            else ui.FillRect({l.x + 8, l.CenterY(), l.w - 16, 1}, t.border);
        }
        for (const auto& it : g.items) {
            const Rect row = body.CutTop(32);
            body.CutTop(4);
            c.PushID(flat);
            const ItemState s = c.Item(c.GetID("item"), row);
            c.PopID();
            if (s.activated) hit = flat, active = flat;
            const bool on = active == flat;
            if (on || s.Highlight()) ui.RoundedRect(row, t.RadiusMd(), on ? t.accent : Alpha(t.accent, 0.7f));
            const Color fg = on || s.Highlight() ? t.accentForeground : t.foreground;
            ui.Icon(it.icon, {row.x + 8, row.y, 16, row.h}, 16, fg);
            if (!icons) {
                Text(ui, {row.x + 32, row.y + 6}, it.label, {on ? text::sm.Medium() : text::sm, fg, Align::Left, row.w - 72});
                if (!it.badge.empty()) Text(ui, {row.Right() - 8, row.y + 8}, it.badge, {text::xs.Medium(), fg, Align::Right});
            }
            if (s.focusVisible) FocusRing(ui, row, t.RadiusMd());
            ++flat;
        }
        body.CutTop(8);
    }
    if (foot.h > 0) {
        c.PushID("footer");
        const ItemState s = c.Item(c.GetID("user"), foot);
        c.PopID();
        if (s.Highlight()) ui.RoundedRect(foot, t.RadiusMd(), Alpha(t.accent, 0.7f));
        const Vec2 av{foot.x + (icons ? 0 : 8), std::round(foot.CenterY() - 16)};
        std::string initials;
        for (std::size_t i = 0; i < p.userName.size(); ++i)
            if (i == 0 || p.userName[i - 1] == ' ') initials += p.userName[i];
        Avatar(ui, av, {}, {32, initials, bg, false});
        if (!icons) {
            Text(ui, {av.x + 40, foot.y + 5}, p.userName, {text::sm.Medium(), t.foreground, Align::Left, foot.w - 80});
            Text(ui, {av.x + 40, foot.y + 23}, p.userDetail, {text::xs, t.mutedForeground, Align::Left, foot.w - 80});
            ui.Icon("chevrons-up-down", {foot.Right() - 24, foot.y, 16, foot.h}, 16, t.foreground);
        }
        if (s.focusVisible) FocusRing(ui, foot, t.RadiusMd());
    }
    c.PopID();
    return hit;
}

}  // namespace shadcn_vi
