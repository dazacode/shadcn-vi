// The per-component previews (docs/components/<slug>.png, 1200x700), the galleries (gallery-dark.png, gallery-light.png)
// and the hero (docs/hero.png, 1280x640). Each scene runs a few frames through a real Ctx (so focus, popups and
// layers behave as in the game) and the last frame is cropped from the 1920x1080 canvas.
#pragma once
#include <shadcn_vi/backend_gdiplus.hpp>
#include <shadcn_vi/shadcn_vi.hpp>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace gallery {

using sv::Rect;
using sv::Vec2;

// The canvas: a 1200x700 crop from the middle of the screen (dialogs centre on the screen, so on the crop too).
constexpr Rect kCanvas{360, 190, 1200, 700};

struct Opts {
    bool dark = true;
    std::string_view preset = "zinc";
    Rect crop = kCanvas;
    bool mouse = false;     // a pointer at `at` (hover states)
    Vec2 at{};
    int frames = 5;
    std::function<void(Gdiplus::Bitmap&)> backdrop;   // instead of the theme's background
};
using Scene = std::function<void(sv::Ctx&, Rect, int frame)>;

inline std::filesystem::path g_cache;

inline void Shot(const std::wstring& file, const Opts& o, const Scene& scene) {
    sv::GdiplusBackend be(1920, 1080);
    sv::Ui ui(be, sv::Theme::Preset(o.preset, o.dark));
    ui.Init(g_cache);
    sv::Ctx c(ui);
    for (int f = 0; f < o.frames; ++f) {
        if (o.backdrop) o.backdrop(be.bitmap());
        else ui.FillRect({0, 0, 1920, 1080}, ui.theme.background);
        sv::Input in;
        in.timeMs = 1000.0 + 400.0 * f;
        if (o.mouse) in.hasMouse = true, in.mouse = o.at;
        c.Begin(in);
        scene(c, o.crop, f);
        c.End();
    }
    if (!be.SavePng(file, o.crop)) std::fprintf(stderr, "could not write %ls\n", file.c_str());
}

// Focus `label` (in the current ID scope) from the second frame on.
inline void Focus(sv::Ctx& c, int frame, std::string_view label) {
    if (frame == 1) c.SetFocus(c.GetID(label));
}
inline sv::ButtonProps BP(sv::ButtonVariant v, std::string_view label, std::string_view icon = {},
                          sv::ButtonSize s = sv::ButtonSize::Default) {
    sv::ButtonProps p;
    p.variant = v, p.label = label, p.icon = icon, p.size = s;
    return p;
}
inline void Caption(sv::Ui& ui, float cx, float y, std::string_view s) {
    ui.DrawText(s, cx, y, sv::text::xs, ui.theme.mutedForeground, sv::Align::Center);
}
inline void CaptionL(sv::Ui& ui, float x, float y, std::string_view s) {
    ui.DrawText(s, x, y, sv::text::xs, ui.theme.mutedForeground);
}

// ---- shared data ------------------------------------------------------------------------------------------------------
inline const float kDesktop[] = {186, 305, 237, 73, 209, 214};
inline const float kMobile[] = {80, 200, 120, 190, 130, 140};
inline const std::string_view kMonths[] = {"January", "February", "March", "April", "May", "June"};
inline const std::string_view kMonthsShort[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun"};
inline const float kVisitors[] = {222, 97, 167, 242, 373, 301, 245, 409, 59, 261, 327, 292, 342, 137, 120, 138, 446, 364,
                                  243, 89, 137, 224, 138, 387, 215, 75, 383, 122, 315, 454};
inline const float kVisitorsM[] = {150, 180, 120, 260, 290, 340, 180, 320, 110, 190, 350, 210, 380, 220, 170, 190, 360,
                                   410, 180, 150, 200, 170, 230, 290, 250, 130, 420, 180, 240, 380};
inline const std::string_view kDays[] = {"Apr 1", "Apr 2", "Apr 3", "Apr 4", "Apr 5", "Apr 6", "Apr 7", "Apr 8",
                                         "Apr 9", "Apr 10", "Apr 11", "Apr 12", "Apr 13", "Apr 14", "Apr 15", "Apr 16",
                                         "Apr 17", "Apr 18", "Apr 19", "Apr 20", "Apr 21", "Apr 22", "Apr 23", "Apr 24",
                                         "Apr 25", "Apr 26", "Apr 27", "Apr 28", "Apr 29", "Apr 30"};

inline std::vector<std::vector<std::string>> Payments() {
    return {{"Success", "ken99@example.com", "$316.00"},       {"Success", "abe45@example.com", "$242.00"},
            {"Processing", "monserrat44@example.com", "$837.00"}, {"Success", "silas22@example.com", "$874.00"},
            {"Failed", "carmella@example.com", "$721.00"},     {"Pending", "jason78@example.com", "$450.00"},
            {"Success", "sarah23@example.com", "$1,280.00"},   {"Processing", "mike.r@example.com", "$96.00"}};
}

// ---- the scenes -------------------------------------------------------------------------------------------------------
struct Entry {
    const char* slug;
    const char* name;
    const char* description;
    const char* header;
    Opts opts;
    Scene scene;
};

inline std::vector<Entry> Entries() {
    using namespace sv;
    std::vector<Entry> e;
    auto add = [&](const char* slug, const char* name, const char* desc, const char* header, Scene s, Opts o = {}) {
        e.push_back({slug, name, desc, header, o, std::move(s)});
    };

    add("accordion", "Accordion", "A vertically stacked set of interactive headings that each reveal a section of content.",
        "controls.hpp", [](Ctx& c, Rect r, int f) {
            static const AccordionItem items[] = {
                {"Product Information", "Our flagship product combines cutting-edge technology with sleek design. Built with premium materials, it offers unparalleled performance and reliability."},
                {"Shipping Details", "We offer worldwide shipping through trusted courier partners. Standard delivery takes 3-5 business days."},
                {"Return Policy", "We stand behind our products with a comprehensive 30-day return policy."}};
            int open = 0;
            c.PushID("faq");
            c.PushID(1);
            Focus(c, f, "trigger");
            c.PopID();
            c.PopID();
            Accordion(c, "faq", {r.CenterX() - 280, r.y + 150, 560, 0}, items, open);
        });

    add("alert", "Alert", "Displays a callout for user attention.", "display.hpp", [](Ctx& c, Rect r, int) {
        const float w = 560, x = r.CenterX() - w / 2;
        float y = r.y + 150;
        AlertProps a{AlertVariant::Default, "circle-check", "Success! Your changes have been saved",
                     "This is an alert with icon, title and description."};
        y += Alert(c.ui, {x, y, w, 0}, a).h + 16;
        a = {AlertVariant::Default, "info", "This Alert has a title and an icon. No description.", {}};
        y += Alert(c.ui, {x, y, w, 0}, a).h + 16;
        a = {AlertVariant::Destructive, "alert-triangle", "Unable to process your payment.",
             "Please verify your billing information and try again."};
        Alert(c.ui, {x, y, w, 0}, a);
    });

    add("alert-dialog", "Alert Dialog", "A modal dialog that interrupts the user with important content and expects a response.",
        "overlays.hpp", [](Ctx& c, Rect r, int) {
            Button(c, Vec2{r.CenterX() - 60, r.CenterY() - 18}, BP(ButtonVariant::Outline, "Show Dialog"));
            bool open = true;
            AlertDialog(c, "confirm", open, "Are you absolutely sure?",
                        "This action cannot be undone. This will permanently delete your account and remove your data from our servers.");
        });

    add("aspect-ratio", "Aspect Ratio", "Displays content within a desired ratio.", "display.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        const Rect box = AspectRatio({r.CenterX() - 240, r.y + 160, 480, 380}, 16.0f / 9.0f);
        ui.RoundedRect(box, ui.theme.RadiusLg(), ui.theme.muted);
        // A stand-in photo: a dusk gradient in bands.
        for (int i = 0; i < 27; ++i) {
            const float k = static_cast<float>(i) / 26;
            const float y0 = std::round(box.y + box.h * static_cast<float>(i) / 27);
            const float y1 = std::round(box.y + box.h * static_cast<float>(i + 1) / 27);
            ui.FillRect({box.x, y0, box.w, y1 - y0}, Mix(Rgb(0x3B1D5A), Rgb(0xF2994A), k * k));
        }
        ui.CornerMask(box, ui.theme.RadiusLg(), ui.theme.background);
        Caption(ui, box.CenterX(), box.Bottom() + 16, "ratio={16 / 9}");
    });

    add("avatar", "Avatar", "An image element with a fallback for representing the user.", "display.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        const float y = r.CenterY() - 20;
        const Texture cover = ui.LoadTexture((g_cache.parent_path() / "cover.png").string());
        Avatar(ui, {r.CenterX() - 220, y}, cover, {40});
        Avatar(ui, {r.CenterX() - 150, y}, {}, {40, "CN"});
        Avatar(ui, {r.CenterX() - 80, y}, cover, {40, {}, 0, false});
        const AvatarItem group[] = {{cover, "CN"}, {{}, "LR"}, {{}, "ER"}};
        AvatarGroup(ui, {r.CenterX() + 10, y}, group, 40, 3);
        Caption(ui, r.CenterX() - 200, y + 56, "Avatar");
        Caption(ui, r.CenterX() - 130, y + 56, "Fallback");
        Caption(ui, r.CenterX() - 60, y + 56, "Rounded");
        Caption(ui, r.CenterX() + 80, y + 56, "AvatarGroup");
    });

    add("badge", "Badge", "Displays a badge or a component that looks like a badge.", "components.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        float x = r.CenterX() - 230;
        const float y = r.CenterY() - 30;
        x = Badge(ui, {x, y}, "Badge").Right() + 8;
        x = Badge(ui, {x, y}, "Secondary", {BadgeVariant::Secondary}).Right() + 8;
        x = Badge(ui, {x, y}, "Destructive", {BadgeVariant::Destructive}).Right() + 8;
        Badge(ui, {x, y}, "Outline", {BadgeVariant::Outline});
        x = r.CenterX() - 170;
        x = Badge(ui, {x, y + 40}, "Verified", {BadgeVariant::Secondary, Rgb(0x3B82F6)}).Right() + 8;
        x = Badge(ui, {x, y + 40}, "8", {BadgeVariant::Default}).Right() + 8;
        x = Badge(ui, {x, y + 40}, "99", {BadgeVariant::Destructive}).Right() + 8;
        Badge(ui, {x, y + 40}, "Online", {BadgeVariant::Outline, Rgb(0x22C55E)});
    });

    add("breadcrumb", "Breadcrumb", "Displays the path to the current resource using a hierarchy of links.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static const std::string_view a[] = {"Home", "Components", "Breadcrumb"};
            static const std::string_view b[] = {"Home", "...", "Docs", "Components", "Breadcrumb"};
            c.PushID("b");
            c.PushID(1);
            Focus(c, f, "link");
            c.PopID();
            c.PopID();
            Breadcrumb(c, "a", {r.CenterX() - 140, r.CenterY() - 40}, a);
            Breadcrumb(c, "b", {r.CenterX() - 190, r.CenterY() + 20}, b);
        });

    add("button", "Button", "Displays a button or a component that looks like a button.", "controls.hpp", [](Ctx& c, Rect r, int f) {
        Ui& ui = c.ui;
        float x = r.CenterX() - 300, y = r.y + 200;
        const ButtonVariant vs[] = {ButtonVariant::Default, ButtonVariant::Secondary, ButtonVariant::Destructive,
                                    ButtonVariant::Outline, ButtonVariant::Ghost, ButtonVariant::Link};
        const char* names[] = {"Default", "Secondary", "Destructive", "Outline", "Ghost", "Link"};
        for (int i = 0; i < 6; ++i) {
            Button(c, Vec2{x, y}, BP(vs[i], names[i]));
            x += ButtonWidth(ui, BP(vs[i], names[i])) + 12;
        }
        y += 72;
        x = r.CenterX() - 300;
        Focus(c, f, "Focused");
        const ButtonSize sizes[] = {ButtonSize::Sm, ButtonSize::Default, ButtonSize::Lg};
        const char* sn[] = {"Small", "Default", "Large"};
        for (int i = 0; i < 3; ++i) {
            const ButtonProps p = BP(ButtonVariant::Outline, sn[i], {}, sizes[i]);
            Button(c, Vec2{x, y + (40 - ButtonHeight(sizes[i])) / 2}, p);
            x += ButtonWidth(ui, p) + 12;
        }
        Button(c, Vec2{x, y + 2}, BP(ButtonVariant::Outline, {}, "chevron-right", ButtonSize::Icon));
        x += 48;
        Button(c, Vec2{x, y + 2}, BP(ButtonVariant::Default, "New Branch", "plus"));
        x += ButtonWidth(ui, BP(ButtonVariant::Default, "New Branch", "plus")) + 12;
        sv::ButtonProps round = BP(ButtonVariant::Secondary, {}, "heart", ButtonSize::Icon);
        round.round = true;
        Button(c, Vec2{x, y + 2}, round, "round");
        y += 72;
        x = r.CenterX() - 300;
        Button(c, Vec2{x, y}, BP(ButtonVariant::Default, "Focused"));
        x += ButtonWidth(ui, BP(ButtonVariant::Default, "Focused")) + 12;
        sv::ButtonProps dis = BP(ButtonVariant::Default, "Disabled");
        dis.disabled = true;
        Button(c, Vec2{x, y}, dis);
        x += ButtonWidth(ui, dis) + 12;
        sv::ButtonProps load = BP(ButtonVariant::Outline, "Please wait", "loader");
        load.disabled = true;
        Button(ui, Vec2{x, y}, load);
        Caption(ui, r.CenterX(), r.y + 176 - 8, "Variants");
        CaptionL(ui, r.CenterX() - 300, y + 52, "Focused (keyboard / pad), disabled, loading");
    });

    add("button-group", "Button Group", "A container that groups related buttons together with consistent styling.",
        "controls.hpp", [](Ctx& c, Rect r, int f) {
            const ButtonProps a[] = {BP(ButtonVariant::Outline, "Archive"), BP(ButtonVariant::Outline, "Report"),
                                     BP(ButtonVariant::Outline, "Snooze")};
            const ButtonProps b[] = {BP(ButtonVariant::Outline, {}, "chevron-left", ButtonSize::Icon),
                                     BP(ButtonVariant::Outline, "Page 2"),
                                     BP(ButtonVariant::Outline, {}, "chevron-right", ButtonSize::Icon)};
            const ButtonProps v[] = {BP(ButtonVariant::Outline, {}, "plus", ButtonSize::Icon),
                                     BP(ButtonVariant::Outline, {}, "minus", ButtonSize::Icon)};
            c.PushID(1);
            Focus(c, f, "Report");
            c.PopID();
            ButtonGroup(c, {r.CenterX() - 220, r.CenterY() - 60}, a);
            ButtonGroup(c, {r.CenterX() - 220, r.CenterY() + 10}, b);
            ButtonGroup(c, {r.CenterX() + 150, r.CenterY() - 60}, v, true);
        });

    add("calendar", "Calendar", "A date field component that allows users to enter and edit dates.", "data.hpp",
        [](Ctx& c, Rect r, int f) {
            static CalendarState single, range;
            if (f == 0) {
                single = {};
                single.month = {2025, 6, 1};
                single.selected = {2025, 6, 12};
                single.cursor = {2025, 6, 18};
                range = {};
                range.month = {2025, 6, 1};
                range.rangeStart = {2025, 6, 9};
                range.rangeEnd = {2025, 6, 20};
                range.cursor = {2025, 6, 20};
            }
            CalendarProps p;
            p.today = {2025, 6, 24};
            c.PushID("one");
            Focus(c, f, "grid");
            c.PopID();
            Calendar(c, "one", {r.CenterX() - kCalendarW - 24, r.CenterY() - kCalendarH / 2}, single, p);
            p.mode = CalendarMode::Range;
            Calendar(c, "two", {r.CenterX() + 24, r.CenterY() - kCalendarH / 2}, range, p);
            Caption(c.ui, r.CenterX() - kCalendarW / 2 - 24, r.CenterY() + kCalendarH / 2 + 12, "Single (keyboard cursor on the 18th)");
            Caption(c.ui, r.CenterX() + kCalendarW / 2 + 24, r.CenterY() + kCalendarH / 2 + 12, "Range");
        });

    add("card", "Card", "Displays a card with header, content, and footer.", "display.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        const Rect card{r.CenterX() - 190, r.y + 150, 380, 392};
        Card(ui, card);
        Rect body = card.Inset(24);
        CardHeader(ui, body, "Login to your account", "Enter your email below to login to your account");
        static TextState email, pass;
        Column col(body.x, body.y, body.w, 24);
        TextInput(c, "email", Field(ui, col, 36, {"Email"}), email, {"m@example.com"});
        const Rect pr = Field(ui, col, 36, {"Password"});
        ui.DrawText("Forgot your password?", pr.Right(), pr.y - 29, text::sm, ui.theme.foreground, Align::Right);
        TextInput(c, "password", pr, pass);
        const Rect b1{body.x, card.Bottom() - 24 - 36 - 8 - 36, body.w, 36};
        Button(c, b1, BP(ButtonVariant::Default, "Login"));
        Button(c, Rect{body.x, b1.Bottom() + 8, body.w, 36}, BP(ButtonVariant::Outline, "Login with Google"));
    });

    add("carousel", "Carousel", "A carousel with motion and swipe built using Embla.", "controls.hpp", [](Ctx& c, Rect r, int f) {
        static int index = 0;
        if (f == 0) index = 1;
        Focus(c, f, "viewport");
        c.PushID("slides");
        if (f == 1) c.SetFocus(c.GetID("viewport"));
        c.PopID();
        auto slide = [](Ui& ui, Rect s, int i) {
            Card(ui, s, {-1, 0, 0, -1, false});
            ui.DrawText(std::to_string(i + 1), s.CenterX(), s.CenterY() - 24, {36, 48, font::Bold}, ui.theme.foreground, Align::Center);
        };
        CarouselProps p;
        Carousel(c, "slides", {r.CenterX() - 140, r.y + 150, 280, 280}, 5, index, slide, p);
        CarouselProps p3;
        p3.perView = 3;
        p3.gap = 12;
        p3.arrows = false;
        p3.dots = true;
        static int i3 = 0;
        Carousel(c, "three", {r.CenterX() - 220, r.y + 480, 440, 120}, 6, i3, slide, p3);
    });

    add("chart", "Chart", "Bar, line and area charts with a tooltip, from your theme's chart colours.", "data.hpp",
        [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            const ChartSeries bars[] = {{"Desktop", kDesktop}, {"Mobile", kMobile}};
            const float w = 360, h = 300, y = r.y + 170;
            const Rect cards[] = {{r.x + 24, y - 72, w, h + 128}, {r.x + 420, y - 72, w, h + 128}, {r.x + 816, y - 72, w, h + 128}};
            const char* titles[] = {"Bar Chart - Multiple", "Line Chart", "Area Chart - Stacked"};
            for (int i = 0; i < 3; ++i) {
                Card(ui, cards[i]);
                Rect b = cards[i].Inset(24);
                CardHeader(ui, b, titles[i], "January - June 2025");
            }
            ChartProps p;
            p.series = bars;
            p.labels = kMonthsShort;
            static int hl = -1;
            if (f == 1) c.SetFocus(c.GetID("bars"));
            Chart(c, "bars", {r.x + 48, y + 20, w - 48, h - 40}, ChartKind::Bar, p, hl);
            ChartProps lp = p;
            const ChartSeries line[] = {{"Desktop", kDesktop}};
            lp.series = line;
            lp.dots = true;
            LineChart(ui, {r.x + 444, y + 20, w - 48, h - 40}, lp);
            ChartProps ap = p;
            ap.stacked = true;
            ap.legend = true;
            AreaChart(ui, {r.x + 840, y + 20, w - 48, h - 12}, ap);
        });

    add("checkbox", "Checkbox", "A control that allows the user to toggle between checked and not checked.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static bool a = true, b = false, d = true, e2 = false;
            const float x = r.CenterX() - 170;
            float y = r.y + 220;
            Focus(c, f, "Accept terms and conditions");
            Checkbox(c, {x, y}, "Accept terms and conditions", a);
            y += 44;
            Checkbox(c, {x, y}, "Enable notifications", b, {"You can enable or disable notifications at any time."});
            y += 72;
            CheckboxProps dis;
            dis.disabled = true;
            Checkbox(c, {x, y}, "Disabled", d, dis);
            y += 44;
            CheckboxProps inv;
            inv.invalid = true;
            Checkbox(c, {x, y}, "Invalid", e2, inv);
        });

    add("collapsible", "Collapsible", "An interactive component which expands/collapses a panel.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            static bool open = true;
            const Rect head{r.CenterX() - 175, r.y + 190, 350, 36};
            c.PushID("repos");
            Focus(c, f, "toggle");
            c.PopID();
            Collapsible(c, "repos", head, "@peduarte starred 3 repositories", open);
            float y = head.Bottom() + 8;
            for (const char* s : {"@radix-ui/primitives", "@radix-ui/colors", "@stitches/react"}) {
                if (!open && y > head.Bottom() + 8) break;
                const Rect row{head.x, y, head.w, 40};
                ui.RoundedBorder(row, ui.theme.RadiusMd(), ui.theme.border);
                ui.DrawText(s, row.x + 16, row.y + 10, text::sm.Medium(), ui.theme.foreground);
                y += 48;
            }
        });

    add("combobox", "Combobox", "Autocomplete input and command palette with a list of suggestions.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            static const std::string_view fw[] = {"Next.js", "SvelteKit", "Nuxt.js", "Remix", "Astro"};
            static int sel = 2;
            static ComboboxState st;
            if (f == 0) st = {}, st.open = true, st.command.highlight = 2;
            Combobox(c, "fw", {r.CenterX() - 100, r.y + 140, 200, 36}, fw, sel, st, "Select framework...", "Search framework...");
        });

    add("command", "Command", "Fast, composable, unstyled command menu.", "overlays.hpp", [](Ctx& c, Rect r, int f) {
        static const CommandItem sugg[] = {{"calendar", "Calendar"}, {"smile", "Search Emoji"}, {"terminal", "Calculator", {}, true}};
        static const CommandItem sett[] = {{"user", "Profile", "Ctrl P"}, {"credit-card", "Billing", "Ctrl B"},
                                           {"settings", "Settings", "Ctrl S"}};
        static const CommandGroup groups[] = {{"Suggestions", sugg}, {"Settings", sett}};
        static CommandState a, b;
        if (f == 0) a = {}, b = {}, b.query.Set("set");
        c.PushID("palette");
        Focus(c, f, "search");
        c.PopID();
        Command(c, "palette", {r.CenterX() - 470, r.y + 150, 450, 340}, a, groups);
        Command(c, "filtered", {r.CenterX() + 20, r.y + 150, 450, 340}, b, groups);
        Caption(c.ui, r.CenterX() - 245, r.y + 510, "Up / Down move the highlight, Enter runs it");
        Caption(c.ui, r.CenterX() + 245, r.y + 510, "Filtered: \"set\"");
    });

    add("context-menu", "Context Menu", "Displays a menu at the pointer or the focused area, opened with the menu key.",
        "overlays.hpp", [](Ctx& c, Rect r, int f) {
            static const MenuItem items[] = {
                {"Back", {}, "Ctrl ["}, {"Forward", {}, "Ctrl ]", MenuItemKind::Item, false, true}, {"Reload", {}, "Ctrl R"},
                {{}, {}, {}, MenuItemKind::Separator}, {"Show Bookmarks", {}, {}, MenuItemKind::Checkbox, true},
                {"Show Full URLs", {}, {}, MenuItemKind::Checkbox}, {{}, {}, {}, MenuItemKind::Separator},
                {"People", {}, {}, MenuItemKind::Label}, {"Pedro Duarte", {}, {}, MenuItemKind::Radio, true},
                {"Colm Tuite", {}, {}, MenuItemKind::Radio}};
            static MenuState st;
            if (f == 0) st = {}, st.open = true, st.at = {r.CenterX() - 60, r.y + 260};
            if (f == 2) st.highlight = 2;
            ContextMenu(c, "ctx", {r.CenterX() - 150, r.y + 150, 300, 150}, "Right click here", st, items);
        });

    add("data-table", "Data Table", "Powerful table and datagrids: sorting, filtering, row selection and pagination.",
        "data.hpp", [](Ctx& c, Rect r, int f) {
            static const auto rows = Payments();
            static const DataColumn cols[] = {{"Status", 140}, {"Email", 0, Align::Left, true}, {"Amount", 140, Align::Right, true, true}};
            static DataTableState st;
            if (f == 0) {
                st = {};
                st.filterCol = 1;
                st.sortCol = 2;
                st.desc = true;
                st.selected = {false, true, false, false, false, false, true, false};
                st.cursor = 1;
            }
            c.PushID("payments");
            Focus(c, f, "grid");
            c.PopID();
            DataTable(c, "payments", {r.CenterX() - 380, r.y + 100, 760, 500}, cols, rows, st, "Filter emails...");
        });

    add("date-picker", "Date Picker", "A date picker component with range and presets.", "data.hpp", [](Ctx& c, Rect r, int f) {
        static DatePickerState st, closed;
        if (f == 0) {
            st = {};
            st.open = true;
            st.calendar.month = {2025, 6, 1};
            st.calendar.selected = {2025, 6, 12};
            closed = {};
            closed.calendar.selected = {2025, 1, 20};
        }
        CalendarProps p;
        p.today = {2025, 6, 24};
        DatePicker(c, "closed", {r.CenterX() + 40, r.y + 140, 280, 36}, closed, p);
        DatePicker(c, "open", {r.CenterX() - 320, r.y + 140, 280, 36}, st, p);
    });

    add("dialog", "Dialog", "A window overlaid on either the primary window or another dialog window.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            Button(c, Vec2{r.CenterX() - 60, r.CenterY() - 18}, BP(ButtonVariant::Outline, "Edit Profile"));
            static bool open = true;
            static TextState name, user;
            if (f == 0) open = true, name.Set("Pedro Duarte"), user.Set("@peduarte");
            DialogProps p{"Edit profile", "Make changes to your profile here. Click save when you're done.", 425, 150};
            const DialogFrame d = BeginDialog(c, "profile", open, p);
            if (d.visible) {
                Column col(d.body.x, d.body.y, d.body.w, 16);
                c.PushID("profile");
                Focus(c, f, "name");
                TextInput(c, "name", Field(c.ui, col, 36, {"Name"}), name);
                TextInput(c, "username", Field(c.ui, col, 36, {"Username"}), user);
                const ButtonProps b[] = {BP(ButtonVariant::Outline, "Cancel"), BP(ButtonVariant::Default, "Save changes")};
                DialogFooter(c, d.footer, b);
                c.PopID();
                EndDialog(c, d);
            }
        });

    add("drawer", "Drawer", "A drawer component, rising from the bottom of the screen.", "overlays.hpp", [](Ctx& c, Rect r, int f) {
        Ui& ui = c.ui;
        Button(c, Vec2{r.CenterX() - 60, r.y + 120}, BP(ButtonVariant::Outline, "Open Drawer"));
        static bool open = true;
        if (f == 0) open = true;
        DrawerProps p{"Move Goal", "Set your daily activity goal."};
        p.screen = r;
        p.bodyHeight = 150;
        const DialogFrame d = BeginDrawer(c, "goal", open, p);
        if (d.visible) {
            c.PushID("goal");
            const Rect row = d.body;
            const ButtonProps minus = [] { auto b = BP(ButtonVariant::Outline, {}, "minus", ButtonSize::IconSm); b.round = true; return b; }();
            const ButtonProps plus = [] { auto b = BP(ButtonVariant::Outline, {}, "plus", ButtonSize::IconSm); b.round = true; return b; }();
            Button(c, Rect{row.x, row.y + 24, 32, 32}, minus, "minus");
            Button(c, Rect{row.Right() - 32, row.y + 24, 32, 32}, plus, "plus");
            ui.DrawText("350", row.CenterX(), row.y + 4, {72, 72, font::Bold}, ui.theme.foreground, Align::Center);
            ui.DrawText("CALORIES/DAY", row.CenterX(), row.y + 84, text::xs, ui.theme.mutedForeground, Align::Center);
            for (int i = 0; i < 13; ++i) {
                const float h = 20 + 30 * std::fabs(std::sin(static_cast<float>(i) * 0.9f));
                ui.FillRect({row.x + 8 + static_cast<float>(i) * 25, row.Bottom() - h, 18, h}, Alpha(ui.theme.foreground, 0.85f));
            }
            const ButtonProps b[] = {BP(ButtonVariant::Default, "Submit"), BP(ButtonVariant::Outline, "Cancel")};
            DialogFooter(c, d.footer, b, true);
            c.PopID();
            EndDialog(c, d);
        }
    });

    add("dropdown-menu", "Dropdown Menu", "Displays a menu to the user, triggered by a button.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            static const MenuItem items[] = {
                {"My Account", {}, {}, MenuItemKind::Label}, {{}, {}, {}, MenuItemKind::Separator},
                {"Profile", "user", "Shift+Ctrl P"}, {"Billing", "credit-card", "Ctrl B"}, {"Settings", "settings", "Ctrl S"},
                {"Keyboard shortcuts", "terminal", "Ctrl K"}, {{}, {}, {}, MenuItemKind::Separator},
                {"Team", "user"}, {"Invite users", "mail", {}, MenuItemKind::Item, false, true},
                {{}, {}, {}, MenuItemKind::Separator}, {"Log out", "log-out", "Shift+Ctrl Q", MenuItemKind::Item, false, false, true}};
            static MenuState st;
            if (f == 0) st = {}, st.open = true;
            if (f == 2) st.highlight = 3;
            DropdownMenu(c, "account", {r.CenterX() - 140, r.y + 100, 82, 36}, BP(ButtonVariant::Outline, "Open"), st, items, 224);
        });

    add("empty", "Empty", "Use the Empty component to display an empty state.", "display.hpp", [](Ctx& c, Rect r, int) {
        EmptyProps p{"inbox", "No Projects Yet",
                     "You haven't created any projects yet. Get started by creating your first project.", true, 36};
        const Rect box{r.CenterX() - 300, r.y + 120, 600, 440};
        const Rect actions = Empty(c.ui, box, p);
        const ButtonProps b[] = {BP(ButtonVariant::Default, "Create Project"), BP(ButtonVariant::Outline, "Import Project")};
        const float w = ButtonWidth(c.ui, b[0]) + 8 + ButtonWidth(c.ui, b[1]);
        float x = actions.CenterX() - w / 2;
        for (const auto& bp : b) {
            Button(c, Vec2{x, actions.y}, bp);
            x += ButtonWidth(c.ui, bp) + 8;
        }
    });

    add("field", "Field", "Combine labels, controls, and help text to compose accessible form fields.", "display.hpp",
        [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            static TextState card, name, cvv;
            if (f == 0) name.Set("Evil Rabbit"), card.Set("1234 5678"), cvv.Set("12");
            const Rect area{r.CenterX() - 220, r.y + 90, 440, 520};
            float y = area.y + FieldLegend(ui, area, "Payment Method", "All transactions are secure and encrypted") + 24;
            Column col(area.x, y, area.w, 12);
            TextInput(c, "name", Field(ui, col, 36, {"Name on Card"}), name);
            col.cursor += 12;
            Focus(c, f, "card");
            TextInput(c, "card", Field(ui, col, 36, {"Card Number", "Enter your 16-digit card number"}), card);
            col.cursor += 12;
            Column half(area.x, col.cursor, area.w / 2 - 8, 12);
            InputProps bad;
            bad.invalid = true;
            TextInput(c, "cvv", Field(ui, half, 36, {"CVV", {}, "Must be 3 digits."}), cvv, bad);
            FieldSeparator(ui, {area.x, half.cursor + 8, area.w, 20});
            static bool same = true;
            Checkbox(c, {area.x, half.cursor + 48}, "Same as shipping address", same);
        });

    add("hover-card", "Hover Card", "For sighted users to preview content available behind a link.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            const Rect link{r.CenterX() - 40, r.y + 150, 80, 36};
            const Id id = c.GetID("nextjs");
            Focus(c, f, "nextjs");
            const ItemState s = c.Item(id, link);
            sv::ButtonProps b = BP(ButtonVariant::Link, "@nextjs");
            b.focused = s.Highlight();
            Button(ui, link, b);
            const PopupFrame h = BeginHoverCard(c, id, link, s.Highlight(), {320, 128});
            if (h.visible) {
                Avatar(ui, {h.body.x, h.body.y}, {}, {40, "NX"});
                Text(ui, {h.body.x + 56, h.body.y}, "@nextjs", {text::sm.Medium()});
                Paragraph(ui, {h.body.x + 56, h.body.y + 22, h.body.w - 56, 0},
                          "The React Framework - created and maintained by @vercel.", text::sm, ui.theme.foreground);
                ui.Icon("calendar", {h.body.x + 56, h.body.y + 70, 16, 16}, 16, ui.theme.mutedForeground);
                ui.DrawText("Joined December 2021", h.body.x + 80, h.body.y + 68, text::xs, ui.theme.mutedForeground);
                EndHoverCard(c, h);
            }
        });

    add("input", "Input", "Displays a form input field or a component that looks like an input field (TextInput).",
        "controls.hpp", [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            static TextState a, b, d, e2, pw;
            if (f == 0) {
                a = {}, b.Set("Hello, world"), b.anchor = 7, d.Set("Read only"), e2.Set("not-an-email"), pw.Set("hunter22");
            }
            const float x = r.CenterX() - 170, w = 340;
            float y = r.y + 150;
            auto label = [&](const char* s) { Label(ui, {x, y}, s); y += 22; };
            label("Email");
            TextInput(c, "a", {x, y, w, 36}, a, {"Email"});
            y += 56;
            label("Focused, with a selection");
            Focus(c, f, "b");
            TextInput(c, "b", {x, y, w, 36}, b);
            y += 56;
            label("Password");
            InputProps pp;
            pp.password = true;
            TextInput(c, "pw", {x, y, w, 36}, pw, pp);
            y += 56;
            label("Invalid");
            InputProps bad;
            bad.invalid = true;
            TextInput(c, "e", {x, y, w, 36}, e2, bad);
            y += 56;
            label("Disabled");
            InputProps dis;
            dis.disabled = true;
            TextInput(c, "d", {x, y, w, 36}, d, dis);
        });

    add("input-group", "Input Group", "Display additional information or actions to an input or textarea.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static TextState s1, s2, s3;
            if (f == 0) s1 = {}, s2.Set("example.com"), s3 = {};
            const float x = r.CenterX() - 190, w = 380;
            InputGroupProps a;
            a.leadingIcon = "search";
            a.trailingText = "12 results";
            a.input.placeholder = "Search...";
            InputGroup(c, "search", {x, r.y + 210, w, 36}, s1, a);
            InputGroupProps b;
            b.leadingText = "https://";
            b.trailingText = ".com";
            c.PushID("url");
            Focus(c, f, "input");
            c.PopID();
            InputGroup(c, "url", {x, r.y + 270, w, 36}, s2, b);
            InputGroupProps d;
            d.input.placeholder = "Ask, search or chat...";
            d.trailingButton = "Search";
            InputGroup(c, "ask", {x, r.y + 330, w, 36}, s3, d);
        });

    add("input-otp", "Input OTP", "Accessible one-time password component with copy paste functionality.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static std::string a, b;
            if (f == 0) a = "1234", b = "";
            Focus(c, f, "otp");
            InputOTP(c, "otp", {r.CenterX() - 140, r.CenterY() - 60}, a, 6, 3);
            InputOTP(c, "pin", {r.CenterX() - 72, r.CenterY() + 20}, b, 4, 4);
        });

    add("item", "Item", "A versatile component that you can use to display any content.", "controls.hpp", [](Ctx& c, Rect r, int f) {
        const float x = r.CenterX() - 240, w = 480;
        ItemProps a{ItemVariant::Outline, false, {}, {}, "Basic Item", "A simple item with title and description.", "Action"};
        Item(c, "a", {x, r.y + 150, w, 0}, a);
        ItemProps b{ItemVariant::Outline, true, "check", {}, "Your profile has been verified.", {}, {}, true};
        Focus(c, f, "b");
        Item(c, "b", {x, r.y + 270, w, 0}, b);
        ItemProps d{ItemVariant::Muted, false, "bell", {}, "Notifications", "Push notifications to your device.", "Enable"};
        Item(c, "d", {x, r.y + 350, w, 0}, d);
    });

    add("kbd", "Kbd", "Used to display textual user input from keyboard.", "components.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        float x = r.CenterX() - 120;
        for (const char* k : {"Ctrl", "Shift", "Alt", "Esc", "F4"}) x = Kbd(ui, {x, r.CenterY() - 40}, k).Right() + 4;
        KeyHint(ui, {r.CenterX() - 120, r.CenterY() + 4}, {"Ctrl", "K"}, "Open the command menu");
        KeyHint(ui, {r.CenterX() - 120, r.CenterY() + 36}, {"[", "]"}, "Previous / next track");
    });

    add("label", "Label", "Renders an accessible label associated with controls.", "display.hpp", [](Ctx& c, Rect r, int) {
        static bool on = false;
        Checkbox(c, {r.CenterX() - 100, r.CenterY() - 30}, "Accept terms and conditions", on);
        Label(c.ui, {r.CenterX() - 100, r.CenterY() + 20}, "Your email address");
        Label(c.ui, {r.CenterX() - 100, r.CenterY() + 50}, "Disabled label", true);
    });

    add("material", "Material", "An Apple-style frosted panel over the game scene (the cover's colour can tint it).",
        "components.hpp", [](Ctx& c, Rect r, int) {
            Ui& ui = c.ui;
            MaterialProps a;
            Material(ui, {r.CenterX() - 380, r.CenterY() - 100, 340, 200}, a);
            MaterialProps b;
            b.tint = Rgb(0xEC4899);
            b.tintAmount = 0.3f;
            Material(ui, {r.CenterX() + 40, r.CenterY() - 100, 340, 200}, b);
            Text(ui, {r.CenterX() - 356, r.CenterY() - 76}, "Material", {text::base.Medium(), Rgb(0xFFFFFF)});
            Text(ui, {r.CenterX() + 64, r.CenterY() - 76}, "Tinted by the artwork", {text::base.Medium(), Rgb(0xFFFFFF)});
        },
        [] {
            Opts o;
            o.backdrop = nullptr;   // set in main: the game scene
            return o;
        }());

    add("menubar", "Menubar", "A visually persistent menu common in desktop applications.", "overlays.hpp", [](Ctx& c, Rect r, int f) {
        static const MenuItem file[] = {{"New Tab", {}, "Ctrl T"}, {"New Window", {}, "Ctrl N"},
                                        {"New Incognito Window", {}, {}, MenuItemKind::Item, false, true},
                                        {{}, {}, {}, MenuItemKind::Separator}, {"Share"}, {{}, {}, {}, MenuItemKind::Separator},
                                        {"Print...", {}, "Ctrl P"}};
        static const MenuItem edit[] = {{"Undo", {}, "Ctrl Z"}, {"Redo", {}, "Shift+Ctrl Z"}};
        static const MenuItem view[] = {{"Always Show Bookmarks Bar", {}, {}, MenuItemKind::Checkbox}};
        static const MenuItem prof[] = {{"Andy", {}, {}, MenuItemKind::Radio}, {"Benoit", {}, {}, MenuItemKind::Radio, true}};
        static const MenubarMenu menus[] = {{"File", file}, {"Edit", edit}, {"View", view}, {"Profiles", prof}};
        static MenubarState st;
        if (f == 0) st = {}, st.open = 0;
        if (f == 2) st.highlight = 1;
        Menubar(c, "bar", {r.CenterX() - 140, r.y + 120}, menus, st);
    });

    add("navigation-menu", "Navigation Menu", "A collection of links for navigating websites.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            static const NavLink comps[] = {
                {"Alert Dialog", "A modal dialog that interrupts the user with important content and expects a response."},
                {"Hover Card", "For sighted users to preview content available behind a link."},
                {"Progress", "Displays an indicator showing the completion progress of a task."},
                {"Scroll-area", "Visually or semantically separates content."},
                {"Tabs", "A set of layered sections of content, displayed one at a time."},
                {"Tooltip", "A popup that displays information related to an element on hover or focus."}};
            static const NavLink start[] = {{"Introduction", "Re-usable components built using Radix UI and Tailwind CSS."},
                                            {"Installation", "How to install dependencies and structure your app."}};
            static const NavMenuItem items[] = {{"Getting started", start, 420, 1}, {"Components", comps, 560, 2}, {"Docs", {}}};
            static NavMenuState st;
            if (f == 0) st.open = 1;
            NavigationMenu(c, "nav", {r.CenterX() - 230, r.y + 110}, items, st);
        });

    add("pagination", "Pagination", "Pagination with page navigation, next and previous links.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static int a = 1, b = 5;
            if (f == 0) a = 1, b = 5;
            c.PushID("long");
            c.PushID(6);
            Focus(c, f, "page");
            c.PopID();
            c.PopID();
            Pagination(c, "short", {r.CenterX(), r.CenterY() - 50}, 3, a);
            Pagination(c, "long", {r.CenterX(), r.CenterY() + 20}, 12, b);
        });

    add("popover", "Popover", "Displays rich content in a portal, triggered by a button.", "overlays.hpp", [](Ctx& c, Rect r, int f) {
        Ui& ui = c.ui;
        const Rect trig{r.CenterX() - 70, r.y + 110, 140, 36};
        Button(c, trig, BP(ButtonVariant::Outline, "Open popover"));
        static bool open = true;
        static TextState w, h;
        if (f == 0) open = true, w.Set("100%"), h.Set("25px");
        const PopupFrame p = BeginPopover(c, "dims", trig, open, {320, 196});
        if (p.visible) {
            Text(ui, {p.body.x, p.body.y}, "Dimensions", {text::sm.Medium().Leading(16)});
            MutedText(ui, {p.body.x, p.body.y + 22}, "Set the dimensions for the layer.", {text::sm});
            Label(ui, {p.body.x, p.body.y + 70}, "Width");
            TextInput(c, "w", {p.body.x + 96, p.body.y + 58, p.body.w - 96, 32}, w);
            Label(ui, {p.body.x, p.body.y + 122}, "Height");
            TextInput(c, "h", {p.body.x + 96, p.body.y + 110, p.body.w - 96, 32}, h);
            EndPopup(c);
        }
    });

    add("progress", "Progress", "Displays an indicator showing the completion progress of a task.", "components.hpp",
        [](Ctx& c, Rect r, int) {
            Ui& ui = c.ui;
            const float x = r.CenterX() - 200;
            float y = r.CenterY() - 60;
            for (float v : {0.13f, 0.66f, 1.0f}) {
                Progress(ui, {x, y, 400, 8}, v);
                CaptionL(ui, x + 412, y - 4, v >= 1 ? "100%" : v > 0.5f ? "66%" : "13%");
                y += 48;
            }
        });

    add("radio-group", "Radio Group", "A set of checkable buttons where no more than one can be checked at a time.",
        "controls.hpp", [](Ctx& c, Rect r, int f) {
            static const std::string_view opts[] = {"Default", "Comfortable", "Compact"};
            static int sel = 1, sel2 = 0;
            c.PushID("density");
            c.PushID(1);
            Focus(c, f, "radio");
            c.PopID();
            c.PopID();
            RadioGroup(c, "density", {r.CenterX() - 140, r.CenterY() - 50}, opts, sel);
            static const std::string_view plans[] = {"Monthly", "Yearly"};
            RadioGroup(c, "plan", {r.CenterX() + 40, r.CenterY() - 50}, plans, sel2, {false, 12});
        });

    add("resizable", "Resizable", "Resizable panel groups (a focusable handle moves with the arrows when there is no mouse).",
        "controls.hpp", [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            static float a = 0.5f, b = 0.25f;
            const Rect box{r.CenterX() - 250, r.CenterY() - 110, 500, 220};
            Focus(c, f, "outer");
            const auto o = Resizable(c, "outer", box, a);
            ui.DrawText("One", o.first.CenterX(), o.first.CenterY() - 10, text::sm.Medium(), ui.theme.foreground, Align::Center);
            ResizableProps v;
            v.vertical = true;
            v.border = false;
            const auto in = Resizable(c, "inner", o.second, b, v);
            ui.DrawText("Two", in.first.CenterX(), in.first.CenterY() - 10, text::sm.Medium(), ui.theme.foreground, Align::Center);
            ui.DrawText("Three", in.second.CenterX(), in.second.CenterY() - 10, text::sm.Medium(), ui.theme.foreground, Align::Center);
        });

    add("scroll-area", "Scroll Area", "A scrolling list; rows are culled (the engine has no clipping).", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            static ScrollState st;
            if (f == 0) st = {12, 15};
            const Rect box{r.CenterX() - 100, r.y + 140, 200, 300};
            ui.RoundedBorder(box, ui.theme.RadiusMd(), ui.theme.border);
            ui.DrawText("Tags", box.x + 16, box.y + 14, text::sm.Medium(), ui.theme.foreground);
            Focus(c, f, "tags");
            ScrollArea(c, "tags", box.Inset(4, 44, 4, 4), 50, 36, st, [](Ui& u, Rect row, int i, bool cur) {
                if (cur) u.RoundedRect(row, u.theme.RadiusSm(), u.theme.accent);
                u.DrawText("v1.2.0-beta." + std::to_string(50 - i), row.x + 12, row.y + 8, text::sm, u.theme.foreground);
                u.FillRect({row.x + 12, row.Bottom() - 1, row.w - 24, 1}, cur ? 0 : u.theme.border);
            });
        });

    add("select", "Select", "Displays a list of options for the user to pick from, triggered by a button.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            static const std::string_view fruit[] = {"Apple", "Banana", "Blueberry", "Grapes", "Pineapple"};
            static int a = 2, b = -1;
            static SelectState sa, sb;
            if (f == 0) sa = {true, 3}, sb = {};
            Select(c, "fruit", {r.CenterX() - 220, r.y + 140, 180, 36}, fruit, a, sa);
            Select(c, "empty", {r.CenterX() + 40, r.y + 140, 180, 36}, fruit, b, sb, "Select a fruit");
        });

    add("separator", "Separator", "Visually or semantically separates content.", "components.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        const float x = r.CenterX() - 140;
        float y = r.CenterY() - 60;
        Text(ui, {x, y}, "Radix Primitives", {text::sm.Medium()});
        MutedText(ui, {x, y + 24}, "An open-source UI component library.", {text::sm});
        Separator(ui, {x, y + 60}, 280);
        y += 76;
        float tx = x;
        for (const char* s : {"Blog", "Docs", "Source"}) {
            ui.DrawText(s, tx, y, text::sm, ui.theme.foreground);
            tx += ui.TextWidth(s, text::sm) + 16;
            if (std::string_view(s) != "Source") Separator(ui, {tx - 8, y}, 20, true);
        }
    });

    add("sheet", "Sheet", "Extends the Dialog component to display content that complements the main content.", "overlays.hpp",
        [](Ctx& c, Rect r, int f) {
            Ui& ui = c.ui;
            Button(c, Vec2{r.x + 200, r.CenterY() - 18}, BP(ButtonVariant::Outline, "Open"));
            static bool open = true;
            static TextState name, user;
            if (f == 0) open = true, name.Set("Pedro Duarte"), user.Set("@peduarte");
            SheetProps p{Side::Right, 400, "Edit profile", "Make changes to your profile here. Click save when you're done."};
            p.screen = r;
            p.footerHeight = 84;
            const DialogFrame d = BeginSheet(c, "sheet", open, p);
            if (d.visible) {
                c.PushID("sheet");
                Column col(d.body.x, d.body.y + 8, d.body.w, 16);
                TextInput(c, "name", Field(ui, col, 36, {"Name"}), name);
                TextInput(c, "user", Field(ui, col, 36, {"Username"}), user);
                const ButtonProps b[] = {BP(ButtonVariant::Default, "Save changes"), BP(ButtonVariant::Outline, "Close")};
                DialogFooter(c, d.footer.Inset(0, -4, 0, 0), b, true);
                c.PopID();
                EndDialog(c, d);
            }
        });

    add("sidebar", "Sidebar", "A composable, themeable and customizable sidebar component.", "controls.hpp", [](Ctx& c, Rect r, int f) {
        Ui& ui = c.ui;
        static const SidebarItem platform[] = {{"home", "Home"}, {"inbox", "Inbox", "24"}, {"calendar", "Calendar"},
                                               {"search", "Search"}, {"settings", "Settings"}};
        static const SidebarItem projects[] = {{"map-pin", "Vice City"}, {"car", "Garage", "3"}, {"star", "Favourites"}};
        static const SidebarGroup groups[] = {{"Platform", platform}, {"Projects", projects}};
        static int active = 1, active2 = 1;
        SidebarProps p{"Leonida Inc.", "Enterprise", "gamepad", groups, "Jason Duval", "jason@vice.city"};
        c.PushID("full");
        c.PushID(3);
        Focus(c, f, "item");
        c.PopID();
        c.PopID();
        Sidebar(c, "full", {r.x, r.y, kSidebarWidth, r.h}, p, active);
        p.collapsed = true;
        Sidebar(c, "icons", {r.x + kSidebarWidth + 1, r.y, kSidebarIconWidth, r.h}, p, active2);
        const Rect main{r.x + kSidebarWidth + kSidebarIconWidth + 2, r.y, r.w - kSidebarWidth - kSidebarIconWidth - 2, r.h};
        Button(c, Rect{main.x + 16, main.y + 12, 28, 28}, BP(ButtonVariant::Ghost, {}, "panel-left", ButtonSize::IconSm), "trigger");
        Separator(ui, {main.x + 52, main.y + 18}, 16, true);
        ui.DrawText("Inbox", main.x + 64, main.y + 16, text::sm, ui.theme.foreground);
        ui.FillRect({main.x, main.y + 52, main.w, 1}, ui.theme.border);
        const float gw = (main.w - 48 - 32) / 3;
        for (int i = 0; i < 3; ++i) ui.RoundedRect({main.x + 24 + (gw + 16) * static_cast<float>(i), main.y + 76, gw, 160}, 12, Alpha(ui.theme.muted, 0.5f));
        ui.RoundedRect({main.x + 24, main.y + 252, main.w - 48, main.h - 276}, 12, Alpha(ui.theme.muted, 0.5f));
    });

    add("skeleton", "Skeleton", "Use to show a placeholder while content is loading.", "display.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        const double t = c.Now();
        const float x = r.CenterX() - 180, y = r.CenterY() - 80;
        Skeleton(ui, {x, y, 48, 48}, t, 24);
        Skeleton(ui, {x + 64, y + 4, 250, 16}, t);
        Skeleton(ui, {x + 64, y + 28, 200, 16}, t);
        Skeleton(ui, {x, y + 80, 360, 140}, t + 300, ui.theme.RadiusXl());
    });

    add("slider", "Slider", "An input where the user selects a value from within a given range.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static float v = 50, lo = 25, hi = 75, d = 33;
            const float x = r.CenterX() - 180;
            Focus(c, f, "volume");
            Slider(c, "volume", {x, r.CenterY() - 70, 360, 20}, v);
            RangeSlider(c, "price", {x, r.CenterY(), 360, 20}, lo, hi);
            SliderRange dis;
            dis.disabled = true;
            Slider(c, "disabled", {x, r.CenterY() + 70, 360, 20}, d, dis);
        });

    add("sonner", "Sonner", "An opinionated toast stack: success, error, info, loading and action toasts.", "sonner.hpp",
        [](Ctx& c, Rect r, int f) {
            static Toaster left, right;
            if (f == 0) {
                left = Toaster{};
                right = Toaster{};
                left.area = {r.x, r.y, r.w / 2, r.h};
                left.expanded = true;
                left.visible = 5;
                left.position = ToastPosition::TopCenter;
                right.area = {r.CenterX(), r.y, r.w / 2, r.h};
                right.position = ToastPosition::BottomCenter;
                ToastData d;
                d.durationMs = 0;
                d.kind = ToastKind::Success, d.title = "Event has been created", d.description = "Sunday, December 03, 2023 at 9:00 AM";
                left.Push(d, -1000);
                d.kind = ToastKind::Error, d.title = "Couldn't save the file", d.description = "The disk is full.";
                left.Push(d, -1000);
                d.kind = ToastKind::Info, d.title = "Be at the area 10 minutes before the event time", d.description = {};
                left.Push(d, -1000);
                d.kind = ToastKind::Loading, d.title = "Uploading clip...", d.description = {};
                left.Push(d, -1000);
                d.kind = ToastKind::Default, d.title = "Mission saved", d.description = "Checkpoint 3 of 5", d.action = "Undo";
                left.Push(d, -1000);
                for (int i = 0; i < 3; ++i) {
                    ToastData s;
                    s.durationMs = 0;
                    s.title = i == 2 ? "Event has been created" : "Older toast";
                    s.description = "Sunday, December 03, 2023 at 9:00 AM";
                    right.Push(s, -1000);
                }
            }
            left.Draw(c);
            right.Draw(c);
            Caption(c.ui, r.x + r.w * 0.75f, r.y + 24, "Stacked (the default)");
        });

    add("spinner", "Spinner", "An indicator that can be used to show a loading state.", "display.hpp", [](Ctx& c, Rect r, int) {
        Ui& ui = c.ui;
        const double t = c.Now();
        Spinner(ui, {r.CenterX() - 120, r.CenterY() - 20}, t, 16);
        Spinner(ui, {r.CenterX() - 60, r.CenterY() - 20}, t, 24);
        Spinner(ui, {r.CenterX(), r.CenterY() - 20}, t, 32);
        const sv::ButtonProps b = [] { auto p = BP(ButtonVariant::Secondary, "Loading...", "loader"); p.disabled = true; return p; }();
        Button(ui, Vec2{r.CenterX() + 50, r.CenterY() - 38}, b);
    });

    add("switch", "Switch", "A control that allows the user to toggle between checked and not checked.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static bool a = true, b = false, d = true;
            Focus(c, f, "Airplane Mode");
            Switch(c, {r.CenterX() - 80, r.CenterY() - 50}, "Airplane Mode", a);
            Switch(c, {r.CenterX() - 80, r.CenterY()}, "Wi-Fi", b);
            Switch(c, {r.CenterX() - 80, r.CenterY() + 50}, "Disabled", d, true);
        });

    add("table", "Table", "A responsive table component.", "display.hpp", [](Ctx& c, Rect r, int) {
        static const TableColumn cols[] = {{"Invoice", 120}, {"Status", 0}, {"Method", 0}, {"Amount", 120, Align::Right}};
        static const std::vector<std::vector<std::string>> rows = {
            {"INV001", "Paid", "Credit Card", "$250.00"},    {"INV002", "Pending", "PayPal", "$150.00"},
            {"INV003", "Unpaid", "Bank Transfer", "$350.00"}, {"INV004", "Paid", "Credit Card", "$450.00"},
            {"INV005", "Paid", "PayPal", "$550.00"},          {"INV006", "Pending", "Bank Transfer", "$200.00"}};
        static const std::string footer[] = {"Total", "", "", "$1,950.00"};
        TableProps p;
        p.columns = cols;
        p.rows = rows;
        p.footer = footer;
        p.caption = "A list of your recent invoices.";
        p.highlight = 2;
        Table(c.ui, {r.CenterX() - 300, r.y + 120, 600, 0}, p);
    });

    add("tabs", "Tabs", "A set of layered sections of content, displayed one at a time.", "controls.hpp", [](Ctx& c, Rect r, int f) {
        Ui& ui = c.ui;
        static const std::string_view tabs[] = {"Account", "Password"};
        static int sel = 0;
        static TextState name, user;
        if (f == 0) sel = 0, name.Set("Pedro Duarte"), user.Set("@peduarte");
        const float x = r.CenterX() - 200;
        Tabs(c, "settings", {x, r.y + 110}, tabs, sel, 400);
        const Rect card{x, r.y + 160, 400, 340};
        Card(ui, card);
        Rect body = card.Inset(24);
        CardHeader(ui, body, "Account", "Make changes to your account here. Click save when you're done.");
        Column col(body.x, body.y, body.w, 16);
        TextInput(c, "name", Field(ui, col, 36, {"Name"}), name);
        TextInput(c, "user", Field(ui, col, 36, {"Username"}), user);
        Button(c, Vec2{body.x, card.Bottom() - 60}, BP(ButtonVariant::Default, "Save changes"));
        static const std::string_view t2[] = {"Overview", "Analytics", "Reports", "Notifications"};
        static int s2 = 1;
        c.PushID("more");
        c.PushID(2);
        Focus(c, f, "tab");
        c.PopID();
        c.PopID();
        Tabs(c, "more", {r.CenterX() - 190, r.y + 540}, t2, s2);
    });

    add("textarea", "Textarea", "Displays a form textarea or a component that looks like a textarea.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static TextState a, b;
            if (f == 0) a = {}, b.Set("Typing in a game overlay works with the keyboard; the pad moves in and out of the field from its first and last lines.");
            Label(c.ui, {r.CenterX() - 200, r.y + 150}, "Your message");
            TextareaProps p{"Type your message here."};
            Textarea(c, "a", {r.CenterX() - 200, r.y + 174, 400, 80}, a, p);
            Focus(c, f, "b");
            Textarea(c, "b", {r.CenterX() - 200, r.y + 290, 400, 100}, b);
            MutedText(c.ui, {r.CenterX() - 200, r.y + 398}, "Your message will be copied to the support team.", {text::sm});
        });

    add("toggle", "Toggle", "A two-state button that can be either on or off.", "controls.hpp", [](Ctx& c, Rect r, int f) {
        static bool a = true, b = false, d = false, e2 = true;
        float x = r.CenterX() - 180;
        const float y = r.CenterY() - 18;
        Toggle(c, {x, y}, "bold", {{}, "bold"}, a);
        x += 48;
        Focus(c, f, "italic");
        Toggle(c, {x, y}, "italic", {{}, "italic", ToggleVariant::Outline}, b);
        x += 48;
        Toggle(c, {x, y}, "under", {"Underline", "underline"}, d);
        x += 140;
        Toggle(c, {x, y}, "star", {"Starred", "star", ToggleVariant::Outline}, e2);
    });

    add("toggle-group", "Toggle Group", "A set of two-state buttons that can be toggled on or off.", "controls.hpp",
        [](Ctx& c, Rect r, int f) {
            static const ToggleItem fmt[] = {{{}, "bold"}, {{}, "italic"}, {{}, "underline"}};
            static const ToggleItem sizes[] = {{"Small"}, {"Medium"}, {"Large"}};
            static unsigned a = 0b011, b = 0b010, d = 0b001;
            c.PushID("fmt");
            c.PushID(2);
            Focus(c, f, "item");
            c.PopID();
            c.PopID();
            ToggleGroup(c, "fmt", {r.CenterX() - 160, r.CenterY() - 60}, fmt, a, true);
            ToggleGroup(c, "size", {r.CenterX() + 10, r.CenterY() - 60}, sizes, b, false);
            ToggleGroup(c, "plain", {r.CenterX() - 60, r.CenterY() + 10}, fmt, d, true, ToggleVariant::Default);
        });

    add("tooltip", "Tooltip", "A popup that displays information related to an element when it is focused or hovered.",
        "overlays.hpp", [](Ctx& c, Rect r, int f) {
            const Rect b{r.CenterX() - 60, r.CenterY() - 18, 120, 36};
            Focus(c, f, "Hover");
            const Id id = c.GetID("Hover");
            Button(c, b, BP(ButtonVariant::Outline, "Hover"));
            Tooltip(c, id, b, c.IsFocused(id), "Add to library");
            const Rect b2{r.CenterX() + 120, r.CenterY() - 18, 36, 36};
            Button(c, b2, BP(ButtonVariant::Outline, {}, "plus", ButtonSize::Icon), "plus");
            Tooltip(c, c.GetID("plus"), b2, true, "Add", Side::Right);
        });

    return e;
}

// ---- galleries ---------------------------------------------------------------------------------------------------------
// A bento of real components (as on shadcn's home page), 1800x1000.
inline void GalleryScene(sv::Ctx& c, Rect r, int f) {
    using namespace sv;
    Ui& ui = c.ui;
    const float gap = 20, colW = (r.w - 4 * gap) / 3;
    const float x0 = r.x + gap, x1 = x0 + colW + gap, x2 = x1 + colW + gap, top = r.y + gap;
    // Column 1: create account, then team members.
    {
        const Rect card{x0, top, colW, 430};
        Card(ui, card);
        Rect b = card.Inset(24);
        CardHeader(ui, b, "Create an account", "Enter your email below to create your account");
        const float hw = (b.w - 16) / 2;
        Button(c, Rect{b.x, b.y, hw, 36}, BP(ButtonVariant::Outline, "GitHub", "external-link"), "gh");
        Button(c, Rect{b.x + hw + 16, b.y, hw, 36}, BP(ButtonVariant::Outline, "Google", "mail"), "google");
        FieldSeparator(ui, {b.x, b.y + 52, b.w, 20}, "OR CONTINUE WITH", ui.theme.card);
        static TextState email, pass;
        if (f == 0) email.Set("jason@vice.city");
        Column col(b.x, b.y + 92, b.w, 12);
        TextInput(c, "email", Field(ui, col, 36, {"Email"}), email);
        TextInput(c, "pass", Field(ui, col, 36, {"Password"}), pass, {"Password", true});
        Button(c, Rect{b.x, card.Bottom() - 60, b.w, 36}, BP(ButtonVariant::Default, "Create account"));
    }
    {
        const Rect card{x0, top + 450, colW, r.h - 490};
        Card(ui, card);
        Rect b = card.Inset(24);
        CardHeader(ui, b, "Team Members", "Invite your team members to collaborate.");
        static const char* names[4][3] = {{"Sofia Davis", "m@example.com", "Owner"}, {"Jackson Lee", "p@example.com", "Member"},
                                         {"Isabella Nguyen", "i@example.com", "Member"}, {"William Kim", "w@example.com", "Viewer"}};
        float y = b.y;
        for (auto& n : names) {
            std::string ini = {n[0][0], std::strchr(n[0], ' ')[1]};
            Avatar(ui, {b.x, y}, {}, {40, ini, ui.theme.card});
            Text(ui, {b.x + 56, y}, n[0], {text::sm.Medium()});
            MutedText(ui, {b.x + 56, y + 20}, n[1], {text::sm});
            sv::ButtonProps role = BP(ButtonVariant::Outline, {}, {}, ButtonSize::Sm);
            const float w = ui.TextWidth(n[2], text::sm.Medium()) + 48;
            const Rect rr = Button(ui, Rect{b.Right() - w, y + 4, w, 32}, role);
            ui.DrawText(n[2], rr.x + 12, rr.y + 7, text::sm.Medium(), ui.theme.foreground);
            ui.Icon("chevron-down", {rr.Right() - 28, rr.y, 16, rr.h}, 16, ui.theme.mutedForeground);
            y += 60;
        }
    }
    // Column 2: chart card, calendar and payment method.
    {
        const Rect card{x1, top, colW, 360};
        Card(ui, card);
        Rect b = card.Inset(24);
        CardHeader(ui, b, "Total Visitors", "Total for the last 3 months");
        static const ChartSeries s[] = {{"Desktop", kVisitors}, {"Mobile", kVisitorsM}};
        ChartProps p;
        p.series = s;
        p.labels = kDays;
        p.stacked = true;
        static int hl = -1;
        if (f == 1) c.SetFocus(c.GetID("visitors"));
        Chart(c, "visitors", b.Inset(0, 0, 0, 0), ChartKind::Area, p, hl);
    }
    {
        static CalendarState cal;
        if (f == 0) cal = {}, cal.month = {2025, 6, 1}, cal.rangeStart = {2025, 6, 5}, cal.rangeEnd = {2025, 6, 13};
        CalendarProps cp;
        cp.mode = CalendarMode::Range;
        cp.today = {2025, 6, 24};
        Card(ui, {x1, top + 380, kCalendarW + 2, kCalendarH + 2});
        cp.border = false;
        Calendar(c, "cal", {x1 + 1, top + 381}, cal, cp);
        const Rect card{x1 + kCalendarW + 2 + gap, top + 380, colW - kCalendarW - 2 - gap, kCalendarH + 2};
        Card(ui, card);
        Rect b = card.Inset(20);
        Text(ui, {b.x, b.y}, "Move Goal", {text::base.Medium()});
        MutedText(ui, {b.x, b.y + 26}, "Set your daily goal.", {text::sm});
        ui.DrawText("350", b.CenterX(), b.y + 70, {56, 60, font::Bold}, ui.theme.foreground, Align::Center);
        Caption(ui, b.CenterX(), b.y + 136, "CALORIES/DAY");
        for (int i = 0; i < 9; ++i) {
            const float h = 16 + 34 * std::fabs(std::sin(static_cast<float>(i) * 1.1f + 0.4f));
            ui.FillRect({b.x + static_cast<float>(i) * (b.w / 9), b.y + 230 - h, b.w / 9 - 6, h}, Alpha(ui.theme.foreground, 0.85f));
        }
        Button(c, Rect{b.x, b.Bottom() - 36, b.w, 36}, BP(ButtonVariant::Secondary, "Set Goal"));
    }
    {
        const Rect card{x1, top + 380 + kCalendarH + 2 + gap, colW, r.h - 380 - kCalendarH - 2 - 3 * gap};
        Card(ui, card);
        Rect b = card.Inset(24);
        CardHeader(ui, b, "Cookie Settings", {});
        static bool nec = true, fun = false;
        Text(ui, {b.x, b.y}, "Strictly Necessary", {text::sm.Medium()});
        MutedText(ui, {b.x, b.y + 22}, "Essential for the mod to work.", {text::sm});
        Switch(c, {b.Right() - 32, b.y + 12}, "##nec", nec);
        Text(ui, {b.x, b.y + 58}, "Functional Cookies", {text::sm.Medium()});
        MutedText(ui, {b.x, b.y + 80}, "Remember your settings.", {text::sm});
        Switch(c, {b.Right() - 32, b.y + 70}, "##fun", fun);
    }
    // Column 3: notifications, a payments table, a command palette.
    {
        const Rect card{x2, top, colW, 300};
        Card(ui, card);
        Rect b = card.Inset(24);
        CardHeader(ui, b, "Notifications", "You have 3 unread messages.");
        static bool push = true;
        const Rect row{b.x, b.y, b.w, 64};
        ui.RoundedBorder(row, ui.theme.RadiusMd(), ui.theme.border);
        ui.Icon("bell", {row.x + 16, row.y, 16, row.h}, 16, ui.theme.foreground);
        Text(ui, {row.x + 48, row.y + 12}, "Push Notifications", {text::sm.Medium()});
        MutedText(ui, {row.x + 48, row.y + 32}, "Send notifications to device.", {text::sm});
        Switch(c, {row.Right() - 48, row.y + 23}, "##push", push);
        float y = b.y + 84;
        for (const char* m : {"Your call has been confirmed.", "You have a new message!"}) {
            ui.Disc({b.x + 4, y + 10}, 8, Rgb(0x0EA5E9));
            Text(ui, {b.x + 20, y}, m, {text::sm.Medium()});
            MutedText(ui, {b.x + 20, y + 20}, "1 hour ago", {text::sm});
            y += 48;
        }
    }
    {
        static const CommandItem sugg[] = {{"calendar", "Calendar"}, {"smile", "Search Emoji"}, {"terminal", "Calculator"}};
        static const CommandItem sett[] = {{"user", "Profile", "Ctrl P"}, {"credit-card", "Billing", "Ctrl B"},
                                           {"settings", "Settings", "Ctrl S"}};
        static const CommandGroup groups[] = {{"Suggestions", sugg}, {"Settings", sett}};
        static CommandState st;
        if (f == 0) st = {}, st.highlight = 1;
        Command(c, "cmd", {x2, top + 320, colW, 330}, st, groups);
    }
    {
        const Rect card{x2, top + 670, colW, r.h - 670 - 2 * gap};
        Card(ui, card);
        Rect b = card.Inset(24);
        CardHeader(ui, b, "Report an issue", "What area are you having problems with?");
        static const std::string_view areas[] = {"Billing", "Team", "Account"};
        static int a = 0;
        static SelectState s;
        Select(c, "area", {b.x, b.y, b.w / 2 - 8, 36}, areas, a, s);
        static const std::string_view sev[] = {"Severity 2"};
        static int sv2 = 0;
        static SelectState s2;
        Select(c, "sev", {b.x + b.w / 2 + 8, b.y, b.w / 2 - 8, 36}, sev, sv2, s2);
        sv::ButtonProps sub = BP(ButtonVariant::Default, "Submit");
        Button(c, Vec2{b.Right() - ButtonWidth(ui, sub), b.y + 52}, sub);
        Button(c, Vec2{b.x, b.y + 52}, BP(ButtonVariant::Ghost, "Cancel"));
    }
}

// ---- hero ---------------------------------------------------------------------------------------------------------------
// A Vice City dusk, out of focus: a sky from violet to hot pink to orange, a sea, city blocks and palms as soft
// silhouettes, bokeh lights, grain.
inline void HeroBackdrop(Gdiplus::Bitmap& bmp) {
    const int W = 1920, H = 1080;
    Gdiplus::BitmapData d;
    Gdiplus::Rect all(0, 0, W, H);
    bmp.LockBits(&all, Gdiplus::ImageLockModeWrite, PixelFormat32bppPARGB, &d);
    struct Light { float x, y, r, cr, cg, cb, k; };
    std::vector<Light> lights;
    unsigned seed = 77;
    auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<float>((seed >> 8) & 0xFFFF) / 65535.0f; };
    for (int i = 0; i < 46; ++i) {
        const float hue = rnd();
        lights.push_back({0.15f + 0.7f * rnd(), 0.50f + 0.14f * rnd(), 0.006f + 0.016f * rnd(),
                          hue < 0.4f ? 255.0f : hue < 0.7f ? 255.0f : 80.0f, hue < 0.4f ? 120.0f : hue < 0.7f ? 200.0f : 220.0f,
                          hue < 0.4f ? 200.0f : hue < 0.7f ? 120.0f : 255.0f, 0.55f + 0.35f * rnd()});
    }
    const float horizon = 0.60f;
    for (int y = 0; y < H; ++y) {
        auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(d.Scan0) + y * d.Stride);
        const float v = static_cast<float>(y) / H;
        for (int x = 0; x < W; ++x) {
            const float u = static_cast<float>(x) / W;
            float r, g, b;
            if (v < horizon) {
                const float k = v / horizon;   // violet -> magenta -> orange at the horizon
                const float k2 = k * k;
                r = 40 + 210 * k2 + 20 * k;
                g = 22 + 60 * k2 * k2 + 30 * k2;
                b = 70 + 60 * k - 70 * k2 * k2;
            } else {
                const float k = (v - horizon) / (1 - horizon);   // the sea: teal, darker down
                r = 40 - 25 * k;
                g = 70 - 30 * k;
                b = 92 - 40 * k;
            }
            // The sun, low and blurred.
            const float sx = (u - 0.66f) * 16 / 9, sy = v - 0.54f;
            const float sun = std::exp(-(sx * sx + sy * sy) / 0.010f);
            r += (255 - r) * sun * 0.9f, g += (190 - g) * sun * 0.8f, b += (120 - b) * sun * 0.6f;
            // City blocks: soft dark rectangles on the horizon.
            const float bx = std::fmod(u * 23.0f, 1.0f), height = 0.06f + 0.07f * std::fabs(std::sin(std::floor(u * 23) * 12.9898f));
            const float inBlock = std::clamp((horizon - v) / 0.01f, 0.0f, 1.0f) * std::clamp((v - (horizon - height)) / 0.04f, 0.0f, 1.0f) *
                                  std::clamp((0.5f - std::fabs(bx - 0.5f)) / 0.3f, 0.0f, 1.0f) * (u > 0.08f && u < 0.92f ? 1.0f : 0.0f);
            r += (35 - r) * inBlock * 0.65f, g += (18 - g) * inBlock * 0.65f, b += (48 - b) * inBlock * 0.65f;
            // Palms on the left: blurred trunks and crowns.
            for (float px : {0.07f, 0.13f}) {
                const float trunk = std::exp(-std::pow((u - px - (horizon + 0.25f - v) * 0.05f) * 60, 2.0f)) * (v > 0.25f ? 1.0f : 0.0f);
                const float cx = (u - px - 0.017f) * 16 / 9, cy = v - 0.25f;
                const float crown = std::exp(-(cx * cx * 2.2f + cy * cy * 9) / 0.004f);
                const float k = std::min(1.0f, trunk * 0.8f + crown * 0.9f);
                r += (20 - r) * k, g += (10 - g) * k, b += (30 - b) * k;
            }
            for (const Light& l : lights) {
                const float dx = (u - l.x) * 16 / 9, dy = v - l.y;
                const float w = l.k * std::exp(-(dx * dx + dy * dy) / (l.r * l.r));
                r += (l.cr - r) * w * 0.6f, g += (l.cg - g) * w * 0.6f, b += (l.cb - b) * w * 0.6f;
                // Their reflections on the sea.
                const float ry = v - (2 * horizon - l.y);
                const float wr = l.k * 0.4f * std::exp(-(dx * dx * 6 + ry * ry * 0.4f) / (l.r * l.r));
                if (v > horizon) r += (l.cr - r) * wr * 0.4f, g += (l.cg - g) * wr * 0.4f, b += (l.cb - b) * wr * 0.4f;
            }
            const float vig = 1 - 0.35f * ((u - 0.5f) * (u - 0.5f) * 2 + (v - 0.5f) * (v - 0.5f) * 2);
            seed = seed * 1664525u + 1013904223u;
            const float n = (static_cast<float>((seed >> 24) & 0xFF) / 255.0f - 0.5f) * 5;
            auto cl = [](float f2) { return static_cast<std::uint32_t>(std::clamp(f2, 0.0f, 255.0f)); };
            row[x] = 0xFF000000u | (cl(r * vig + n) << 16) | (cl(g * vig + n) << 8) | cl(b * vig + n);
        }
    }
    bmp.UnlockBits(&d);
}

inline void HeroScene(sv::Ctx& c, Rect r, int f) {
    using namespace sv;
    Ui& ui = c.ui;
    // A darkening veil on the left for the title.
    for (int i = 0; i < 64; ++i) {
        const float k = static_cast<float>(i) / 63;
        const float x0 = std::round(r.x + r.w * 0.55f * static_cast<float>(i) / 64);
        const float x1 = std::round(r.x + r.w * 0.55f * static_cast<float>(i + 1) / 64);
        ui.FillRect({x0, r.y, x1 - x0, r.h}, Alpha(0x09090BFFu, 0.55f * (1 - k) * (1 - k)));
    }
    const float tx = r.x + 72;
    Badge(ui, {tx, r.y + 150}, "Header-only C++20  |  ScriptHook VI", {BadgeVariant::Outline, Rgb(0x22C55E)});
    ui.DrawText("shadcn-vi", tx - 4, r.y + 186, {84, 96, font::Bold}, Rgb(0xFAFAFA));
    ui.DrawText("shadcn/ui for GTA VI mods", tx, r.y + 292, {28, 36, font::Regular}, Rgb(0xE4E4E7));
    MutedText(ui, {tx, r.y + 340}, "Every shadcn/ui component, 11 themes, keyboard and pad focus,", {text::base, Rgb(0xA1A1AA)});
    MutedText(ui, {tx, r.y + 364}, "popups on deferred layers. Drawn with the engine's own primitives.", {text::base, Rgb(0xA1A1AA)});
    Button(c, Vec2{tx, r.y + 412}, BP(ButtonVariant::Default, "Get Started"));
    Button(c, Vec2{tx + 130, r.y + 412}, BP(ButtonVariant::Outline, "Components", "arrow-right"));
    KeyHint(ui, {tx, r.y + 476}, {"Tab", "Enter"}, "or the d-pad and Cross");

    // The components: a settings card with a select, switch, slider and buttons; a toast.
    const Rect card{r.x + 720, r.y + 110, 400, 346};
    Card(ui, card);
    Rect b = card.Inset(24);
    CardHeader(ui, b, "Radio settings", "Pick a station and how it plays.");
    static const std::string_view stations[] = {"Flash FM", "Vice City Radio", "Spotify"};
    static int st = 2;
    static SelectState ss;
    Label(ui, {b.x, b.y}, "Station");
    Select(c, "station", {b.x, b.y + 22, b.w, 36}, stations, st, ss);
    static bool shuffle = true, crossfade = false;
    Switch(c, {b.x, b.y + 86}, "Shuffle", shuffle);
    Switch(c, {b.x + 170, b.y + 86}, "Crossfade", crossfade);
    Label(ui, {b.x, b.y + 128}, "Volume");
    static float vol = 72;
    if (f == 1) c.SetFocus(c.GetID("volume"));
    Slider(c, "volume", {b.x, b.y + 148, b.w, 20}, vol);
    static const ToggleItem t[] = {{{}, "shuffle"}, {{}, "repeat"}, {{}, "heart"}};
    static unsigned tm = 0b101;
    ToggleGroup(c, "modes", {b.x, b.y + 188}, t, tm, true);
    Button(c, Vec2{b.Right() - 92, b.y + 188}, BP(ButtonVariant::Default, "Apply"));
    static Toaster toaster;
    if (f == 0) {
        toaster = Toaster{};
        toaster.area = {r.x + 690, r.y + 440, 460, 170};
        toaster.position = ToastPosition::TopCenter;
        toaster.margin = 30;
        ToastData d;
        d.kind = ToastKind::Success, d.title = "Now playing: Spotify", d.description = "Shuffle on, volume 72%", d.durationMs = 0;
        toaster.Push(d, -1000);
    }
    toaster.Draw(c);
}

}  // namespace gallery
