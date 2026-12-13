// shadcn-vi components. Immediate mode: call each one every frame with where it goes and its props; each returns
// the rect it drew so layouts can chain. Sizes, spacing and colours follow shadcn/ui (new-york, v4) in px.
#pragma once
#include <initializer_list>
#include <string>
#include <string_view>

#include "core.hpp"
#include "layout.hpp"

namespace shadcn_vi {

// ---- Text ------------------------------------------------------------------------------------------------------------
struct TextProps {
    Type type = text::sm;
    Color color = 0;          // 0: theme.foreground
    Align align = Align::Left;
    float maxWidth = 0;       // > 0: truncate with an ellipsis to fit
};
// One line. pos.x is the left edge, centre or right edge (by align); pos.y the top of the line box.
inline Rect Text(Ui& ui, Vec2 pos, std::string_view s, const TextProps& p = {}) {
    const std::string fit = p.maxWidth > 0 ? ui.Truncate(s, p.maxWidth, p.type) : std::string(s);
    const float w = ui.TextWidth(fit, p.type);
    ui.DrawText(fit, pos.x, pos.y, p.type, p.color ? p.color : ui.theme.foreground, p.align);
    const float x = p.align == Align::Left ? pos.x : p.align == Align::Center ? pos.x - w / 2 : pos.x - w;
    return {x, pos.y, w, p.type.lineHeight};
}
inline Rect MutedText(Ui& ui, Vec2 pos, std::string_view s, TextProps p = {}) {
    if (!p.color) p.color = ui.theme.mutedForeground;
    return Text(ui, pos, s, p);
}

// ---- Dot (a small filled circle) ----------------------------------------------------------------------------------------
inline Rect Dot(Ui& ui, Vec2 center, float size, Color c) {
    const Rect r{std::round(center.x - size / 2), std::round(center.y - size / 2), size, size};
    ui.RoundedRect(r, size / 2, c);
    return r;
}

// ---- Card ------------------------------------------------------------------------------------------------------------
struct CardProps {
    float radius = -1;        // -1: rounded-xl
    Color background = 0;     // 0: theme.card
    Color border = 0;         // 0: theme.border
    float opacity = -1;       // -1: theme.surfaceOpacity
    bool shadow = true;
};
// bg-card, 1 px border, rounded-xl, a soft shadow. Returns r; lay its content out in r.Inset(padding).
inline Rect Card(Ui& ui, Rect r, const CardProps& p = {}) {
    const float rad = p.radius < 0 ? ui.theme.RadiusXl() : p.radius;
    const float op = p.opacity < 0 ? ui.theme.surfaceOpacity : p.opacity;
    if (p.shadow) ui.theme.dark ? ui.Shadow(r, 4) : ui.Shadow(r, 1, 6);
    ui.RoundedRect(r, rad, Alpha(p.background ? p.background : ui.theme.card, op));
    ui.RoundedBorder(r, rad, p.border ? p.border : ui.theme.border);
    return r;
}
// The colour behind a card's content (to mask image corners against).
inline Color CardSurface(const Ui& ui) { return Alpha(ui.theme.card, ui.theme.surfaceOpacity); }

// ---- Material (Apple-style frosted panel) -----------------------------------------------------------------------------
// The engine cannot blur, so the material is a translucent warm-neutral fill (optionally tinted toward a colour, e.g.
// the cover art's average, as iOS does), a 1 px white hairline inside its edge and a wide soft shadow.
struct MaterialProps {
    float radius = 24;
    Color base = Rgb(0x1E1E20);     // rgb(30,30,32)
    float opacity = 0.72f;
    Color tint = 0;                 // != 0: mixed into the fill by tintAmount
    float tintAmount = 0.2f;
    Color hairline = 0xFFFFFF1Au;   // white 10%
    float shadowExtent = 40, shadowOffset = 10, shadowStrength = 0.35f;
};
// The fill colour (to mask image corners against).
inline Color MaterialFill(const MaterialProps& p) {
    const Color rgb = p.tint ? Mix(p.base | 0xFFu, p.tint | 0xFFu, p.tintAmount) : (p.base | 0xFFu);
    return Alpha(rgb, p.opacity);
}
inline Rect Material(Ui& ui, Rect r, const MaterialProps& p = {}) {
    if (p.shadowStrength > 0) ui.Shadow(r, p.shadowOffset, p.shadowExtent, p.shadowStrength);
    ui.RoundedRect(r, p.radius, MaterialFill(p));
    if (p.hairline) ui.RoundedBorder(r, p.radius, p.hairline);
    return r;
}

// ---- Separator -------------------------------------------------------------------------------------------------------
inline Rect Separator(Ui& ui, Vec2 pos, float length, bool vertical = false) {
    const Rect r = vertical ? Rect{pos.x, pos.y, 1, length} : Rect{pos.x, pos.y, length, 1};
    ui.FillRect(r, ui.theme.border);
    return r;
}

// ---- Badge -----------------------------------------------------------------------------------------------------------
enum class BadgeVariant { Default, Secondary, Outline, Destructive };
struct BadgeProps {
    BadgeVariant variant = BadgeVariant::Default;
    Color dot = 0;             // != 0: a 6 px dot before the text in this colour
    Align anchor = Align::Left;// pos.x is the badge's left edge, centre or right edge
    Type type = text::xs.Medium();
};
inline float BadgeWidth(Ui& ui, std::string_view s, const BadgeProps& p = {}) {
    return 2 * 9 + ui.TextWidth(s, p.type) + (p.dot ? 6 + 6 : 0);   // px-2 + 1 px border each side, gap-1.5
}
inline constexpr float kBadgeHeight = 22;   // py-0.5 + text-xs + border
// rounded-md, px-2 py-0.5, text-xs font-medium.
inline Rect Badge(Ui& ui, Vec2 pos, std::string_view s, const BadgeProps& p = {}) {
    const float w = std::round(BadgeWidth(ui, s, p)), h = kBadgeHeight;
    const float x = p.anchor == Align::Left ? pos.x : p.anchor == Align::Center ? pos.x - w / 2 : pos.x - w;
    const Rect r{std::round(x), pos.y, w, h};
    const Theme& t = ui.theme;
    Color bg = 0, fg = t.foreground, border = 0;
    switch (p.variant) {
        case BadgeVariant::Default: bg = t.primary; fg = t.primaryForeground; break;
        case BadgeVariant::Secondary: bg = t.secondary; fg = t.secondaryForeground; break;
        case BadgeVariant::Outline: border = t.border; fg = t.foreground; break;
        case BadgeVariant::Destructive: bg = Alpha(t.destructive, t.dark ? 0.6f : 1.0f); fg = t.destructiveForeground; break;
    }
    const float rad = t.RadiusMd();
    if (bg) ui.RoundedRect(r, rad, bg);
    if (border) ui.RoundedBorder(r, rad, border);
    float x0 = r.x + 9;
    if (p.dot) {
        Dot(ui, {x0 + 3, r.CenterY()}, 6, p.dot);
        x0 += 12;
    }
    ui.DrawText(s, x0, r.y + 3, p.type, fg);
    return r;
}

// ---- Button ----------------------------------------------------------------------------------------------------------
enum class ButtonVariant { Default, Secondary, Outline, Ghost, Destructive, Link };
enum class ButtonSize { Sm, Default, Lg, IconSm, Icon, IconLg };
struct ButtonProps {
    ButtonVariant variant = ButtonVariant::Default;
    ButtonSize size = ButtonSize::Default;
    std::string_view label;
    std::string_view icon;      // a Lucide name ("play"); drawn before the label
    float iconSize = 0;         // 0: 16 (size-4)
    bool round = false;         // rounded-full
    // States. There is no mouse: `focused` is hover (the item the pad / keys are on).
    bool focused = false, pressed = false, disabled = false;
    bool active = false;        // a toggle that is on: content in activeColor and a dot under it
    Color activeColor = 0;      // 0: theme.brand
    unsigned corners = Ui::kAll;// rounded corners (Button Group rounds only its ends)
    unsigned sides = 15;        // border sides (Button Group items share their inner borders)
    bool defaultFocus = false;  // takes focus when its popup opens (an alert dialog's Cancel)
};

inline float ButtonHeight(ButtonSize s) {
    switch (s) {
        case ButtonSize::Sm: case ButtonSize::IconSm: return 32;
        case ButtonSize::Lg: case ButtonSize::IconLg: return 40;
        default: return 36;
    }
}
inline bool IsIconSize(ButtonSize s) { return s == ButtonSize::IconSm || s == ButtonSize::Icon || s == ButtonSize::IconLg; }

inline float ButtonWidth(Ui& ui, const ButtonProps& p) {
    if (IsIconSize(p.size)) return ButtonHeight(p.size);
    const float isz = p.iconSize > 0 ? p.iconSize : 16;
    const bool hasIcon = !p.icon.empty();
    float pad = p.size == ButtonSize::Sm ? 12.0f : p.size == ButtonSize::Lg ? 24.0f : 16.0f;
    if (hasIcon) pad -= p.size == ButtonSize::Lg ? 8.0f : 4.0f;          // has-[>svg]:px-*
    const float gap = p.size == ButtonSize::Sm ? 6.0f : 8.0f;
    const float text = p.label.empty() ? 0 : ui.TextWidth(p.label, text::sm.Medium());
    return std::round(2 * pad + text + (hasIcon ? isz : 0) + (hasIcon && !p.label.empty() ? gap : 0));
}

// Draws the button in r (its size from ButtonWidth / ButtonHeight, or any size you like).
inline Rect Button(Ui& ui, Rect r, const ButtonProps& p) {
    const Theme& t = ui.theme;
    ScopedOpacity fade(ui, p.disabled ? 0.5f : 1.0f);
    const bool hover = p.focused && !p.disabled, press = p.pressed && !p.disabled;
    Color bg = 0, fg = t.foreground, border = 0;
    switch (p.variant) {
        case ButtonVariant::Default:
            bg = Alpha(t.primary, press ? 0.8f : hover ? 0.9f : 1.0f); fg = t.primaryForeground; break;
        case ButtonVariant::Secondary:   // hover:bg-secondary/80
            bg = Alpha(t.secondary, press ? 0.7f : hover ? 0.8f : 1.0f); fg = t.secondaryForeground; break;
        case ButtonVariant::Outline:
            if (t.dark) bg = Alpha(t.input, press ? 0.8f : hover ? 0.5f : 0.3f), border = t.input;   // dark:bg-input/30
            else bg = press ? Mix(t.accent, t.foreground, 0.04f) : hover ? t.accent : t.background, border = t.border;
            if (hover || press) fg = t.accentForeground;
            break;
        case ButtonVariant::Ghost:       // hover:bg-accent (dark: accent/50)
            bg = press ? t.accent : hover ? Alpha(t.accent, t.dark ? 0.6f : 1.0f) : 0;
            fg = hover || press ? t.accentForeground : t.foreground; break;
        case ButtonVariant::Destructive: // bg-destructive text-white dark:bg-destructive/60
            bg = Alpha(t.destructive, (t.dark ? 0.6f : 1.0f) * (press ? 0.8f : hover ? 0.9f : 1.0f));
            fg = t.destructiveForeground; break;
        case ButtonVariant::Link:        // text-primary underline-offset-4 hover:underline
            fg = t.primary; break;
    }
    const float rad = p.round ? std::min(r.w, r.h) / 2 : t.RadiusMd();
    if (bg) ui.RoundedRect(r, rad, bg, p.corners);
    if (border) ui.RoundedBorder(r, rad, border, p.corners, p.sides);
    if (p.active) fg = p.activeColor ? p.activeColor : t.brand;

    const float isz = p.iconSize > 0 ? p.iconSize : 16;
    const bool hasIcon = !p.icon.empty(), hasLabel = !p.label.empty();
    const float gap = p.size == ButtonSize::Sm ? 6.0f : 8.0f;
    const Type ty = text::sm.Medium();
    const float textW = hasLabel ? ui.TextWidth(p.label, ty) : 0;
    const float contentW = (hasIcon ? isz : 0) + textW + (hasIcon && hasLabel ? gap : 0);
    float x = std::round(r.CenterX() - contentW / 2);
    const float dy = press ? 1.0f : 0.0f;   // a pressed button's content sinks a pixel
    if (hasIcon) {
        ui.Icon(p.icon, {x, r.y + dy, isz, r.h}, isz, fg);
        x += isz + gap;
    }
    if (hasLabel) ui.DrawText(p.label, x, std::round(r.CenterY() - ty.lineHeight / 2) + dy, ty, fg);
    if (hasLabel && p.variant == ButtonVariant::Link && hover)
        ui.FillRect({x, std::round(r.CenterY() + 8), textW, 1}, fg);
    if (p.active) Dot(ui, {r.CenterX(), std::round(r.CenterY() + isz / 2 + 5)}, 4, fg);
    return r;
}
inline Rect Button(Ui& ui, Vec2 pos, const ButtonProps& p) {
    return Button(ui, Rect{pos.x, pos.y, ButtonWidth(ui, p), ButtonHeight(p.size)}, p);
}

// ---- Progress / Slider -----------------------------------------------------------------------------------------------
struct ProgressProps {
    Color indicator = 0;   // 0: theme.primary
    Color track = 0;       // 0: primary/20
};
// h-2 rounded-full; value 0..1. The track is r (its height is the bar's).
inline Rect Progress(Ui& ui, Rect r, float value, const ProgressProps& p = {}) {
    value = value < 0 ? 0 : value > 1 ? 1 : value;
    ui.RoundedRect(r, r.h / 2, p.track ? p.track : Alpha(ui.theme.primary, 0.2f));
    if (value > 0) {
        const float w = std::max(r.h, std::round(r.w * value));   // a pill that grows from a dot
        ui.RoundedRect({r.x, r.y, w, r.h}, r.h / 2, p.indicator ? p.indicator : ui.theme.primary);
    }
    return r;
}

struct SliderProps {
    Color range = 0;          // 0: theme.primary
    Color track = 0;          // 0: theme.muted
    float trackHeight = 6;    // h-1.5
    bool thumb = true;
    float thumbSize = 16;     // size-4
    bool focused = false;     // ring-4 ring-ring/50 round the thumb
};
// The track runs across r (vertically centred); the thumb's centre sits on the value, inside r.
inline Rect Slider(Ui& ui, Rect r, float value, const SliderProps& p = {}) {
    value = value < 0 ? 0 : value > 1 ? 1 : value;
    const float th = p.trackHeight;
    const Rect track{r.x, std::round(r.CenterY() - th / 2), r.w, th};
    ui.RoundedRect(track, th / 2, p.track ? p.track : ui.theme.muted);
    const float ts = p.thumb ? p.thumbSize : 0;
    const float cx = r.x + ts / 2 + (r.w - ts) * value;
    if (value > 0) {
        const float w = std::max(th, std::round(cx - r.x));
        ui.RoundedRect({r.x, track.y, w, th}, th / 2, p.range ? p.range : ui.theme.primary);
    }
    if (p.thumb) {
        if (p.focused) Dot(ui, {cx, r.CenterY()}, ts + 8, Alpha(ui.theme.ring, 0.5f));
        const Rect k = Dot(ui, {cx, r.CenterY()}, ts, 0xFFFFFFFFu);
        ui.RoundedBorder(k, ts / 2, ui.theme.primary);
    }
    return r;
}

// ---- Kbd -------------------------------------------------------------------------------------------------------------
inline constexpr float kKbdHeight = 20;
inline float KbdWidth(Ui& ui, std::string_view key) {
    return std::round(std::max(kKbdHeight, ui.TextWidth(key, text::xs.Medium()) + 8));
}
// h-5 min-w-5 px-1 rounded-sm bg-muted text-muted-foreground text-xs font-medium.
inline Rect Kbd(Ui& ui, Vec2 pos, std::string_view key) {
    const Rect r{pos.x, pos.y, KbdWidth(ui, key), kKbdHeight};
    ui.RoundedRect(r, ui.theme.RadiusSm(), ui.theme.muted);
    ui.DrawText(key, r.CenterX(), r.y + 2, text::xs.Medium(), ui.theme.mutedForeground, Align::Center);
    return r;
}
// Keys (each a Kbd, 4 px apart) then a muted text-xs label, 6 px after. Empty keys are skipped.
inline float KeyHintWidth(Ui& ui, std::initializer_list<std::string_view> keys, std::string_view label) {
    float w = 0;
    int n = 0;
    for (auto k : keys)
        if (!k.empty()) w += KbdWidth(ui, k) + (n++ ? 4 : 0);
    if (!label.empty()) w += (n ? 6 : 0) + ui.TextWidth(label, text::xs);
    return std::round(w);
}
inline Rect KeyHint(Ui& ui, Vec2 pos, std::initializer_list<std::string_view> keys, std::string_view label) {
    float x = pos.x;
    int n = 0;
    for (auto k : keys) {
        if (k.empty()) continue;
        if (n++) x += 4;
        x = Kbd(ui, {x, pos.y}, k).Right();
    }
    if (!label.empty()) {
        if (n) x += 6;
        x = Text(ui, {x, pos.y + 2}, label, {text::xs, ui.theme.mutedForeground}).Right();
    }
    return {pos.x, pos.y, x - pos.x, kKbdHeight};
}

// ---- Image / Avatar --------------------------------------------------------------------------------------------------
struct ImageProps {
    float radius = -1;              // -1: rounded-md; >= half the size: a circle (Avatar)
    Color mask = 0;                 // what is behind the image (corners are painted in it); 0: CardSurface
    std::string_view fallbackIcon = "music";
    Color tint = 0xFFFFFFFFu;
};
// The image drawn square, then its corners covered in the colour behind it: rounded without clipping.
// Without a texture: a bg-muted rounded box with a muted icon (AvatarFallback).
inline Rect Image(Ui& ui, Rect r, Texture tex, const ImageProps& p = {}) {
    const float rad = p.radius < 0 ? ui.theme.RadiusMd() : p.radius;
    if (!tex.ok) {
        ui.RoundedRect(r, rad, ui.theme.muted);
        if (!p.fallbackIcon.empty())
            ui.Icon(p.fallbackIcon, r, std::round(std::min(r.w, r.h) * 0.4f / 4) * 4, ui.theme.mutedForeground);
        return r;
    }
    ui.DrawImage(tex, r, p.tint);
    ui.CornerMask(r, rad, p.mask ? p.mask : CardSurface(ui));
    return r;
}

// ---- Toast (Sonner) --------------------------------------------------------------------------------------------------
enum class ToastPosition { TopRight, TopLeft, TopCenter, BottomRight, BottomLeft, BottomCenter };
struct ToastProps {
    std::string_view caption;       // small muted line above the title ("Now playing")
    std::string_view title;         // text-sm font-medium
    std::string_view description;   // muted
    Texture image;                  // optional, left; with `showImage` and no texture: the fallback box
    bool showImage = false;
    float imageSize = 40;
    float width = 356;
    ToastPosition position = ToastPosition::TopRight;
    float margin = 24;
    Type captionType = text::xs, titleType = text::sm.Medium(), descriptionType = text::xs;
};
inline float ToastHeight(const ToastProps& p) {
    float lines = p.titleType.lineHeight;
    if (!p.caption.empty()) lines += p.captionType.lineHeight;
    if (!p.description.empty()) lines += p.descriptionType.lineHeight;
    const bool img = p.image.ok || p.showImage;
    return 2 * 16 + std::max(lines, img ? p.imageSize : 0.0f);
}
// A Sonner toast: bg-popover, border, rounded-lg, p-4, shadow-lg. `presence` 0..1 (anim::Presence::Eased()) fades
// it and slides it in from its edge by 16 px.
inline Rect Toast(Ui& ui, const ToastProps& p, float presence = 1) {
    if (presence <= 0) return {};
    const float w = p.width, h = ToastHeight(p);
    const bool top = p.position <= ToastPosition::TopCenter;
    float x = 0;
    switch (p.position) {
        case ToastPosition::TopLeft: case ToastPosition::BottomLeft: x = p.margin; break;
        case ToastPosition::TopCenter: case ToastPosition::BottomCenter: x = (Ui::kRefW - w) / 2; break;
        default: x = Ui::kRefW - p.margin - w; break;
    }
    const float slide = (1 - presence) * 16;
    const float y = top ? p.margin - slide : Ui::kRefH - p.margin - h + slide;
    const Rect r{std::round(x), std::round(y), w, h};
    ScopedOpacity fade(ui, presence);
    const Theme& t = ui.theme;
    ui.Shadow(r, 6);
    ui.RoundedRect(r, t.RadiusLg(), Alpha(t.popover, t.surfaceOpacity));
    ui.RoundedBorder(r, t.RadiusLg(), t.border);

    Rect c = r.Inset(16);
    const bool img = p.image.ok || p.showImage;
    if (img) {
        const Rect ir = AlignIn(c.CutLeft(p.imageSize), p.imageSize, p.imageSize, Align::Left, VAlign::Center);
        Image(ui, ir, p.image, {t.RadiusMd(), Alpha(t.popover, t.surfaceOpacity)});
        c.CutLeft(12);
    }
    float lines = p.titleType.lineHeight + (p.caption.empty() ? 0 : p.captionType.lineHeight) +
                  (p.description.empty() ? 0 : p.descriptionType.lineHeight);
    float ly = std::round(c.CenterY() - lines / 2);
    if (!p.caption.empty()) {
        MutedText(ui, {c.x, ly}, p.caption, {p.captionType, 0, Align::Left, c.w});
        ly += p.captionType.lineHeight;
    }
    Text(ui, {c.x, ly}, p.title, {p.titleType, t.popoverForeground, Align::Left, c.w});
    ly += p.titleType.lineHeight;
    if (!p.description.empty()) MutedText(ui, {c.x, ly}, p.description, {p.descriptionType, 0, Align::Left, c.w});
    return r;
}

}  // namespace shadcn_vi
