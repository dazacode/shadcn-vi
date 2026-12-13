// shadcn-vi display components: the ones that show things and take no input (Alert, Aspect Ratio, Avatar, Card
// sections, Empty, Field, Label, Skeleton, Spinner, Table) and the text helpers the others share.
#pragma once
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "components.hpp"

namespace shadcn_vi {

// ---- wrapped text ----------------------------------------------------------------------------------------------------
// Splits s into lines no wider than `width` at spaces (and at '\n'). A word wider than a line is cut with an ellipsis.
// Text with no spaces (Chinese, Japanese) is one word: it truncates rather than wraps.
inline std::vector<std::string> WrapText(Ui& ui, std::string_view s, float width, Type t) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= s.size()) {
        const std::size_t nl = s.find('\n', start);
        const std::string_view para = s.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
        std::string line;
        std::size_t i = 0;
        while (i <= para.size()) {
            std::size_t j = para.find(' ', i);
            if (j == std::string_view::npos) j = para.size();
            const std::string_view word = para.substr(i, j - i);
            std::string trial = line.empty() ? std::string(word) : line + " " + std::string(word);
            if (ui.TextWidth(trial, t) <= width || line.empty()) {
                line = ui.TextWidth(trial, t) <= width ? trial : ui.Truncate(trial, width, t);
            } else {
                lines.push_back(line);
                line = ui.TextWidth(word, t) <= width ? std::string(word) : ui.Truncate(word, width, t);
            }
            i = j + 1;
        }
        lines.push_back(line);
        if (nl == std::string_view::npos) break;
        start = nl + 1;
    }
    return lines;
}
// Height of s wrapped to width.
inline float ParagraphHeight(Ui& ui, std::string_view s, float width, Type t) {
    return s.empty() ? 0 : static_cast<float>(WrapText(ui, s, width, t).size()) * t.lineHeight;
}
// Draws s wrapped into r.w from r's top (at most maxLines lines; 0: all). Returns the rect used.
inline Rect Paragraph(Ui& ui, Rect r, std::string_view s, Type t, Color c, int maxLines = 0, Align a = Align::Left) {
    auto lines = WrapText(ui, s, r.w, t);
    if (maxLines > 0 && static_cast<int>(lines.size()) > maxLines) {
        lines.resize(static_cast<std::size_t>(maxLines));
        lines.back() = ui.Truncate(lines.back() + "...", r.w, t);
    }
    float y = r.y;
    const float x = a == Align::Left ? r.x : a == Align::Center ? r.CenterX() : r.Right();
    for (const auto& l : lines) {
        ui.DrawText(l, x, y, t, c, a);
        y += t.lineHeight;
    }
    return {r.x, r.y, r.w, y - r.y};
}

// ---- Label -----------------------------------------------------------------------------------------------------------
// text-sm font-medium leading-none (a 14 px line). Disabled: opacity-50.
inline Rect Label(Ui& ui, Vec2 pos, std::string_view s, bool disabled = false) {
    ScopedOpacity fade(ui, disabled ? 0.5f : 1.0f);
    return Text(ui, pos, s, {text::sm.Medium().Leading(14)});
}

// ---- Card sections ---------------------------------------------------------------------------------------------------
// Card: flex-col gap-6 py-6, sections px-6. CardHeader draws the title (leading-none font-semibold) and description
// (text-sm muted) at the top of `body` and cuts them off it (and the gap). Lay out with body = card.Inset(24).
inline void CardHeader(Ui& ui, Rect& body, std::string_view title, std::string_view description = {}) {
    Text(ui, {body.x, body.y}, title, {text::base.Medium().Leading(16), ui.theme.cardForeground, Align::Left, body.w});
    float h = 16;
    if (!description.empty()) {
        const Rect d = Paragraph(ui, {body.x, body.y + 22, body.w, 0}, description, text::sm, ui.theme.mutedForeground);
        h = 22 + d.h;
    }
    body.CutTop(h + 24);
}
inline float CardHeaderHeight(Ui& ui, float width, std::string_view description = {}) {
    return 16 + (description.empty() ? 0 : 6 + ParagraphHeight(ui, description, width, text::sm)) + 24;
}

// ---- Alert -----------------------------------------------------------------------------------------------------------
enum class AlertVariant { Default, Destructive };
struct AlertProps {
    AlertVariant variant = AlertVariant::Default;
    std::string_view icon;          // a Lucide name; empty: none
    std::string_view title;
    std::string_view description;
};
inline float AlertHeight(Ui& ui, float width, const AlertProps& p) {
    const float textW = width - 32 - (p.icon.empty() ? 0 : 28);
    float h = 24;
    if (!p.title.empty()) h += 20;
    if (!p.description.empty()) h += (p.title.empty() ? 0 : 2) + ParagraphHeight(ui, p.description, textW, text::sm);
    return h;
}
// rounded-lg border bg-card px-4 py-3 text-sm; icon 16 px in the first column, gap-x-3.
inline Rect Alert(Ui& ui, Rect r, const AlertProps& p) {
    const Theme& t = ui.theme;
    if (r.h <= 0) r.h = AlertHeight(ui, r.w, p);
    ui.RoundedRect(r, t.RadiusLg(), Alpha(t.card, t.surfaceOpacity));
    ui.RoundedBorder(r, t.RadiusLg(), t.border);
    const bool bad = p.variant == AlertVariant::Destructive;
    const Color titleC = bad ? t.destructive : t.cardForeground;
    const Color descC = bad ? Alpha(t.destructive, 0.9f) : t.mutedForeground;
    Rect c = r.Inset(16, 12, 16, 12);
    if (!p.icon.empty()) {
        ui.Icon(p.icon, {c.x, c.y + 2, 16, 16}, 16, titleC);
        c.CutLeft(28);
    }
    float y = c.y;
    if (!p.title.empty()) {
        Text(ui, {c.x, y}, p.title, {text::sm.Medium(), titleC, Align::Left, c.w});
        y += 22;
    }
    if (!p.description.empty()) Paragraph(ui, {c.x, y, c.w, 0}, p.description, text::sm, descC);
    return r;
}

// ---- Aspect Ratio ----------------------------------------------------------------------------------------------------
// The largest rect of width / height = ratio inside outer, centred.
inline Rect AspectRatio(Rect outer, float ratio) {
    float w = outer.w, h = ratio > 0 ? outer.w / ratio : outer.h;
    if (h > outer.h) h = outer.h, w = outer.h * ratio;
    return CenterIn(outer, std::round(w), std::round(h));
}

// ---- Avatar ----------------------------------------------------------------------------------------------------------
struct AvatarProps {
    float size = 32;                // size-8
    std::string_view fallback;      // initials when there is no image ("CN")
    Color behind = 0;               // the colour behind it (its corners are painted in it); 0: theme.background
    bool rounded = true;            // false: rounded-lg
};
// rounded-full; AvatarFallback: bg-muted with the initials (text-sm).
inline Rect Avatar(Ui& ui, Vec2 pos, Texture image, const AvatarProps& p = {}) {
    const Rect r{pos.x, pos.y, p.size, p.size};
    const float rad = p.rounded ? p.size / 2 : ui.theme.RadiusLg();
    if (image.ok) {
        ui.DrawImage(image, r);
        ui.CornerMask(r, rad, p.behind ? p.behind : ui.theme.background);
    } else {
        ui.RoundedRect(r, rad, ui.theme.muted);
        const Type ty = p.size >= 40 ? text::base : p.size <= 24 ? text::xs : text::sm;
        ui.DrawText(p.fallback, r.CenterX(), std::round(r.CenterY() - ty.lineHeight / 2), ty, ui.theme.foreground,
                    Align::Center);
    }
    return r;
}
struct AvatarItem {
    Texture image;
    std::string_view fallback;
};
// -space-x-2 with ring-2 ring-background round each. `more` > 0 adds a "+N" avatar.
inline Rect AvatarGroup(Ui& ui, Vec2 pos, std::span<const AvatarItem> items, float size = 32, int more = 0) {
    float x = pos.x;
    const Color bg = ui.theme.background;
    std::string plus;
    const std::size_t n = items.size() + (more > 0 ? 1 : 0);
    for (std::size_t i = 0; i < n; ++i) {
        ui.Disc({x + size / 2, pos.y + size / 2}, size + 4, bg);
        if (i < items.size()) Avatar(ui, {x, pos.y}, items[i].image, {size, items[i].fallback, bg});
        else {
            plus = "+" + std::to_string(more);
            Avatar(ui, {x, pos.y}, {}, {size, plus, bg});
        }
        x += size - 8;
    }
    return {pos.x, pos.y, x + 8 - pos.x, size};
}

// ---- Skeleton --------------------------------------------------------------------------------------------------------
// bg-accent animate-pulse rounded-md, plus a soft highlight sweeping across (timeMs drives both).
inline Rect Skeleton(Ui& ui, Rect r, double timeMs, float radius = -1) {
    const Theme& t = ui.theme;
    const float rad = radius < 0 ? t.RadiusMd() : radius;
    const float pulse = 0.5f + 0.5f * std::cos(static_cast<float>(std::fmod(timeMs, 2000.0) / 2000.0) * 6.2831853f);
    const Color base = Mix(t.accent, t.background, 0.25f * (1 - pulse));
    ui.RoundedRect(r, rad, base);
    // The sweep: 4 px columns inside the straight part of the shape (never over the rounded ends).
    const float inner = std::min(rad, r.h / 2);
    const float x0 = r.x + inner, x1 = r.Right() - inner, band = std::max(80.0f, r.w * 0.35f);
    const float phase = static_cast<float>(std::fmod(timeMs, 1600.0) / 1600.0);
    const float cx = r.x - band + (r.w + 2 * band) * phase;
    for (float x = std::max(x0, cx - band / 2); x < std::min(x1, cx + band / 2); x += 4) {
        const float d = std::fabs(x + 2 - cx) / (band / 2);
        const float fade = band * 0.45f;   // fades out well before the ends, so no edge shows
        const float edge = std::min({1.0f, (x - x0) / fade, (x1 - x - 4) / fade});
        const float a = 0.06f * (1 - d * d) * std::max(0.0f, edge);
        if (a > 0) ui.FillRect({x, r.y, std::min(4.0f, x1 - x), r.h}, Alpha(t.foreground, a));
    }
    return r;
}

// ---- Spinner ---------------------------------------------------------------------------------------------------------
// Eight dots round a circle, the bright one turning (the engine cannot rotate Lucide's loader). size-4 by default.
inline Rect Spinner(Ui& ui, Vec2 center, double timeMs, float size = 16, Color c = 0) {
    if (!c) c = ui.theme.foreground;
    const float dot = std::max(2.0f, size * 0.2f), rad = (size - dot) / 2;
    const float head = static_cast<float>(std::fmod(timeMs, 800.0) / 800.0) * 8;
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * 0.785398f - 1.570796f;
        float behind = head - static_cast<float>(i);
        if (behind < 0) behind += 8;
        const float alpha = 0.2f + 0.8f * std::max(0.0f, 1 - behind / 6);
        ui.Disc({center.x + rad * std::cos(a), center.y + rad * std::sin(a)}, dot, Alpha(c, alpha));
    }
    return {center.x - size / 2, center.y - size / 2, size, size};
}

// ---- Empty -----------------------------------------------------------------------------------------------------------
struct EmptyProps {
    std::string_view icon = "inbox";    // EmptyMedia variant="icon": size-10 rounded-lg bg-muted
    std::string_view title;
    std::string_view description;
    bool dashed = true;                 // border-dashed
    float actionsHeight = 0;            // room under the text for the caller's buttons
};
// A 1 px dashed border (border-dashed): 4 px dashes, 4 px gaps, solid rounded corners.
inline void DashedBorder(Ui& ui, Rect r, float radius, Color c) {
    r = ui.Snap(r);
    const float rad = Ui::CornerRadius(radius, r);
    auto dashes = [&](float x, float y, float len, bool vertical) {
        for (float s = 0; s < len; s += 8) {
            const float l = std::min(4.0f, len - s);
            ui.FillRect(vertical ? Rect{x, y + s, 1, l} : Rect{x + s, y, l, 1}, c);
        }
    };
    dashes(r.x + rad + 2, r.y, r.w - 2 * rad - 4, false);
    dashes(r.x + rad + 2, r.Bottom() - 1, r.w - 2 * rad - 4, false);
    dashes(r.x, r.y + rad + 2, r.h - 2 * rad - 4, true);
    dashes(r.Right() - 1, r.y + rad + 2, r.h - 2 * rad - 4, true);
    ui.CornerRing(r, rad, c);
}
inline float EmptyHeight(Ui& ui, float width, const EmptyProps& p) {
    const float tw = std::min(width - 48, 384.0f);
    return 48 + 40 + 16 + 28 + 8 + ParagraphHeight(ui, p.description, tw, text::sm) +
           (p.actionsHeight > 0 ? 24 + p.actionsHeight : 0) + 48;
}
// Centred in r: the icon tile, title (text-lg font-medium), description (text-sm muted, max-w-sm). Returns the rect
// for the actions (actionsHeight tall, full inner width).
inline Rect Empty(Ui& ui, Rect r, const EmptyProps& p) {
    const Theme& t = ui.theme;
    if (p.dashed) DashedBorder(ui, r, t.RadiusLg(), t.border);
    const float tw = std::min(r.w - 48, 384.0f);
    const float descH = ParagraphHeight(ui, p.description, tw, text::sm);
    const float total = 40 + 16 + 28 + 8 + descH + (p.actionsHeight > 0 ? 24 + p.actionsHeight : 0);
    float y = std::round(r.CenterY() - total / 2);
    if (!p.icon.empty()) {
        const Rect tile{std::round(r.CenterX() - 20), y, 40, 40};
        ui.RoundedRect(tile, t.RadiusLg(), t.muted);
        ui.Icon(p.icon, tile, 24, t.foreground);
    }
    y += 56;
    Text(ui, {r.CenterX(), y}, p.title, {text::lg.Medium(), t.foreground, Align::Center, r.w - 48});
    y += 36;
    Paragraph(ui, {std::round(r.CenterX() - tw / 2), y, tw, 0}, p.description, text::sm, t.mutedForeground, 0, Align::Center);
    y += descH + 24;
    return {r.x + 24, y, r.w - 48, p.actionsHeight};
}

// ---- Field -----------------------------------------------------------------------------------------------------------
struct FieldProps {
    std::string_view label;
    std::string_view description;   // text-sm muted, under the control
    std::string_view error;         // text-sm text-destructive (replaces the description)
    bool disabled = false;
};
inline float FieldHeight(Ui& ui, float width, float controlH, const FieldProps& p) {
    float h = controlH;
    if (!p.label.empty()) h += 14 + 12;
    const std::string_view under = p.error.empty() ? p.description : p.error;
    if (!under.empty()) h += 12 + ParagraphHeight(ui, under, width, text::sm);
    return h;
}
// Field (flex-col gap-3): the label, then the control's rect (returned; the caller draws the control in it), then the
// description or error.
inline Rect Field(Ui& ui, Column& col, float controlH, const FieldProps& p) {
    const Theme& t = ui.theme;
    if (!p.label.empty()) {
        const Rect l = col.Next(14);
        ScopedOpacity fade(ui, p.disabled ? 0.5f : 1.0f);
        Text(ui, {l.x, l.y}, p.label, {text::sm.Medium().Leading(14), p.error.empty() ? t.foreground : t.destructive});
    }
    const Rect control = col.Next(controlH);
    const std::string_view under = p.error.empty() ? p.description : p.error;
    if (!under.empty()) {
        const float h = ParagraphHeight(ui, under, col.w, text::sm);
        const Rect d = col.Next(h);
        Paragraph(ui, d, under, text::sm, p.error.empty() ? t.mutedForeground : t.destructive);
    }
    return control;
}
// FieldSet's legend (text-base font-medium) and description; returns the height used.
inline float FieldLegend(Ui& ui, Rect r, std::string_view legend, std::string_view description = {}) {
    Text(ui, {r.x, r.y}, legend, {text::base.Medium(), ui.theme.foreground, Align::Left, r.w});
    if (description.empty()) return 24;
    const Rect d = Paragraph(ui, {r.x, r.y + 28, r.w, 0}, description, text::sm, ui.theme.mutedForeground);
    return 28 + d.h;
}
// FieldSeparator: a line with optional centred text on bg.
inline void FieldSeparator(Ui& ui, Rect r, std::string_view label = {}, Color bg = 0) {
    const float y = std::round(r.CenterY());
    ui.FillRect({r.x, y, r.w, 1}, ui.theme.border);
    if (label.empty()) return;
    const float w = ui.TextWidth(label, text::sm) + 16;
    ui.FillRect({std::round(r.CenterX() - w / 2), y - 10, w, 20}, bg ? bg : ui.theme.background);
    ui.DrawText(label, r.CenterX(), y - 10, text::sm, ui.theme.mutedForeground, Align::Center);
}

// ---- Table -----------------------------------------------------------------------------------------------------------
struct TableColumn {
    std::string_view header;
    float width = 0;                // 0: share what is left
    Align align = Align::Left;
};
struct TableProps {
    std::span<const TableColumn> columns;
    std::span<const std::vector<std::string>> rows;
    std::span<const std::string> footer;    // empty: none (TableFooter: bg-muted/50 font-medium)
    std::string_view caption;               // under the table, muted
    int highlight = -1;                     // a row in hover:bg-muted/50
    int selected = -1;                      // data-[state=selected]:bg-muted
    int firstRow = 0, maxRows = 0;          // a window of rows (0: all)
    std::span<const int> order;             // a row order (sorting); empty: as given
};
inline constexpr float kTableHeaderH = 40, kTableRowH = 37;
// Column x positions and widths for r.w.
inline std::vector<Rect> TableColumns(Rect r, std::span<const TableColumn> cols) {
    float fixed = 0;
    int flex = 0;
    for (const auto& c : cols) c.width > 0 ? fixed += c.width : ++flex;
    const float share = flex ? std::max(0.0f, (r.w - fixed) / static_cast<float>(flex)) : 0;
    std::vector<Rect> out;
    float x = r.x;
    for (const auto& c : cols) {
        const float w = c.width > 0 ? c.width : share;
        out.push_back({x, r.y, w, r.h});
        x += w;
    }
    return out;
}
inline float TableCellX(Rect col, Align a) {
    return a == Align::Left ? col.x + 8 : a == Align::Center ? col.CenterX() : col.Right() - 8;
}
// The plain Table: header (h-10, font-medium), rows (p-2, border-b, text-sm), optional footer and caption.
inline Rect Table(Ui& ui, Rect r, const TableProps& p) {
    const Theme& t = ui.theme;
    const auto cols = TableColumns(r, p.columns);
    float y = r.y;
    for (std::size_t c = 0; c < cols.size(); ++c)
        Text(ui, {TableCellX(cols[c], p.columns[c].align), y + 10}, p.columns[c].header,
             {text::sm.Medium(), t.foreground, p.columns[c].align, cols[c].w - 16});
    y += kTableHeaderH;
    ui.FillRect({r.x, y - 1, r.w, 1}, t.border);
    const int n = static_cast<int>(p.rows.size());
    const int last = p.maxRows > 0 ? std::min(n, p.firstRow + p.maxRows) : n;
    for (int i = p.firstRow; i < last; ++i) {
        const int row = p.order.empty() ? i : p.order[static_cast<std::size_t>(i)];
        const Rect rr{r.x, y, r.w, kTableRowH};
        if (row == p.selected) ui.FillRect(rr.Inset(0, 0, 0, 1), t.muted);
        else if (row == p.highlight) ui.FillRect(rr.Inset(0, 0, 0, 1), Alpha(t.muted, 0.5f));
        const auto& cells = p.rows[static_cast<std::size_t>(row)];
        for (std::size_t c = 0; c < cols.size() && c < cells.size(); ++c)
            Text(ui, {TableCellX(cols[c], p.columns[c].align), y + 8}, cells[c],
                 {text::sm, t.foreground, p.columns[c].align, cols[c].w - 16});
        y += kTableRowH;
        if (i + 1 < last || !p.footer.empty()) ui.FillRect({r.x, y - 1, r.w, 1}, t.border);
    }
    if (!p.footer.empty()) {
        ui.FillRect({r.x, y, r.w, kTableRowH}, Alpha(t.muted, 0.5f));
        for (std::size_t c = 0; c < cols.size() && c < p.footer.size(); ++c)
            Text(ui, {TableCellX(cols[c], p.columns[c].align), y + 8}, p.footer[c],
                 {text::sm.Medium(), t.foreground, p.columns[c].align, cols[c].w - 16});
        y += kTableRowH;
    }
    if (!p.caption.empty()) {
        Text(ui, {r.CenterX(), y + 16}, p.caption, {text::sm, t.mutedForeground, Align::Center, r.w});
        y += 36;
    }
    return {r.x, r.y, r.w, y - r.y};
}

}  // namespace shadcn_vi
