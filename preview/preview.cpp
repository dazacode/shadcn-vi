// Renders shadcn-vi to PNGs at 1920x1080 with the GDI+ backend, over a blurred grey stand-in for a game scene:
//   docs/components.png   the component sheet
//   docs/player.png       the Spotify Radio player panel and toast (vi-spotify-radio's own layout code, compiled
//                         here with SR_UI_LAYOUT_ONLY when SHADCN_VI_PLAYER_UI is set)
//   preview <outDir> <cacheDir>
#include <shadcn_vi/backend_gdiplus.hpp>
#include <shadcn_vi/shadcn_vi.hpp>
#include <shadcn_vi/text_dwrite.hpp>

#include "gallery.hpp"

#include <cmath>
#include <cstdio>
#include <string>

#ifdef SHADCN_VI_PLAYER_UI
#define SR_UI_LAYOUT_ONLY 1
#include SHADCN_VI_PLAYER_UI
#endif

namespace {

constexpr int W = 1920, H = 1080;

// A soft out-of-focus scene: sky to ground gradient, a few big blurred shapes, film grain.
void Scene(Gdiplus::Bitmap& bmp, int variant) {
    Gdiplus::BitmapData d;
    Gdiplus::Rect all(0, 0, W, H);
    bmp.LockBits(&all, Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &d);
    struct Blob { float x, y, r, cr, cg, cb, k; };
    const Blob blobs[] = {
        {0.18f, 0.55f, 0.30f, 70, 92, 88, 0.85f},   {0.70f, 0.45f, 0.28f, 150, 160, 168, 0.55f},
        {0.92f, 0.18f, 0.22f, 190, 196, 200, 0.6f}, {0.45f, 0.95f, 0.35f, 40, 70, 82, 0.9f},
        {0.05f, 0.10f, 0.25f, 120, 132, 128, 0.6f}, {0.62f, 0.78f, 0.20f, 110, 150, 160, 0.5f},
    };
    unsigned seed = 12345u + static_cast<unsigned>(variant);
    for (int y = 0; y < H; ++y) {
        auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(d.Scan0) + y * d.Stride);
        const float v = static_cast<float>(y) / H;
        for (int x = 0; x < W; ++x) {
            const float u = static_cast<float>(x) / W;
            float r = 128 - 40 * v, g = 136 - 38 * v, b = 140 - 34 * v;   // grey-blue haze
            for (const Blob& bl : blobs) {
                const float dx = (u - bl.x) * 16.0f / 9.0f, dy = v - bl.y;
                const float w = bl.k * std::exp(-(dx * dx + dy * dy) / (bl.r * bl.r));
                r += (bl.cr - r) * w, g += (bl.cg - g) * w, b += (bl.cb - b) * w;
            }
            seed = seed * 1664525u + 1013904223u;
            const float n = (static_cast<float>((seed >> 24) & 0xFF) / 255.0f - 0.5f) * 6;
            auto c = [](float f) { return static_cast<std::uint32_t>(std::clamp(f, 0.0f, 255.0f)); };
            row[x] = 0xFF000000u | (c(r + n) << 16) | (c(g + n) << 8) | c(b + n);
        }
    }
    bmp.UnlockBits(&d);
}

// A stand-in album cover: a magenta / violet gradient with a few shapes.
std::wstring MakeCover(const std::wstring& dir) {
    Gdiplus::Bitmap img(300, 300, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&img);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::LinearGradientBrush bg(Gdiplus::Point(0, 0), Gdiplus::Point(300, 300), Gdiplus::Color(255, 88, 28, 135),
                                    Gdiplus::Color(255, 236, 72, 153));
    g.FillRectangle(&bg, 0, 0, 300, 300);
    Gdiplus::SolidBrush sun(Gdiplus::Color(230, 253, 224, 71));
    g.FillEllipse(&sun, 150, 40, 110, 110);
    Gdiplus::SolidBrush dark(Gdiplus::Color(200, 30, 10, 60));
    Gdiplus::Point hills[] = {{0, 300}, {0, 210}, {90, 160}, {170, 230}, {240, 180}, {300, 220}, {300, 300}};
    g.FillPolygon(&dark, hills, 7);
    CLSID png{};
    UINT n = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&n, &size);
    std::vector<BYTE> buf(size);
    auto* enc = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(n, size, enc);
    for (UINT i = 0; i < n; ++i)
        if (std::wstring(enc[i].MimeType) == L"image/png") png = enc[i].Clsid;
    const std::wstring path = dir + L"\\cover.png";
    img.Save(path.c_str(), &png, nullptr);
    return path;
}

// A white cover with black line art: the hardest case for masked corners.
std::wstring MakeWhiteCover(const std::wstring& dir) {
    Gdiplus::Bitmap img(300, 300, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&img);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.Clear(Gdiplus::Color(255, 246, 246, 244));
    Gdiplus::Pen pen(Gdiplus::Color(255, 20, 20, 20), 10);
    Gdiplus::SolidBrush black(Gdiplus::Color(255, 20, 20, 20));
    g.DrawEllipse(&pen, 90, 50, 120, 120);
    g.FillEllipse(&black, 120, 90, 20, 26);
    g.FillEllipse(&black, 160, 90, 20, 26);
    g.DrawLine(&pen, 150, 170, 150, 250);
    g.DrawLine(&pen, 150, 250, 100, 290);
    g.DrawLine(&pen, 150, 250, 200, 290);
    CLSID png{};
    UINT n = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&n, &size);
    std::vector<BYTE> buf(size);
    auto* enc = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(n, size, enc);
    for (UINT i = 0; i < n; ++i)
        if (std::wstring(enc[i].MimeType) == L"image/png") png = enc[i].Clsid;
    const std::wstring path = dir + L"\\cover_white.png";
    img.Save(path.c_str(), &png, nullptr);
    return path;
}

// Average colour of an image file (the mod does this with WIC).
sv::Color Average(const std::wstring& path) {
    Gdiplus::Bitmap b(path.c_str());
    unsigned sum[3] = {0, 0, 0}, n = 0;
    for (UINT y = 0; y < b.GetHeight(); y += 8)
        for (UINT x = 0; x < b.GetWidth(); x += 8) {
            Gdiplus::Color c;
            b.GetPixel(static_cast<INT>(x), static_cast<INT>(y), &c);
            sum[0] += c.GetR(), sum[1] += c.GetG(), sum[2] += c.GetB(), ++n;
        }
    return ((sum[0] / n) << 24) | ((sum[1] / n) << 16) | ((sum[2] / n) << 8) | 0xFFu;
}

std::string Narrow(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s += static_cast<char>(c < 128 ? c : '?');
    return s;
}

void Label(sv::Ui& ui, float x, float y, const char* s) {
    sv::MutedText(ui, {x, y}, s, {sv::text::xs});
}

void ComponentSheet(sv::Ui& ui, sv::Texture cover) {
    using namespace sv;
    const Theme& t = ui.theme;

    // Card 1: buttons
    Rect c1 = Card(ui, {80, 80, 860, 420});
    Rect in = c1.Inset(24);
    Text(ui, {in.x, in.y}, "Button", {text::lg.Medium()});
    MutedText(ui, {in.x, in.y + 28}, "Variants, sizes and states. Hover is the focused item.");
    float y = in.y + 72;
    const ButtonVariant vars[] = {ButtonVariant::Default, ButtonVariant::Secondary, ButtonVariant::Outline,
                                  ButtonVariant::Ghost, ButtonVariant::Destructive};
    const char* names[] = {"Default", "Secondary", "Outline", "Ghost", "Destructive"};
    const char* states[] = {"normal", "hover", "pressed", "disabled"};
    for (int s = 0; s < 4; ++s) Label(ui, in.x + 130 + s * 150, y - 24, states[s]);
    for (int v = 0; v < 5; ++v) {
        Label(ui, in.x, y + 10, names[v]);
        for (int s = 0; s < 4; ++s) {
            ButtonProps p;
            p.variant = vars[v];
            p.label = "Button";
            p.focused = s == 1;
            p.pressed = s == 2;
            p.disabled = s == 3;
            Button(ui, Vec2{in.x + 130 + s * 150, y}, p);
        }
        y += 48;
    }
    float x = in.x;
    y += 8;
    ButtonProps sm{ButtonVariant::Default, ButtonSize::Sm, "Small"};
    x = Button(ui, Vec2{x, y + 2}, sm).Right() + 12;
    ButtonProps lg{ButtonVariant::Default, ButtonSize::Lg, "Large"};
    x = Button(ui, Vec2{x, y - 2}, lg).Right() + 12;
    ButtonProps wi{ButtonVariant::Outline, ButtonSize::Default, "Play", "play"};
    x = Button(ui, Vec2{x, y}, wi).Right() + 12;
    ButtonProps ic{ButtonVariant::Outline, ButtonSize::Icon, {}, "music"};
    x = Button(ui, Vec2{x, y}, ic).Right() + 12;
    ButtonProps gh{ButtonVariant::Ghost, ButtonSize::Icon, {}, "shuffle"};
    gh.iconSize = 20;
    x = Button(ui, Vec2{x, y}, gh).Right() + 8;
    gh.active = true;
    gh.activeColor = Rgb(0x1ED760);
    x = Button(ui, Vec2{x, y}, gh).Right() + 8;
    gh.focused = true;
    gh.icon = "repeat-1";
    x = Button(ui, Vec2{x, y}, gh).Right() + 12;
    ButtonProps round{ButtonVariant::Default, ButtonSize::IconLg, {}, "play"};
    round.round = true;
    round.iconSize = 20;
    x = Button(ui, Vec2{x, y - 2}, round).Right() + 12;
    round.icon = "pause";
    round.focused = true;
    Button(ui, Vec2{x, y - 2}, round);

    // Card 2: badges, kbd, separator, avatar
    Rect c2 = Card(ui, {980, 80, 860, 420});
    in = c2.Inset(24);
    Text(ui, {in.x, in.y}, "Badge, Kbd, Avatar", {text::lg.Medium()});
    MutedText(ui, {in.x, in.y + 28}, "Display elements.");
    y = in.y + 72;
    x = in.x;
    x = Badge(ui, {x, y}, "Badge").Right() + 8;
    x = Badge(ui, {x, y}, "Secondary", {BadgeVariant::Secondary}).Right() + 8;
    x = Badge(ui, {x, y}, "Outline", {BadgeVariant::Outline}).Right() + 8;
    x = Badge(ui, {x, y}, "Destructive", {BadgeVariant::Destructive}).Right() + 8;
    x = Badge(ui, {x, y}, "Spotify", {BadgeVariant::Outline, Rgb(0x1ED760)}).Right() + 8;
    Badge(ui, {x, y}, "Live", {BadgeVariant::Secondary, Rgb(0xEF4444)});
    y += 44;
    x = in.x;
    x = KeyHint(ui, {x, y}, {"Ctrl", "K"}, "search").Right() + 20;
    x = KeyHint(ui, {x, y}, {"[", "]"}, "skip").Right() + 20;
    x = KeyHint(ui, {x, y}, {"Esc"}, "close").Right() + 20;
    KeyHint(ui, {x, y}, {"Shift", "?"}, "help");
    y += 40;
    Separator(ui, {in.x, y}, in.w);
    y += 24;
    x = in.x;
    Image(ui, {x, y, 64, 64}, cover);
    Image(ui, {x + 80, y, 64, 64}, cover, {32});
    Image(ui, {x + 160, y, 64, 64}, {});
    Image(ui, {x + 240, y + 12, 40, 40}, cover, {20});
    Image(ui, {x + 296, y + 12, 40, 40}, {}, {20, 0, "music"});
    // Type scale
    float ty = y;
    const float tx = in.x + 380;
    Text(ui, {tx, ty}, "text-lg semibold", {text::lg.Medium()});
    Text(ui, {tx, ty + 30}, "text-base: The quick brown fox", {text::base});
    Text(ui, {tx, ty + 56}, "text-sm: jumps over the lazy dog", {text::sm});
    MutedText(ui, {tx, ty + 78}, "text-xs muted-foreground: 0123456789", {text::xs});
    Text(ui, {tx, ty + 98}, "A long line that is too wide for its box gets truncated", {text::sm, 0, Align::Left, 300});
    y += 140;
    Separator(ui, {in.x, y}, in.w);
    // Icons
    y += 24;
    const char* icons[] = {"play", "pause", "skip-back", "skip-forward", "shuffle", "repeat", "repeat-1",
                           "volume", "volume-1", "volume-2", "volume-x", "music", "check", "x", "radio"};
    x = in.x;
    for (const char* n : icons) {
        ui.Icon(n, {x, y, 24, 24}, 24, t.foreground);
        ui.Icon(n, {x + 4, y + 32, 16, 16}, 16, t.mutedForeground);
        x += 44;
    }

    // Card 3: progress / slider
    Rect c3 = Card(ui, {80, 540, 860, 240});
    in = c3.Inset(24);
    Text(ui, {in.x, in.y}, "Progress, Slider", {text::lg.Medium()});
    MutedText(ui, {in.x, in.y + 28}, "Track, range and thumb. The range takes the brand colour.");
    y = in.y + 72;
    Progress(ui, {in.x, y, 380, 8}, 0.33f);
    Progress(ui, {in.x + 420, y, 380, 8}, 0.66f, {Rgb(0x1ED760)});
    y += 32;
    Slider(ui, {in.x, y, 380, 16}, 0.5f);
    SliderProps sp;
    sp.focused = true;
    Slider(ui, {in.x + 420, y, 380, 16}, 0.25f, sp);
    y += 40;
    SliderProps gp;
    gp.range = Rgb(0x1ED760);
    gp.trackHeight = 4;
    gp.thumbSize = 12;
    Slider(ui, {in.x, y, 380, 16}, 0.7f, gp);
    gp.thumb = false;
    Slider(ui, {in.x + 420, y, 380, 16}, 0.4f, gp);

    // Card 4: toast states
    Rect c4 = Card(ui, {980, 540, 860, 240});
    in = c4.Inset(24);
    Text(ui, {in.x, in.y}, "Toast (Sonner)", {text::lg.Medium()});
    MutedText(ui, {in.x, in.y + 28}, "Top right, 24 px margin. Fades and slides in from its edge.");
    // Shown in the real corner below.
    ToastProps tp;
    tp.caption = "Now playing";
    tp.title = "Virtuous";
    tp.description = "Mo Beats";
    tp.image = cover;
    tp.showImage = true;
    Toast(ui, tp, 1.0f);
    ToastProps t2;
    t2.title = "Event has been created";
    t2.description = "Sunday, December 03, 2023 at 9:00 AM";
    t2.position = ToastPosition::BottomRight;
    t2.descriptionType = text::sm;
    Toast(ui, t2, 1.0f);
    ToastProps t3 = t2;
    t3.position = ToastPosition::BottomLeft;
    t3.title = "Entering (presence 0.5)";
    Toast(ui, t3, 0.5f);
}

}  // namespace

int main(int argc, char** argv) {
    const std::wstring out = argc > 1 ? sv::GdiplusBackend::Wide(argv[1]) : L"docs";
    const std::wstring cache = argc > 2 ? sv::GdiplusBackend::Wide(argv[2]) : L"preview_cache";
    sv::GdiplusSession gdip;
    CreateDirectoryW(out.c_str(), nullptr);
    CreateDirectoryW(cache.c_str(), nullptr);
    const std::wstring coverPath = MakeCover(cache);

    {
        sv::GdiplusBackend be(W, H);
        Scene(be.bitmap(), 0);
        sv::Ui ui(be, sv::Theme::Zinc().WithBrand(sv::Rgb(0x1ED760)));
        if (!ui.Init(std::filesystem::path(cache) / "assets")) std::fprintf(stderr, "asset cache not writable\n");
        const sv::Texture cover = ui.LoadTexture(Narrow(coverPath));
        ComponentSheet(ui, cover);
        be.SavePng(out + L"\\components.png");

        // The SDK's advance table against GDI+'s real layout (the engine's text should match the table).
        const char* samples[] = {"Spotify", "Now playing", "The quick brown fox jumps", "0:42 / 3:15"};
        for (const char* s : samples)
            for (int face = 0; face < 2; ++face) {
                const float scale = sv::Ui::Scale({14, 20, face});
                const float table = be.TextWidth(s, scale, face) * W, real = be.MeasuredWidth(s, scale, face) * W;
                std::printf("width  %-28s face %d  table %6.1f px  gdi+ %6.1f px  (%+.1f%%)\n", s, face, table, real,
                            100.0f * (table - real) / real);
            }
    }

    // Every component (docs/components/<slug>.png), the galleries, the hero and docs/components.json.
    {
        gallery::g_cache = std::filesystem::path(cache) / "assets";
        const std::wstring dir = out + L"\\components";
        CreateDirectoryW(dir.c_str(), nullptr);
        auto entries = gallery::Entries();
        std::string json = "[\n";
        for (std::size_t i = 0; i < entries.size(); ++i) {
            auto& e = entries[i];
            if (std::string_view(e.slug) == "material") e.opts.backdrop = [](Gdiplus::Bitmap& b) { Scene(b, 0); };
            gallery::Shot(dir + L"\\" + sv::GdiplusBackend::Wide(e.slug) + L".png", e.opts, e.scene);
            auto esc = [](std::string_view v) {
                std::string o;
                for (char ch : v) {
                    if (ch == '"' || ch == '\\') o += '\\';
                    o += ch;
                }
                return o;
            };
            json += "  {\"slug\": \"" + esc(e.slug) + "\", \"name\": \"" + esc(e.name) + "\", \"description\": \"" +
                    esc(e.description) + "\", \"header\": \"include/shadcn_vi/" + esc(e.header) +
                    "\", \"preview\": \"docs/components/" + esc(e.slug) + ".png\"}" + (i + 1 < entries.size() ? ",\n" : "\n");
        }
        json += "]\n";
        FILE* fj = nullptr;
        if (_wfopen_s(&fj, (out + L"\\components.json").c_str(), L"wb") == 0 && fj) {
            std::fwrite(json.data(), 1, json.size(), fj);
            std::fclose(fj);
        }
        for (int dark = 0; dark < 2; ++dark) {
            gallery::Opts o;
            o.dark = dark != 0;
            o.crop = {60, 40, 1800, 1000};
            gallery::Shot(dir + (dark ? L"\\gallery-dark.png" : L"\\gallery-light.png"), o, gallery::GalleryScene);
        }
        gallery::Opts h;
        h.crop = {320, 220, 1280, 640};
        h.backdrop = gallery::HeroBackdrop;
        gallery::Shot(out + L"\\hero.png", h, gallery::HeroScene);
        std::printf("%zu component previews\n", entries.size());
    }

#ifdef SHADCN_VI_PLAYER_UI
    const std::wstring whitePath = MakeWhiteCover(cache);
    sv::DWriteText text;   // strings the engine's fonts cannot draw (Japanese, Korean, Russian below)
    text.SetCacheDir(std::filesystem::path(cache) / "text");
    text.fadeMs = 0;
    for (int shot = 0; shot < 3; ++shot) {
        // Three passes: the first queues the non-Latin strings, the next draws them (and queues truncated ones).
        for (int pass = 0; pass < 3; ++pass) {
            sv::GdiplusBackend be(W, H);
            Scene(be.bitmap(), 1);
            sv::Ui ui(be);
            ui.Init(std::filesystem::path(cache) / "assets");
            ui.SetTextFallback(&text);
            const std::wstring& coverFile = shot == 1 ? whitePath : coverPath;
            sr::ui::layout::Art art;
            art.cover = shot == 2 ? sv::Texture{} : ui.LoadTexture(Narrow(coverFile));
            art.tint = shot == 2 ? 0 : Average(coverFile);
            sr::media::Track t;
            t.present = true;
            t.playing = shot != 1;
            // Japanese title, a Latin artist next to it (baseline check); Korean; Russian.
            t.title = shot == 0 ? "\u30AE\u30BF\u30FC\u3068\u5B64\u72EC\u3068\u84BC\u3044\u60D1\u661F"
                    : shot == 1 ? "\uBC24\uC591\uAC31 (Bam Yang Gang) \uBE44\uBE44 \uB77C\uC774\uBE0C \uBC84\uC804"
                                : "\u0413\u0440\u0443\u043F\u043F\u0430 \u043A\u0440\u043E\u0432\u0438";
            t.artist = shot == 0 ? "kessoku band" : shot == 1 ? "\uBE44\uBE44 (BIBI)" : "\u041A\u0438\u043D\u043E";
            t.album = shot == 0 ? "\u7D50\u675F\u30D0\u30F3\u30C9" : shot == 1 ? "Bam Yang Gang" : "";
            t.positionMs = shot == 1 ? 19000 : 103000;
            t.durationMs = shot == 2 ? 0 : shot == 1 ? 90000 : 148000;
            t.sampledAtMs = 1000;
            t.shuffle = shot == 1;
            t.repeat = shot == 1 ? 1 : 0;
            t.canShuffle = t.canRepeat = true;
            sr::ui::Frame f;
            f.menuOpen = true;
            f.selected = true;
            f.realStation = false;   // draw the stand-in name lines where the game draws its own
            f.track = &t;
            f.volume = shot == 1 ? 0.4f : 0.85f;
            f.stationName = "Spotify";
            const sr::ui::Keys keys{"[", "'", "]", ";", "/", "-", "="};
            sr::ui::layout::Motion m;
            m.hints = shot == 0 ? 1.0f : 0.0f;                        // the hints show for a few seconds after opening
            m.artScale = t.playing ? 1.0f : 0.92f;
            if (shot == 1) m.pulse[static_cast<int>(sr::ui::Control::Next)] = 1.0f;   // a key tap at its deepest
            sr::ui::layout::Name(ui, f);
            sr::ui::layout::Panel(ui, f, keys, 1.0f, 1000, art, m);
            sr::ui::layout::Toast(ui, t, 1.0f, art);
            text.Flush();
            static const wchar_t* names[] = {L"\\player.png", L"\\player-paused.png", L"\\player-noart.png"};
            if (pass == 2) be.SavePng(out + names[shot]);
        }
    }
    text.Shutdown();
#endif
    std::printf("previews written\n");
    return 0;
}
