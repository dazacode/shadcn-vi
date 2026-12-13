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


void Themes() {
    const sv::Theme dark = sv::Theme::Preset("zinc"), light = sv::Theme::Preset("zinc", false);
    CHECK(dark.dark && !light.dark);
    CHECK(dark.background == sv::Rgb(0x09090B) && light.background == sv::Rgb(0xFFFFFF));
    CHECK(light.primary == sv::Rgb(0x18181B) && light.foreground == sv::Rgb(0x09090B));
    CHECK(sv::Theme::Preset("blue").primary == sv::Rgb(0x3B82F6) && sv::Theme::Preset("blue").ring == sv::Rgb(0x3B82F6));
    CHECK(sv::Theme::Preset("slate").background == sv::Rgb(0x020617));
    CHECK(sv::Theme::Preset("unknown").background == dark.background);
    for (auto name : sv::kThemePresets) CHECK(sv::Theme::Preset(name, false).background == sv::Rgb(0xFFFFFF));
}

// One frame with the given keys.
sv::Input Keys(double t) {
    sv::Input in;
    in.timeMs = t;
    return in;
}

void Ids() {
    Recorder rec;
    sv::Ui ui(rec);
    sv::Ctx c(ui);
    c.Begin(Keys(1));
    const sv::Id a = c.GetID("Save");
    CHECK(a == sv::HashId("Save"));                       // stable: a pure hash of the label at the root
    CHECK(c.GetID("Save") == a && c.GetID("Load") != a);
    c.PushID("toolbar");
    const sv::Id b = c.GetID("Save");
    CHECK(b != a);                                         // the ID stack makes equal labels distinct
    c.PushID(3);
    const sv::Id b3 = c.GetID("Save");
    c.PopID();
    c.PushID(4);
    CHECK(c.GetID("Save") != b3);
    c.PopID();
    c.PopID();
    CHECK(c.GetID("Save") == a);
    CHECK(c.GetID("Play###media") == c.GetID("Pause###media"));   // ### hashes only what follows
    CHECK(sv::VisibleLabel("Save##2") == "Save" && sv::VisibleLabel("Save") == "Save");
    c.End();
    c.Begin(Keys(2));
    CHECK(c.GetID("Save") == a);                          // the same next frame
    c.End();
}

void Focus(sv::Ui& ui) {
    sv::Ctx c(ui);
    const sv::Rect r1{0, 0, 100, 36}, r2{120, 0, 100, 36}, r3{0, 60, 100, 36};
    bool hit[3] = {};
    auto frame = [&](sv::Input in) {
        c.Begin(in);
        hit[0] = c.Item("one", r1).activated;
        hit[1] = c.Item("two", r2).activated;
        hit[2] = c.Item("three", r3, sv::kFocusable | sv::kDisabled).activated;
        c.End();
    };
    double t = 0;
    frame(Keys(t += 16));                    // the first frame registers the items
    CHECK(c.Focus() == 0);
    sv::Input in = Keys(t += 16);
    in.tab = true;
    frame(in);
    CHECK(c.Focus() == c.GetID("one"));       // Tab: the first item in submission order
    in = Keys(t += 16), in.tab = true;
    frame(in);
    CHECK(c.Focus() == c.GetID("two"));
    in = Keys(t += 16), in.tab = true;
    frame(in);
    CHECK(c.Focus() == c.GetID("one"));       // wraps, skipping the disabled item
    in = Keys(t += 16), in.shiftTab = true;
    frame(in);
    CHECK(c.Focus() == c.GetID("two"));
    in = Keys(t += 16), in.left = true;
    frame(in);
    CHECK(c.Focus() == c.GetID("one"));       // spatial: Left goes to the item on the left
    in = Keys(t += 16), in.right = true;
    frame(in);
    CHECK(c.Focus() == c.GetID("two"));
    in = Keys(t += 16), in.accept = true;
    frame(in);
    CHECK(hit[1] && !hit[0]);                 // Enter activates the focused item only
    in = Keys(t += 16), in.space = true;
    frame(in);
    CHECK(hit[1]);                            // Space too (outside text fields)

    // A capturing popup takes focus and gives it back when it closes.
    bool open = true;
    auto popupFrame = [&](sv::Input i) {
        c.Begin(i);
        c.Item("one", r1);
        c.Item("two", r2);
        if (open) {
            c.BeginOverlay(77, 100, true, {300, 0, 200, 100});
            c.Item("menu-a", {300, 0, 200, 30});
            c.Item("menu-b", {300, 30, 200, 30});
            c.EndOverlay();
            if (c.Dismissed(77)) open = false;
        }
        c.End();
    };
    popupFrame(Keys(t += 16));
    popupFrame(Keys(t += 16));
    CHECK(c.Focus() == c.GetID("menu-a"));
    in = Keys(t += 16), in.down = true;
    popupFrame(in);
    CHECK(c.Focus() == c.GetID("menu-b"));
    in = Keys(t += 16), in.left = true;
    popupFrame(in);
    CHECK(c.Focus() == c.GetID("menu-b"));    // nothing in the popup to the left; never leaves it
    in = Keys(t += 16), in.tab = true;
    popupFrame(in);
    CHECK(c.Focus() == c.GetID("menu-a"));    // Tab cycles inside the popup
    in = Keys(t += 16), in.back = true;
    popupFrame(in);
    CHECK(!open);
    popupFrame(Keys(t += 16));                // the popup was still drawn in the frame Esc closed it
    popupFrame(Keys(t += 16));
    CHECK(c.Focus() == c.GetID("two"));       // back to what had focus before

    // A text field keeps Space and Backspace; elsewhere Backspace (pad Circle on PS5) is Back.
    sv::TextState st;
    auto fieldFrame = [&](sv::Input i) {
        c.Begin(i);
        sv::TextInput(c, "name", {0, 0, 200, 36}, st);
        c.End();
    };
    fieldFrame(Keys(t += 16));
    in = Keys(t += 16), in.tab = true;
    fieldFrame(in);
    in = Keys(t += 16), in.text = "ab c", in.space = true;
    fieldFrame(in);
    CHECK(st.text == "ab c");
    in = Keys(t += 16), in.backspace = true;
    fieldFrame(in);
    CHECK(st.text == "ab ");
}

void Layers(sv::Ui& ui, Recorder& rec) {
    sv::Ctx c(ui);
    rec.calls.clear();
    c.Begin(Keys(16));
    c.BeginOverlay(5, 100, false);
    ui.FillRect({0, 0, 10, 10}, 0xFF0000FFu);
    c.EndOverlay();
    ui.FillRect({0, 0, 10, 10}, 0x00FF00FFu);
    CHECK(rec.calls.size() == 1);             // the overlay is deferred
    c.End();
    CHECK(rec.calls.size() == 2 && rec.calls[0].c == 0x00FF00FFu && rec.calls[1].c == 0xFF0000FFu);
}

void TextEditing() {
    sv::TextState st;
    sv::Input in;
    in.text = "hello world";
    CHECK(sv::ApplyEdit(st, in) && st.text == "hello world" && st.caret == 11);
    in = {}, in.ctrl = true, in.left = true;
    sv::ApplyEdit(st, in);
    CHECK(st.caret == 6);                     // Ctrl+Left: to the word's start
    in = {}, in.shift = true, in.end = true;
    sv::ApplyEdit(st, in);
    CHECK(st.SelStart() == 6 && st.SelEnd() == 11);
    in = {}, in.text = "there";
    sv::ApplyEdit(st, in);
    CHECK(st.text == "hello there" && st.caret == 11 && !st.HasSelection());   // typing replaces the selection
    st.Set("caf\xC3\xA9");                    // "cafe" with e acute (2 bytes)
    in = {}, in.backspace = true;
    sv::ApplyEdit(st, in);
    CHECK(st.text == "caf" && st.caret == 3); // one code point, never half of one
    in = {}, in.left = true;
    sv::ApplyEdit(st, in);
    in = {}, in.del = true;
    sv::ApplyEdit(st, in);
    CHECK(st.text == "ca" && st.caret == 2);
    in = {}, in.selectAll = true;
    sv::ApplyEdit(st, in);
    in = {}, in.backspace = true;
    sv::ApplyEdit(st, in);
    CHECK(st.text.empty() && st.caret == 0);
    sv::EditOptions digits;
    digits.digitsOnly = true;
    digits.maxChars = 4;
    in = {}, in.text = "1a2b3c4d5";
    sv::ApplyEdit(st, in, digits);
    CHECK(st.text == "1234");                 // Input OTP: digits, at most four
    sv::EditOptions multi;
    multi.multiline = true;
    st.Set("one");
    in = {}, in.accept = true;
    sv::ApplyEdit(st, in, multi);
    in = {}, in.text = "two";
    sv::ApplyEdit(st, in, multi);
    CHECK(st.text == "one\ntwo");
    in = {}, in.home = true;
    sv::ApplyEdit(st, in, multi);
    CHECK(st.caret == 4);                     // Home: the line's start
}

void TableSorting() {
    const std::vector<std::vector<std::string>> rows = {
        {"success", "ken99@example.com", "$316.00"},
        {"success", "Abe45@example.com", "$242.00"},
        {"processing", "Monserrat44@example.com", "$837.00"},
        {"failed", "carmella@example.com", "$1,721.00"},
    };
    const sv::DataColumn cols[] = {{"Status"}, {"Email", 0, sv::Align::Left, true}, {"Amount", 0, sv::Align::Right, true, true}};
    auto order = sv::DataTableRows(rows, cols, "", 1, -1, false);
    CHECK((order == std::vector<int>{0, 1, 2, 3}));
    order = sv::DataTableRows(rows, cols, "", 1, 1, false);
    CHECK((order == std::vector<int>{1, 3, 0, 2}));          // case-insensitive text order
    order = sv::DataTableRows(rows, cols, "", 1, 2, true);
    CHECK((order == std::vector<int>{3, 2, 0, 1}));          // by amount, "$1,721.00" as 1721
    order = sv::DataTableRows(rows, cols, "EXAMPLE.COM", 1, 2, false);
    CHECK(order.size() == 4 && order.front() == 1);
    order = sv::DataTableRows(rows, cols, "mon", 1, -1, false);
    CHECK((order == std::vector<int>{2}));                    // filter: contains, any case
    order = sv::DataTableRows(rows, cols, "succ", 0, 0, false);
    CHECK((order == std::vector<int>{0, 1}));                 // stable among equal keys
    CHECK(sv::CellNumber("$1,250.50") == 1250.5 && sv::CellNumber("-3 %") == -3 && sv::CellNumber("n/a") == 0);
}

void CalendarMaths() {
    CHECK(sv::DaysFromCivil({1970, 1, 1}) == 0);
    CHECK(sv::DaysFromCivil({2000, 3, 1}) == 11017);
    CHECK((sv::CivilFromDays(11017) == sv::Date{2000, 3, 1}));
    CHECK(sv::Weekday({1970, 1, 1}) == 4);                   // Thursday
    CHECK(sv::Weekday({2025, 6, 1}) == 0);                   // Sunday
    CHECK(sv::Weekday({1969, 12, 31}) == 3);                 // before the epoch too
    CHECK(sv::DaysInMonth(2024, 2) == 29 && sv::DaysInMonth(2025, 2) == 28 && sv::DaysInMonth(2000, 2) == 29 &&
          sv::DaysInMonth(1900, 2) == 28);
    CHECK((sv::AddDays({2024, 2, 28}, 1) == sv::Date{2024, 2, 29}));
    CHECK((sv::AddDays({2024, 12, 31}, 1) == sv::Date{2025, 1, 1}));
    CHECK((sv::AddDays({2025, 1, 1}, -1) == sv::Date{2024, 12, 31}));
    CHECK((sv::AddMonths({2024, 1, 31}, 1) == sv::Date{2024, 2, 29}));   // clamped to the month
    CHECK((sv::AddMonths({2025, 12, 15}, 1) == sv::Date{2026, 1, 15}));
    CHECK((sv::AddMonths({2025, 1, 15}, -1) == sv::Date{2024, 12, 15}));
    CHECK((sv::AddMonths({2025, 3, 31}, -13) == sv::Date{2024, 2, 29}));
    CHECK((sv::CalendarGridStart({2025, 6, 17}) == sv::Date{2025, 6, 1}));   // June 2025 starts on a Sunday
    CHECK((sv::CalendarGridStart({2025, 7, 4}) == sv::Date{2025, 6, 29}));
    for (long z = -800; z < 800; z += 37) CHECK(sv::DaysFromCivil(sv::CivilFromDays(z)) == z);
    CHECK(sv::FormatDate({2025, 6, 1}) == "June 1st, 2025" && sv::FormatDate({2025, 6, 12}) == "June 12th, 2025" &&
          sv::FormatDate({2025, 6, 22}) == "June 22nd, 2025");
}

void CommandFiltering() {
    CHECK(sv::CommandScore("Calendar", "") == 1);
    CHECK(sv::CommandScore("Calendar", "cal") > 0);
    CHECK(sv::CommandScore("Calendar", "cdr") > 0);             // in order, with gaps
    CHECK(sv::CommandScore("Calendar", "rac") == 0);            // out of order
    CHECK(sv::CommandScore("Calendar", "x") == 0);
    CHECK(sv::CommandScore("Calendar", "cal") > sv::CommandScore("Calculator", "clr"));
    CHECK(sv::CommandScore("Search Emoji", "emo") > sv::CommandScore("Lemonade", "emo"));   // word start beats middle
    const sv::CommandItem sugg[] = {{"calendar", "Calendar"}, {"smile", "Search Emoji"}, {"", "Calculator"}};
    const sv::CommandItem sett[] = {{"user", "Profile"}, {"credit-card", "Billing"}, {"settings", "Settings"}};
    const sv::CommandGroup groups[] = {{"Suggestions", sugg}, {"Settings", sett}};
    auto rows = sv::CommandFilter(groups, "");
    CHECK(rows.size() == 8);                                    // two headings + six items
    rows = sv::CommandFilter(groups, "cal");
    CHECK(rows.size() == 3 && rows[0].second == -1 && rows[1].second == 0 && rows[2].second == 2);
    rows = sv::CommandFilter(groups, "set");
    CHECK(rows.size() == 2 && rows[0].first == 1 && rows[1].second == 2);
    CHECK(sv::CommandFilter(groups, "zzz").empty());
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
                             "volume-2", "volume-x", "music", "check", "chevron-down", "chevron-right", "x",
                             "search", "calendar", "circle", "dot", "more-horizontal", "arrow-up-down", "info",
                             "alert-triangle", "circle-check", "loader", "grip-vertical", "inbox"})
        for (int s : sv::kIconSizes) CHECK(names.count("icon_" + std::string(icon) + "_" + std::to_string(s)));
    for (int d : sv::kDiscSizes) CHECK(names.count("disc_" + std::to_string(d)) && names.count("circle_" + std::to_string(d)));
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
    CHECK(sv::Ui::CornerRadius(7, {0, 0, 40, 40}) == 7);
    CHECK(sv::Ui::CornerRadius(33, {0, 0, 80, 80}) == 32);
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

    Themes();
    Ids();
    Focus(ui);
    Layers(ui, rec);
    TextEditing();
    TableSorting();
    CalendarMaths();
    CommandFiltering();

    std::filesystem::remove_all(cache);
    if (g_fail) return 1;
    std::printf("shadcn-vi tests passed\n");
    return 0;
}
