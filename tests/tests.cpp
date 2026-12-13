// Offline checks of shadcn-vi with a backend that records the draw calls. No game, no GPU.
#include <shadcn_vi/shadcn_vi.hpp>

#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <unordered_map>
#include <string>
#include <vector>

static int g_fail = 0;
#define CHECK(c)                                                                         \
    do {                                                                                 \
        if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++g_fail; } \
    } while (0)

namespace {

struct Call {
    char kind;   // R rect, T text, I image
    float x, y, w, h;
    sv::Color c;
    std::string text;
    float scale = 0;
    int font = 0, align = 0;
    std::uint32_t id = 0;
};

class Recorder final : public sv::Backend {
public:
    std::vector<Call> calls;
    std::vector<std::string> loaded;
    void Rect(float x, float y, float w, float h, sv::Color c) override { calls.push_back({'R', x, y, w, h, c}); }
    void Text(const char* s, float x, float y, float scale, int font, sv::Color c, int align) override {
        Call k{'T', x, y, 0, 0, c, s};
        k.scale = scale, k.font = font, k.align = align;
        calls.push_back(k);
    }
    void Image(std::uint32_t id, float x, float y, float w, float h, sv::Color c) override {
        Call k{'I', x, y, w, h, c};
        k.id = id;
        calls.push_back(k);
    }
    // Every character 0.5 em wide (in line units: 0.5 / 1.3308), like a monospace Segoe.
    float TextWidth(std::string_view s, float scale, int) override {
        return static_cast<float>(s.size()) * 0.5f / 1.3308f * scale * 0.06f * 1080.0f / 1920.0f;
    }
    bool TextureLoad(const char* path, std::uint32_t* id) override {
        loaded.push_back(path);
        *id = static_cast<std::uint32_t>(loaded.size());
        return true;
    }
};

// A fallback that is ready at once: every cluster (byte, here) 10 px wide, "..." 6 px.
class FakeFallback final : public sv::TextFallback {
public:
    std::unordered_map<std::string, std::unique_ptr<sv::FallbackText>> recs;
    const sv::FallbackText* Get(std::string_view s, int, float) override {
        auto& r = recs[std::string(s)];
        if (!r) {
            r = std::make_unique<sv::FallbackText>();
            r->path = "fake/" + std::string(s);
            r->width = 10.0f * static_cast<float>(s.size());
            r->bmpW = r->width + 4, r->bmpH = 24, r->originX = 2, r->baselineY = 18, r->ascent = 15;
            for (std::size_t i = 1; i <= s.size(); ++i) r->cut.push_back(static_cast<std::uint32_t>(i)), r->advance.push_back(10.0f * i);
            r->ellipsis = 6;
            r->ready = true;
        }
        return r.get();
    }
    void Shutdown() override {}
};

bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

// Area covered by the calls in px (the 9-slice pieces must tile the box exactly, without overlap).
float Area(const std::vector<Call>& calls) {
    float a = 0;
    for (const Call& c : calls) a += c.w * 1920 * c.h * 1080;
    return a;
}

}  // namespace

int main() {
    Recorder rec;
    sv::Ui ui(rec);
    const auto cache = std::filesystem::temp_directory_path() / "shadcn_vi_tests";
    CHECK(ui.Init(cache));

    // Every texture the code can ask for is embedded.
    std::set<std::string> names;
    for (const auto& a : sv::assets::kAll) {
        names.insert(a.name);
        CHECK(a.size > 8 && a.data[1] == 'P' && a.data[2] == 'N' && a.data[3] == 'G');
    }
    for (int r : sv::kCornerRadii)
        for (const char* kind : {"fill", "ring", "mask"})
            for (const char* k : {"tl", "tr", "bl", "br"})
                CHECK(names.count("corner_" + std::string(kind) + "_r" + std::to_string(r) + "_" + k));
    for (const char* icon : {"play", "pause", "skip-back", "skip-forward", "shuffle", "repeat", "repeat-1",
                             "volume-2", "volume-x", "music", "check"})
        for (int s : sv::kIconSizes) CHECK(names.count("icon_" + std::string(icon) + "_" + std::to_string(s)));
    CHECK(std::filesystem::exists(cache / "icon_play_20.png"));

    // Colours
    CHECK(sv::Rgb(0x09090B) == 0x09090BFFu);
    CHECK(sv::Alpha(0xFAFAFAFFu, 0.5f) == 0xFAFAFA80u);
    CHECK(sv::Mix(0x000000FFu, 0xFFFFFFFFu, 0.5f) == 0x808080FFu);

    // Type: text-sm is a 14 px em; the engine's line (scale * 0.06 * 1080) is the font's 1.3308 em.
    CHECK(Near(sv::Ui::Scale(sv::text::sm) * 0.06f * 1080, 14 * 1.3308f, 1e-2f));
    rec.calls.clear();
    ui.DrawText("Hi", 100, 200, sv::text::sm, 0xFFFFFFFFu);
    CHECK(rec.calls.size() == 1 && rec.calls[0].kind == 'T');
    CHECK(Near(rec.calls[0].y * 1080, 200 + (20 - 14 * 1.3308f) / 2, 1e-2f));   // half-leading
    CHECK(Near(ui.TextWidth("abcd", sv::text::sm), 4 * 7.0f, 1e-2f));          // 0.5 em each

    // Truncate keeps within the width and ends in "..."
    const std::string cut = ui.Truncate("A very long title indeed", 100, sv::text::sm);
    CHECK(cut.size() >= 3 && cut.substr(cut.size() - 3) == "...");
    CHECK(ui.TextWidth(cut, sv::text::sm) <= 100.01f);
    CHECK(ui.Truncate("Short", 100, sv::text::sm) == "Short");

    // Rounded rect: four corner textures and three rects that tile the box exactly.
    rec.calls.clear();
    ui.RoundedRect({100, 100, 200, 80}, 12, 0x09090BF0u);
    int images = 0, rects = 0;
    for (const Call& c : rec.calls) (c.kind == 'I' ? images : rects)++;
    CHECK(images == 4 && rects == 3);
    CHECK(Near(Area(rec.calls), 200 * 80, 0.5f));
    // Border: 4 ring corners and 4 one-pixel edges.
    rec.calls.clear();
    ui.RoundedBorder({100, 100, 200, 80}, 12, 0x27272AFFu);
    CHECK(rec.calls.size() == 8);
    // A radius larger than the box: a capsule (corners only as big as half the height).
    CHECK(sv::Ui::CornerRadius(100, {0, 0, 40, 6}) == 3);
    CHECK(sv::Ui::CornerRadius(7, {0, 0, 40, 40}) == 6);
    CHECK(sv::Ui::CornerRadius(1, {0, 0, 40, 40}) == 0);

    // Opacity scopes multiply alpha.
    rec.calls.clear();
    {
        sv::ScopedOpacity a(ui, 0.5f);
        ui.FillRect({0, 0, 10, 10}, 0xFFFFFFFFu);
    }
    ui.FillRect({0, 0, 10, 10}, 0xFFFFFFFFu);
    CHECK(rec.calls.size() == 2 && (rec.calls[0].c & 0xFF) == 128 && (rec.calls[1].c & 0xFF) == 255);

    // Snapping to a 2560x1440 screen keeps shared edges shared.
    ui.SetScreen(2560, 1440);
    const sv::Rect s = ui.Snap({10.2f, 10.2f, 33.3f, 7.7f});
    CHECK(Near(std::round(s.x * 4 / 3), s.x * 4 / 3) && Near(std::round(s.Right() * 4 / 3), s.Right() * 4 / 3));
    ui.SetScreen(1920, 1080);

    // Text the engine cannot draw: above U+00FF (its atlases hold U+0020..U+00FF only).
    CHECK(!sv::NeedsFallback("Caf\xC3\xA9 Motion"));                 // e acute: Latin-1, engine
    CHECK(sv::NeedsFallback("\xE7\xB5\x90\xE6\x9D\x9F band"));     // Han + Latin: all of it via the fallback
    CHECK(sv::NeedsFallback("\xD0\x9A\xD0\xB8\xD0\xBD\xD0\xBE")); // Cyrillic
    CHECK(sv::NeedsFallback("\xC5\x81\xC3\xB3" "d\xC5\xBA"));         // Latin Extended-A
    {
        FakeFallback fb;
        fb.fadeMs = 0;
        ui.SetTextFallback(&fb);
        const std::string jp = "\xE7\xB5\x90";   // one Han character (3 bytes = 3 fake clusters)
        CHECK(Near(ui.TextWidth(jp, sv::text::sm), 30));
        rec.calls.clear();
        ui.DrawText(jp, 100, 200, sv::text::sm, 0xFFFFFFFFu);
        CHECK(rec.calls.size() == 1 && rec.calls[0].kind == 'I');
        // Baseline: engine line top + ascent; the image's baseline at baselineY.
        const float engineTop = 200 + (20 - 14 * 1.3308f) / 2;
        CHECK(Near(rec.calls[0].y * 1080, std::round(engineTop + 15 - 18), 0.01f));
        CHECK(Near(rec.calls[0].x * 1920, 98, 0.01f));
        const std::string longer = jp + jp + jp;   // 9 clusters, 90 px
        CHECK(ui.Truncate(longer, 50, sv::text::sm) == longer.substr(0, 4) + "...");   // 40 + 6 <= 50
        ui.SetTextFallback(nullptr);
    }

    // Components return the rect they drew.
    const sv::Rect b = sv::Badge(ui, {10, 10}, "Spotify", {sv::BadgeVariant::Outline, sv::Rgb(0x1ED760)});
    CHECK(b.h == sv::kBadgeHeight && b.w > 20);
    sv::ButtonProps bp;
    bp.size = sv::ButtonSize::Icon;
    bp.icon = "play";
    const sv::Rect btn = sv::Button(ui, sv::Vec2{0, 0}, bp);
    CHECK(btn.w == 36 && btn.h == 36);
    const sv::Rect k = sv::Kbd(ui, {0, 0}, "[");
    CHECK(k.w == 20 && k.h == 20);
    sv::ToastProps tp;
    tp.title = "Title";
    tp.caption = "Now playing";
    tp.description = "Artist";
    tp.showImage = true;
    const sv::Rect t = sv::Toast(ui, tp, 1);
    CHECK(Near(t.Right(), 1920 - 24) && Near(t.y, 24) && t.w == 356 && t.h == 84);

    // Layout
    sv::Row row = sv::Row::In({0, 0, 400, 44}, sv::StackLength({36, 44, 36}, 10), 10);
    const sv::Rect r1 = row.Next(36), r2 = row.Next(44), r3 = row.Next(36);
    CHECK(Near(r1.x, (400 - 136) / 2.0f) && Near(r2.x, r1.Right() + 10) && Near(r3.Right(), 400 - 132));
    CHECK(Near(row.Used(), 136));

    // Animation
    sv::anim::Presence p;
    p.Update(true, 100, 200, 150);
    CHECK(Near(p.t, 0.5f) && p.Opacity() > 0.5f);
    p.Update(true, 200);
    CHECK(p.t == 1 && p.Slide(16) == 0);
    p.Update(false, 75, 200, 150);
    CHECK(Near(p.t, 0.5f) && p.Opacity() > 0.5f);
    CHECK(Near(sv::anim::EaseOutCubic(1), 1) && Near(sv::anim::EaseInOutCubic(0.5f), 0.5f));

    std::filesystem::remove_all(cache);
    if (g_fail) return 1;
    std::printf("shadcn-vi tests passed\n");
    return 0;
}
