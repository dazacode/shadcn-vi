// shadcn-vi core: colours, the zinc theme, the type scale, the drawing backend and the Ui context with its
// primitives (rounded rectangles, 1 px borders, image corner masks, shadows, text, icons).
//
// Units: everything is in pixels of a 1920x1080 reference screen (so shadcn's px values carry over), origin top
// left. The context converts to the engine's normalised 0..1 coordinates and snaps edges to the real screen's
// pixels (Ui::SetScreen, 1920x1080 by default). Colours are 0xRRGGBBAA.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>

#include "assets.hpp"

namespace shadcn_vi {

// --- colour --------------------------------------------------------------------------------------------------------
using Color = std::uint32_t;   // 0xRRGGBBAA

constexpr Color Rgb(std::uint32_t rgb) { return (rgb << 8) | 0xFFu; }
constexpr std::uint8_t AlphaOf(Color c) { return static_cast<std::uint8_t>(c & 0xFFu); }
// `c` with its alpha multiplied by a (0..1): Tailwind's bg-primary/90 is Alpha(primary, 0.9f).
constexpr Color Alpha(Color c, float a) {
    const float v = static_cast<float>(c & 0xFFu) * (a < 0 ? 0 : a > 1 ? 1 : a);
    return (c & 0xFFFFFF00u) | static_cast<std::uint32_t>(v + 0.5f);
}
// Linear mix of two colours, alpha included.
constexpr Color Mix(Color a, Color b, float t) {
    Color out = 0;
    for (int s = 0; s < 32; s += 8) {
        const float x = static_cast<float>((a >> s) & 0xFFu), y = static_cast<float>((b >> s) & 0xFFu);
        out |= static_cast<std::uint32_t>(x + (y - x) * t + 0.5f) << s;
    }
    return out;
}

// --- geometry ------------------------------------------------------------------------------------------------------
struct Vec2 {
    float x = 0, y = 0;
};

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    constexpr float Right() const { return x + w; }
    constexpr float Bottom() const { return y + h; }
    constexpr float CenterX() const { return x + w / 2; }
    constexpr float CenterY() const { return y + h / 2; }
    constexpr Rect Inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    constexpr Rect Inset(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    constexpr Rect Inset(float l, float t, float r, float b) const { return {x + l, y + t, w - l - r, h - t - b}; }
    constexpr Rect Offset(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
    // Slices from an edge: the slice; the rest stays in *this.
    Rect CutTop(float a) { Rect r{x, y, w, a}; y += a; h -= a; return r; }
    Rect CutBottom(float a) { h -= a; return {x, y + h, w, a}; }
    Rect CutLeft(float a) { Rect r{x, y, a, h}; x += a; w -= a; return r; }
    Rect CutRight(float a) { w -= a; return {x + w, y, a, h}; }
};

// --- theme ---------------------------------------------------------------------------------------------------------
// shadcn/ui "zinc", dark. `brand` is the accent override (e.g. Spotify green); shadcn's own `accent` token stays the
// hover surface it is in shadcn.
struct Theme {
    Color background = Rgb(0x09090B), foreground = Rgb(0xFAFAFA);
    Color card = Rgb(0x09090B), cardForeground = Rgb(0xFAFAFA);
    Color popover = Rgb(0x09090B), popoverForeground = Rgb(0xFAFAFA);
    Color primary = Rgb(0xFAFAFA), primaryForeground = Rgb(0x18181B);
    Color secondary = Rgb(0x27272A), secondaryForeground = Rgb(0xFAFAFA);
    Color muted = Rgb(0x27272A), mutedForeground = Rgb(0xA1A1AA);
    Color accent = Rgb(0x27272A), accentForeground = Rgb(0xFAFAFA);
    Color destructive = Rgb(0x7F1D1D), destructiveForeground = Rgb(0xFAFAFA);
    Color border = Rgb(0x27272A), input = Rgb(0x27272A), ring = Rgb(0xD4D4D8);
    Color brand = Rgb(0xFAFAFA);       // the accent override; defaults to primary
    float radius = 8;                   // --radius: 0.5rem
    float surfaceOpacity = 0.94f;       // cards and toasts over a game scene let a little of it through
    float shadowOpacity = 0.30f;        // soft shadow under cards and toasts (0: none)

    float RadiusSm() const { return radius - 4; }
    float RadiusMd() const { return radius - 2; }
    float RadiusLg() const { return radius; }
    float RadiusXl() const { return radius + 4; }

    static Theme Zinc() { return {}; }
    Theme WithBrand(Color c) const { Theme t = *this; t.brand = c; return t; }
};

// --- type ----------------------------------------------------------------------------------------------------------
namespace font {
inline constexpr int Regular = 0, Bold = 1, Display = 2;   // Segoe UI, Segoe UI Bold, Bahnschrift
}

// A Tailwind text size: font size and line height in px, and the face. The engine sizes text by its full line
// (ascent + descent): Segoe UI's is 1.331 em, Bahnschrift's 1.0 em (the SDK's advance table is in thousandths of it).
struct Type {
    float size = 14, lineHeight = 20;
    int font = font::Regular;
    constexpr Type Medium() const { return {size, lineHeight, font::Bold}; }    // font-medium / semibold / bold
    constexpr Type Leading(float lh) const { return {size, lh, font}; }
};
namespace text {
inline constexpr Type xs{12, 16}, sm{14, 20}, base{16, 24}, lg{18, 28}, xl{20, 28};
}
inline constexpr float kFontLine[3] = {1.3308f, 1.3308f, 1.001f};   // line / em per face
inline constexpr float kEngineTextHeight = 0.06f;                    // a line of scale 1 = 6% of the screen height

enum class Align { Left = 0, Center = 1, Right = 2 };

// --- backend -------------------------------------------------------------------------------------------------------
// What shadcn-vi needs from a renderer, in the engine's units (normalised 0..1, colours 0xRRGGBBAA). backend_shvi.hpp
// implements it with ScriptHook VI; backend_gdiplus.hpp renders previews to a PNG; tests record the calls.
class Backend {
public:
    virtual ~Backend() = default;
    virtual void Rect(float x, float y, float w, float h, Color rgba) = 0;
    // y: top of the line (a line is scale * 0.06 screen heights tall); align 0 left, 1 centre, 2 right.
    virtual void Text(const char* utf8, float x, float y, float scale, int font, Color rgba, int align) = 0;
    // rgba multiplies the texture.
    virtual void Image(std::uint32_t id, float x, float y, float w, float h, Color rgba) = 0;
    // Width in screen widths of `utf8` drawn at scale in face `font`.
    virtual float TextWidth(std::string_view utf8, float scale, int font) = 0;
    virtual bool TextureLoad(const char* utf8Path, std::uint32_t* id) = 0;
};

struct Texture {
    std::uint32_t id = 0;
    bool ok = false;
};

inline constexpr int kCornerRadii[] = {2, 3, 4, 5, 6, 8, 10, 12, 14, 16, 20, 24, 28, 32};   // tools/make_assets.py
inline constexpr int kIconSizes[] = {16, 20, 24};
inline constexpr float kShadowExtent = 24, kShadowRadius = 12;

enum class Corner { TL, TR, BL, BR };

// --- the context ---------------------------------------------------------------------------------------------------
class Ui {
public:
    explicit Ui(Backend& b, Theme t = Theme::Zinc()) : backend_(&b), theme(t) {}

    Theme theme;
    float opacity = 1;   // multiplies every colour's alpha (see ScopedOpacity)

    Backend& backend() { return *backend_; }

    // The real screen in pixels, for snapping edges. Layout stays in 1920x1080 reference px.
    void SetScreen(float widthPx, float heightPx) {
        if (widthPx > 0 && heightPx > 0) screenW_ = widthPx, screenH_ = heightPx;
    }

    // Writes the embedded textures to `cacheDir` (created if missing) so texture_load can read them by path.
    // A file already there with the right size is kept. Textures load lazily on first use. Returns false when the
    // folder cannot be written.
    bool Init(const std::filesystem::path& cacheDir) {
        std::error_code ec;
        std::filesystem::create_directories(cacheDir, ec);
        cacheDir_ = cacheDir;
        bool ok = true;
        for (const auto& a : assets::kAll) {
            const auto path = cacheDir / (std::string(a.name) + ".png");
            if (std::filesystem::file_size(path, ec) == a.size && !ec) continue;
            std::ofstream f(path, std::ios::binary | std::ios::trunc);
            f.write(reinterpret_cast<const char*>(a.data), static_cast<std::streamsize>(a.size));
            ok = ok && static_cast<bool>(f);
        }
        ready_ = ok;
        return ok;
    }

    // An embedded texture by name ("icon_play_20", "corner_fill_r8_tl"), loaded on first use.
    Texture Asset(std::string_view name) {
        auto it = textures_.find(std::string(name));
        if (it != textures_.end()) return it->second;
        Texture t;
        if (ready_) {
            const auto path = cacheDir_ / (std::string(name) + ".png");
            const auto u8 = path.u8string();
            t.ok = backend_->TextureLoad(reinterpret_cast<const char*>(u8.c_str()), &t.id);
        }
        textures_.emplace(std::string(name), t);
        return t;
    }

    // Any PNG/JPEG on disk (cover art). Cached by path.
    Texture LoadTexture(const std::string& utf8Path) {
        if (utf8Path.empty()) return {};
        auto it = textures_.find(utf8Path);
        if (it != textures_.end()) return it->second;
        Texture t;
        t.ok = backend_->TextureLoad(utf8Path.c_str(), &t.id);
        textures_.emplace(utf8Path, t);
        return t;
    }

    // ---- primitives (reference px) ----------------------------------------------------------------------------
    void FillRect(Rect r, Color c) {
        if (r.w <= 0 || r.h <= 0 || !Visible(c)) return;
        const Rect s = Snap(r);
        if (s.w <= 0 || s.h <= 0) return;
        backend_->Rect(s.x / kRefW, s.y / kRefH, s.w / kRefW, s.h / kRefH, Fade(c));
    }

    void DrawImage(Texture t, Rect r, Color tint = 0xFFFFFFFFu) {
        if (!t.ok || r.w <= 0 || r.h <= 0 || !Visible(tint)) return;
        const Rect s = Snap(r);
        backend_->Image(t.id, s.x / kRefW, s.y / kRefH, s.w / kRefW, s.h / kRefH, Fade(tint));
    }

    // The corner radius we have a texture for: the largest available <= radius (and <= half the box).
    static float CornerRadius(float radius, Rect r) {
        const float limit = std::min({radius, r.w / 2, r.h / 2});
        float best = 0;
        for (int k : kCornerRadii)
            if (static_cast<float>(k) <= limit + 0.01f) best = static_cast<float>(k);
        return best;
    }

    // A filled rounded rectangle: four corner textures and three rects, none overlapping (so translucent fills
    // stay even).
    void RoundedRect(Rect r, float radius, Color c) {
        if (!Visible(c)) return;
        r = Snap(r);
        const float rad = CornerRadius(radius, r);
        if (rad <= 0) return FillRect(r, c);
        const int ri = static_cast<int>(rad);
        DrawCorner("fill", ri, Corner::TL, {r.x, r.y, rad, rad}, c);
        DrawCorner("fill", ri, Corner::TR, {r.Right() - rad, r.y, rad, rad}, c);
        DrawCorner("fill", ri, Corner::BL, {r.x, r.Bottom() - rad, rad, rad}, c);
        DrawCorner("fill", ri, Corner::BR, {r.Right() - rad, r.Bottom() - rad, rad, rad}, c);
        FillRect({r.x + rad, r.y, r.w - 2 * rad, rad}, c);
        FillRect({r.x, r.y + rad, r.w, r.h - 2 * rad}, c);
        FillRect({r.x + rad, r.Bottom() - rad, r.w - 2 * rad, rad}, c);
    }

    // A 1 px border along a rounded rectangle's edge (inside it, like CSS border-box): ring corners + 4 rects.
    void RoundedBorder(Rect r, float radius, Color c) {
        if (!Visible(c)) return;
        r = Snap(r);
        const float rad = CornerRadius(radius, r), px = 1;
        if (rad <= 0) {
            FillRect({r.x, r.y, r.w, px}, c);
            FillRect({r.x, r.Bottom() - px, r.w, px}, c);
            FillRect({r.x, r.y + px, px, r.h - 2 * px}, c);
            FillRect({r.Right() - px, r.y + px, px, r.h - 2 * px}, c);
            return;
        }
        const int ri = static_cast<int>(rad);
        DrawCorner("ring", ri, Corner::TL, {r.x, r.y, rad, rad}, c);
        DrawCorner("ring", ri, Corner::TR, {r.Right() - rad, r.y, rad, rad}, c);
        DrawCorner("ring", ri, Corner::BL, {r.x, r.Bottom() - rad, rad, rad}, c);
        DrawCorner("ring", ri, Corner::BR, {r.Right() - rad, r.Bottom() - rad, rad, rad}, c);
        FillRect({r.x + rad, r.y, r.w - 2 * rad, px}, c);
        FillRect({r.x + rad, r.Bottom() - px, r.w - 2 * rad, px}, c);
        FillRect({r.x, r.y + rad, px, r.h - 2 * rad}, c);
        FillRect({r.Right() - px, r.y + rad, px, r.h - 2 * rad}, c);
    }

    // Paints `c` outside a rounded rectangle's corners (over an image drawn square), which rounds it.
    void CornerMask(Rect r, float radius, Color c) {
        r = Snap(r);
        const float rad = CornerRadius(radius, r);
        if (rad <= 0 || !Visible(c)) return;
        const int ri = static_cast<int>(rad);
        DrawCorner("mask", ri, Corner::TL, {r.x, r.y, rad, rad}, c);
        DrawCorner("mask", ri, Corner::TR, {r.Right() - rad, r.y, rad, rad}, c);
        DrawCorner("mask", ri, Corner::BL, {r.x, r.Bottom() - rad, rad, rad}, c);
        DrawCorner("mask", ri, Corner::BR, {r.Right() - rad, r.Bottom() - rad, rad, rad}, c);
    }

    // A soft shadow outside `r` (drawn before it), offset down by dy, spread over `extent` px. Black at `strength`.
    void Shadow(Rect r, float dy = 4, float extent = kShadowExtent, float strength = -1) {
        if (strength < 0) strength = theme.shadowOpacity;
        if (strength <= 0) return;
        r = Snap(r.Offset(0, dy));
        const float E = extent, R = kShadowRadius * extent / kShadowExtent, n = E + R;
        const Color c = Alpha(0x000000FFu, strength);
        const float innerW = r.w - 2 * R, innerH = r.h - 2 * R;
        if (innerW < 0 || innerH < 0) return;
        DrawNamed("shadow_corner_tl", {r.x - E, r.y - E, n, n}, c);
        DrawNamed("shadow_corner_tr", {r.Right() - R, r.y - E, n, n}, c);
        DrawNamed("shadow_corner_bl", {r.x - E, r.Bottom() - R, n, n}, c);
        DrawNamed("shadow_corner_br", {r.Right() - R, r.Bottom() - R, n, n}, c);
        DrawNamed("shadow_edge_t", {r.x + R, r.y - E, innerW, E}, c);
        DrawNamed("shadow_edge_b", {r.x + R, r.Bottom(), innerW, E}, c);
        DrawNamed("shadow_edge_l", {r.x - E, r.y + R, E, innerH}, c);
        DrawNamed("shadow_edge_r", {r.Right(), r.y + R, E, innerH}, c);
        // The box itself (the corner pieces already cover its corners): even under a translucent card, and no gap
        // where the offset shadow shows below it.
        FillRect({r.x + R, r.y, innerW, R}, c);
        FillRect({r.x, r.y + R, r.w, innerH}, c);
        FillRect({r.x + R, r.Bottom() - R, innerW, R}, c);
    }

    // ---- text ---------------------------------------------------------------------------------------------------
    static float Scale(Type t) { return t.size * kFontLine[Face(t.font)] / (kRefH * kEngineTextHeight); }
    float TextWidth(std::string_view s, Type t) { return backend_->TextWidth(s, Scale(t), t.font) * kRefW; }

    // `s` cut on UTF-8 boundaries to fit maxW px, ending in "..." when cut (Tailwind's truncate).
    std::string Truncate(std::string_view s, float maxW, Type t) {
        if (maxW <= 0) return {};
        if (TextWidth(s, t) <= maxW) return std::string(s);
        const float dots = TextWidth("...", t);
        std::size_t keep = 0;
        for (std::size_t i = 0; i < s.size();) {
            const unsigned char ch = static_cast<unsigned char>(s[i]);
            const std::size_t len = ch >= 0xF0 ? 4 : ch >= 0xE0 ? 3 : ch >= 0xC0 ? 2 : 1;
            if (TextWidth(s.substr(0, i + len), t) + dots > maxW) break;
            i += len;
            keep = i;
        }
        std::string out(s.substr(0, keep));
        while (!out.empty() && out.back() == ' ') out.pop_back();
        return out + "...";
    }

    // Draws one line in the CSS box model: `lineTop` is the top of the line box (t.lineHeight tall); the glyphs
    // sit in it like a browser centres the font's content area. x is the left edge, centre or right edge by align.
    void DrawText(std::string_view s, float x, float lineTop, Type t, Color c, Align a = Align::Left) {
        if (s.empty() || !Visible(c)) return;
        const float content = t.size * kFontLine[Face(t.font)];
        const float y = lineTop + (t.lineHeight - content) / 2;
        const std::string z(s);
        backend_->Text(z.c_str(), SnapX(x) / kRefW, y / kRefH, Scale(t), t.font, Fade(c), static_cast<int>(a));
    }

    // ---- icons --------------------------------------------------------------------------------------------------
    // A Lucide icon centred in `box` at `size` px (16, 20 or 24 have exact textures; others scale the nearest).
    void Icon(std::string_view name, Rect box, float size, Color c) {
        int pick = kIconSizes[0];
        for (int s : kIconSizes)
            if (static_cast<float>(s) <= size + 0.01f) pick = s;
        if (static_cast<float>(pick) < size - 0.01f)
            for (int s : kIconSizes)
                if (static_cast<float>(s) >= size) { pick = s; break; }
        std::string key = "icon_";
        key += name;
        key += '_';
        key += std::to_string(pick);
        const Rect r{std::round(box.CenterX() - size / 2), std::round(box.CenterY() - size / 2), size, size};
        DrawImage(Asset(key), r, c);
    }

    // ---- helpers --------------------------------------------------------------------------------------------------
    Color Fade(Color c) const { return Alpha(c, opacity); }
    bool Visible(Color c) const { return AlphaOf(c) > 0 && opacity > 0.002f; }

    // Edges rounded to the real screen's pixels (in reference px).
    Rect Snap(Rect r) const {
        const float x0 = SnapX(r.x), x1 = SnapX(r.Right()), y0 = SnapY(r.y), y1 = SnapY(r.Bottom());
        return {x0, y0, x1 - x0, y1 - y0};
    }
    float SnapX(float x) const { const float k = screenW_ / kRefW; return std::round(x * k) / k; }
    float SnapY(float y) const { const float k = screenH_ / kRefH; return std::round(y * k) / k; }

    static constexpr float kRefW = 1920, kRefH = 1080;

private:
    static int Face(int f) { return f >= 0 && f <= 2 ? f : 0; }

    void DrawCorner(const char* kind, int radius, Corner k, Rect r, Color c) {
        static constexpr const char* kNames[] = {"tl", "tr", "bl", "br"};
        char name[48];
        std::snprintf(name, sizeof(name), "corner_%s_r%d_%s", kind, radius, kNames[static_cast<int>(k)]);
        DrawImage(Asset(name), r, c);
    }
    void DrawNamed(const char* name, Rect r, Color c) { DrawImage(Asset(name), r, c); }

    Backend* backend_;
    std::filesystem::path cacheDir_;
    bool ready_ = false;
    std::unordered_map<std::string, Texture> textures_;
    float screenW_ = kRefW, screenH_ = kRefH;
};

// Multiplies the context's opacity for a scope (fades a whole panel).
class ScopedOpacity {
public:
    ScopedOpacity(Ui& ui, float a) : ui_(ui), saved_(ui.opacity) { ui.opacity *= std::clamp(a, 0.0f, 1.0f); }
    ~ScopedOpacity() { ui_.opacity = saved_; }
    ScopedOpacity(const ScopedOpacity&) = delete;
    ScopedOpacity& operator=(const ScopedOpacity&) = delete;

private:
    Ui& ui_;
    float saved_;
};

}  // namespace shadcn_vi
