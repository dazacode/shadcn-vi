<!-- The gen:components and gen:screenshots blocks are written by scripts/gen_docs.py from docs/components.json. -->

![shadcn-vi: shadcn/ui components for GTA VI ScriptHook mods](docs/hero.png)

# shadcn-vi

[![CI](https://github.com/dazacode/shadcn-vi/actions/workflows/ci.yml/badge.svg)](https://github.com/dazacode/shadcn-vi/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](https://en.cppreference.com/w/cpp/20)
[![Header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](#quick-start)
[![Platform: Windows](https://img.shields.io/badge/platform-Windows-0078D6.svg)](#faq)

**shadcn/ui for GTA VI mods.** shadcn-vi is a header-only C++20 UI library for GTA 6 mods made with
[ScriptHook VI](https://github.com/modpapi/scripthook-vi). It brings the shadcn/ui design system (the zinc theme and
the other presets, about 55 components and Lucide-style icons) into the game. Every component is drawn with the
three primitives a ScriptHook VI mod has: a solid rectangle, a line of text and a tinted image. It is an
immediate-mode library: you call each component every frame, so a ScriptHookVI menu or game overlay keeps no widget
tree and needs no Direct3D hook or extra DLL.

**Documentation:** <https://dazacode.github.io/shadcn-vi/>

## Contents

- [Features](#features)
- [Screenshots](#screenshots)
- [Example mod: Spotify Radio](#example-mod-spotify-radio)
- [On the phone: phone-kit](#on-the-phone-phone-kit)
- [Quick start](#quick-start)
- [Components](#components)
- [Theming](#theming)
- [Input and controllers](#input-and-controllers)
- [Unicode text](#unicode-text)
- [Preview renderer](#preview-renderer)
- [How it draws what the engine cannot](#how-it-draws-what-the-engine-cannot)
- [FAQ](#faq)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [Credits](#credits)
- [License](#license)

## Features

- **The shadcn/ui component set** in C++: buttons, cards, dialogs, menus, tabs, tables, sliders, Sonner toasts and
  the rest, with shadcn's sizes, spacing and tokens in pixels.
- **Header-only C++20.** Add `include/` to your include path or link `shadcn_vi::shadcn_vi`. Textures are embedded
  in a header and written to disk once at startup.
- **Themes:** shadcn's base colours (zinc, slate, stone, neutral, gray) and colour themes (blue, green, orange, rose,
  violet, yellow), dark or light, switchable at runtime, plus a brand accent.
- **Lucide icons** on Lucide's 24-unit grid with 2-unit round strokes, at 16, 20, 24 and 32 px, plus a few
  SF Symbols-style filled media glyphs.
- **Unicode text.** The game's fonts stop at Latin-1. CJK, Korean, Cyrillic, Greek, Arabic and Thai go through
  DirectWrite with Windows' font fallback.
- **Offline preview renderer.** A GDI+ backend renders the same layout code to PNG, so you can work on a mod's UI
  without starting the game.
- **Keyboard and controller input:** an immediate-mode focus model (`sv::Ctx`). Tab order, arrow and d-pad
  navigation, popups that keep focus until they close, and IDs from labels as in Dear ImGui.
- **Material panel:** an Apple-style translucent panel for media UIs.
- **Small backend interface:** five virtual functions (rect, text, image, text width, texture load). The tests run
  against a recording backend with no game and no GPU.

## Screenshots

<!-- gen:screenshots -->
![Every component in the dark theme](docs/components/gallery-dark.png)

![Every component in the light theme](docs/components/gallery-light.png)

![The Spotify Radio mod's player panel and toast, drawn with shadcn-vi](docs/player.png)
<!-- /gen:screenshots -->

## Example mod: Spotify Radio

The reference mod for shadcn-vi is **Spotify Radio for GTA VI**, and so far it is the only mod built with it. It adds
Spotify as a real station on the game's radio wheel. While you are tuned in, the radio menu shows an Apple-style
Now Playing panel, and every new song pops up as a toast. Source and downloads:
[dazacode/gta6-spotify-radio](https://github.com/dazacode/gta6-spotify-radio).

| Playing | Paused, long Korean title | No artwork |
| --- | --- | --- |
| <img src="docs/player.png" alt="Spotify Radio's Now Playing panel in GTA VI, drawn with shadcn-vi" width="280"> | <img src="docs/player-paused.png" alt="The paused panel with a truncated Korean title" width="280"> | <img src="docs/player-noart.png" alt="The panel with no artwork and a Russian title" width="280"> |

What it uses:

- **`sv::Material`:** the translucent panel and toast, tinted with the album cover's average colour.
- **`sv::Text`** with the DirectWrite fallback: titles in Japanese, Korean, Russian and other scripts, cut to fit
  with an ellipsis.
- **`sv::Slider`, `ui.Icon`:** the scrubber, the volume slider, and the filled play, pause and skip glyphs, which
  pulse when their key is pressed.
- **`sv::ScopedOpacity`, `anim.hpp`:** the panel slides and fades in when the radio wheel opens, and the toast
  slides in from the top right.
- **The GDI+ preview backend:** the screenshots above come from the mod's real `player_ui.cpp`, rendered offline
  without starting the game.

The toast, trimmed from the mod:

```cpp
sv::Rect Toast(sv::Ui& ui, const media::Track& t, float presence, const Art& art) {
    constexpr float w = 360, h = 66, margin = 24, cover = 38;
    const sv::Rect r{1920 - margin - w, std::round(margin - (1 - presence) * 28), w, h};
    sv::ScopedOpacity fade(ui, presence);            // fades everything below
    const sv::MaterialProps mat = PanelMaterial(art, 18);
    sv::Material(ui, r, mat);                         // the frosted card
    sv::Rect c = r.Inset(14);
    Artwork(ui, sv::AlignIn(c.CutLeft(cover), cover, cover, sv::Align::Left, sv::VAlign::Center), 1, 8, art,
            sv::MaterialFill(mat));
    c.CutLeft(12);
    const float ty = std::round(c.CenterY() - 20);
    sv::Text(ui, {c.x, ty}, t.title, {{15, 20, sv::font::Bold}, White(1), sv::Align::Left, c.w});
    sv::Text(ui, {c.x, ty + 20}, t.artist, {{15, 20, sv::font::Regular}, White(0.60f), sv::Align::Left, c.w});
    return r;
}
```

Setup, once at load:

```cpp
sv::Ui g_ui(g_backend, sv::Theme::Zinc());
g_ui.SetScreen(screenW, screenH);
g_ui.Init(dataDir / L"shadcn-vi");                   // writes the embedded textures once
g_text.SetCacheDir(dataDir / L"shadcn-vi" / L"text");
g_ui.SetTextFallback(&g_text);                        // DirectWrite for anything past Latin-1
```

Building a mod with shadcn-vi? Open an issue or a discussion and it can be listed here.

## On the phone: phone-kit

[phone-kit](https://github.com/dazacode/phone-kit) puts web apps on the GTA VI iFruit phone, and it
ships shadcn-vi for them: the same themes, Lucide icons and components as CSS and JavaScript, generated
from this repo so they stay in step. A mod can have a shadcn-vi menu in C++ and a phone app in HTML
that look like one product.

<p align="center"><img src="https://raw.githubusercontent.com/dazacode/phone-kit/main/docs/images/shadcn-vi-gallery.jpg" width="260" alt="shadcn-vi components in a phone-kit app">
&nbsp;&nbsp;<img src="https://raw.githubusercontent.com/dazacode/phone-kit/main/docs/images/wallet.jpg" width="260" alt="phone-kit's Wallet example built with shadcn-vi"></p>

```html
<html data-theme="zinc">
<link rel="stylesheet" href="/sdk/shadcn-vi/shadcn-vi.css">
<script src="/sdk/shadcn-vi/shadcn-vi.js"></script>
<button class="sv-button" autofocus><i data-icon="play"></i>Play</button>
```

See [phone-kit's shadcn-vi guide](https://github.com/dazacode/phone-kit/blob/main/docs/SHADCN-VI.md).

## Quick start

You need MSVC (Visual Studio 2022 or newer, x64), CMake 3.24 or newer and the
[ScriptHook VI SDK 0.4.0](https://github.com/modpapi/scripthook-vi/releases/tag/v0.4.0).

### Add the library

With CMake FetchContent:

```cmake
include(FetchContent)
FetchContent_Declare(shadcn_vi
  GIT_REPOSITORY https://github.com/dazacode/shadcn-vi.git
  GIT_TAG        v1.0.0)
FetchContent_MakeAvailable(shadcn_vi)

target_link_libraries(my_mod PRIVATE shadcn_vi::shadcn_vi)
```

Or with `add_subdirectory`, from a submodule or a copy:

```cmake
add_subdirectory(third_party/shadcn-vi)
target_link_libraries(my_mod PRIVATE shadcn_vi::shadcn_vi)
```

When shadcn-vi is not the top-level project, it defines only the interface target; its tests and preview are
skipped. Without CMake, add `include/` to the include path and compile as C++20 (`/std:c++20 /utf-8` with MSVC).

### A minimal mod

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_mod LANGUAGES C CXX)

set(SHVI_SDK "C:/sdk/shvi-sdk-0.4.0" CACHE PATH "Unpacked shvi-sdk-0.4.0")
include(${SHVI_SDK}/sdk/cmake/ShviMod.cmake)

include(FetchContent)
FetchContent_Declare(shadcn_vi GIT_REPOSITORY https://github.com/dazacode/shadcn-vi.git GIT_TAG v1.0.0)
FetchContent_MakeAvailable(shadcn_vi)

shvi_add_mod(my_mod SOURCES main.cpp)   # builds my_mod.asi
target_link_libraries(my_mod PRIVATE shadcn_vi::shadcn_vi)
if(MSVC)
  target_compile_options(my_mod PRIVATE /utf-8)
endif()
```

`main.cpp`:

```cpp
// A ScriptHook VI mod that draws a shadcn card in the top-right corner of the screen.
#include <shvi/platform.h>
#include <shvi/shvi.hpp>

#include <shadcn_vi/backend_shvi.hpp>
#include <shadcn_vi/shadcn_vi.hpp>

#include <filesystem>

namespace {

sv::ShviBackend g_backend;
sv::Ui g_ui(g_backend, sv::Theme::Zinc());

void ScriptMain(void*) {
    // The "shvi" folder next to the game, with a trailing separator.
    char dir[1024] = {};
    shvi_mod_data_dir(dir, sizeof(dir));
    g_ui.Init(std::filesystem::path(dir) / "my-mod" / "shadcn-vi");   // writes the textures once

    for (;;) {
        const sv::Rect card = sv::Card(g_ui, {1496, 24, 400, 132});
        const sv::Rect in = card.Inset(24);
        sv::Text(g_ui, {in.x, in.y}, "My mod", {sv::text::sm.Medium()});
        sv::MutedText(g_ui, {in.x, in.y + 20}, "Drawn with shadcn-vi");
        sv::Badge(g_ui, {in.x, in.y + 52}, "Ready", {.variant = sv::BadgeVariant::Secondary});
        sv::KeyHint(g_ui, {in.x + 80, in.y + 53}, {"F5"}, "Open menu");
        shvi::wait(0);   // next frame
    }
}

}  // namespace

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* a) {
    if (!shvi_api_compatible(a)) return SHVI_E_ABI_MISMATCH;
    shvi::api() = a;
    return a->script_register(SHVI_THIS_MODULE, ScriptMain, nullptr);
}
```

Build with `cmake -S . -B build -A x64 && cmake --build build --config Release`, then copy `my_mod.asi` to
`<game>\shvi\plugins\`.

Units are pixels of a 1920x1080 screen, so shadcn's px values carry over (`p-4` is 16, `h-9` is 36). The context
converts to the engine's 0..1 coordinates and snaps edges to the real screen; call `ui.SetScreen(w, h)` with the
real resolution. Layouts assume 16:9. Each component returns the `Rect` it drew, and `layout.hpp` has `Row`, `Column`,
`AlignIn` and `Rect::Cut*` for flexbox-style layout. The full walkthrough is in
[Getting started](https://dazacode.github.io/shadcn-vi/getting-started.html).

## Components

Click a name for its section on the docs site. The previews come from the GDI+ renderer and the same code a mod runs.

<!-- gen:components -->
| Component | Preview | Header | Description |
|---|---|---|---|
| [Accordion](https://dazacode.github.io/shadcn-vi/components.html#accordion) | <a href="docs/components/accordion.png"><img src="docs/components/accordion.png" alt="Accordion preview" width="200"></a> | `controls.hpp` | A vertically stacked set of interactive headings that each reveal a section of content. |
| [Alert](https://dazacode.github.io/shadcn-vi/components.html#alert) | <a href="docs/components/alert.png"><img src="docs/components/alert.png" alt="Alert preview" width="200"></a> | `display.hpp` | Displays a callout for user attention. |
| [Alert Dialog](https://dazacode.github.io/shadcn-vi/components.html#alert-dialog) | <a href="docs/components/alert-dialog.png"><img src="docs/components/alert-dialog.png" alt="Alert Dialog preview" width="200"></a> | `overlays.hpp` | A modal dialog that interrupts the user with important content and expects a response. |
| [Aspect Ratio](https://dazacode.github.io/shadcn-vi/components.html#aspect-ratio) | <a href="docs/components/aspect-ratio.png"><img src="docs/components/aspect-ratio.png" alt="Aspect Ratio preview" width="200"></a> | `display.hpp` | Displays content within a desired ratio. |
| [Avatar](https://dazacode.github.io/shadcn-vi/components.html#avatar) | <a href="docs/components/avatar.png"><img src="docs/components/avatar.png" alt="Avatar preview" width="200"></a> | `display.hpp` | An image element with a fallback for representing the user. |
| [Badge](https://dazacode.github.io/shadcn-vi/components.html#badge) | <a href="docs/components/badge.png"><img src="docs/components/badge.png" alt="Badge preview" width="200"></a> | `components.hpp` | Displays a badge or a component that looks like a badge. |
| [Breadcrumb](https://dazacode.github.io/shadcn-vi/components.html#breadcrumb) | <a href="docs/components/breadcrumb.png"><img src="docs/components/breadcrumb.png" alt="Breadcrumb preview" width="200"></a> | `controls.hpp` | Displays the path to the current resource using a hierarchy of links. |
| [Button](https://dazacode.github.io/shadcn-vi/components.html#button) | <a href="docs/components/button.png"><img src="docs/components/button.png" alt="Button preview" width="200"></a> | `controls.hpp` | Displays a button or a component that looks like a button. |
| [Button Group](https://dazacode.github.io/shadcn-vi/components.html#button-group) | <a href="docs/components/button-group.png"><img src="docs/components/button-group.png" alt="Button Group preview" width="200"></a> | `controls.hpp` | A container that groups related buttons together with consistent styling. |
| [Calendar](https://dazacode.github.io/shadcn-vi/components.html#calendar) | <a href="docs/components/calendar.png"><img src="docs/components/calendar.png" alt="Calendar preview" width="200"></a> | `data.hpp` | A date field component that allows users to enter and edit dates. |
| [Card](https://dazacode.github.io/shadcn-vi/components.html#card) | <a href="docs/components/card.png"><img src="docs/components/card.png" alt="Card preview" width="200"></a> | `display.hpp` | Displays a card with header, content, and footer. |
| [Carousel](https://dazacode.github.io/shadcn-vi/components.html#carousel) | <a href="docs/components/carousel.png"><img src="docs/components/carousel.png" alt="Carousel preview" width="200"></a> | `controls.hpp` | A carousel with motion and swipe built using Embla. |
| [Chart](https://dazacode.github.io/shadcn-vi/components.html#chart) | <a href="docs/components/chart.png"><img src="docs/components/chart.png" alt="Chart preview" width="200"></a> | `data.hpp` | Bar, line and area charts with a tooltip, from your theme's chart colours. |
| [Checkbox](https://dazacode.github.io/shadcn-vi/components.html#checkbox) | <a href="docs/components/checkbox.png"><img src="docs/components/checkbox.png" alt="Checkbox preview" width="200"></a> | `controls.hpp` | A control that allows the user to toggle between checked and not checked. |
| [Collapsible](https://dazacode.github.io/shadcn-vi/components.html#collapsible) | <a href="docs/components/collapsible.png"><img src="docs/components/collapsible.png" alt="Collapsible preview" width="200"></a> | `controls.hpp` | An interactive component which expands/collapses a panel. |
| [Combobox](https://dazacode.github.io/shadcn-vi/components.html#combobox) | <a href="docs/components/combobox.png"><img src="docs/components/combobox.png" alt="Combobox preview" width="200"></a> | `overlays.hpp` | Autocomplete input and command palette with a list of suggestions. |
| [Command](https://dazacode.github.io/shadcn-vi/components.html#command) | <a href="docs/components/command.png"><img src="docs/components/command.png" alt="Command preview" width="200"></a> | `overlays.hpp` | Fast, composable, unstyled command menu. |
| [Context Menu](https://dazacode.github.io/shadcn-vi/components.html#context-menu) | <a href="docs/components/context-menu.png"><img src="docs/components/context-menu.png" alt="Context Menu preview" width="200"></a> | `overlays.hpp` | Displays a menu at the pointer or the focused area, opened with the menu key. |
| [Data Table](https://dazacode.github.io/shadcn-vi/components.html#data-table) | <a href="docs/components/data-table.png"><img src="docs/components/data-table.png" alt="Data Table preview" width="200"></a> | `data.hpp` | Powerful table and datagrids: sorting, filtering, row selection and pagination. |
| [Date Picker](https://dazacode.github.io/shadcn-vi/components.html#date-picker) | <a href="docs/components/date-picker.png"><img src="docs/components/date-picker.png" alt="Date Picker preview" width="200"></a> | `data.hpp` | A date picker component with range and presets. |
| [Dialog](https://dazacode.github.io/shadcn-vi/components.html#dialog) | <a href="docs/components/dialog.png"><img src="docs/components/dialog.png" alt="Dialog preview" width="200"></a> | `overlays.hpp` | A window overlaid on either the primary window or another dialog window. |
| [Drawer](https://dazacode.github.io/shadcn-vi/components.html#drawer) | <a href="docs/components/drawer.png"><img src="docs/components/drawer.png" alt="Drawer preview" width="200"></a> | `overlays.hpp` | A drawer component, rising from the bottom of the screen. |
| [Dropdown Menu](https://dazacode.github.io/shadcn-vi/components.html#dropdown-menu) | <a href="docs/components/dropdown-menu.png"><img src="docs/components/dropdown-menu.png" alt="Dropdown Menu preview" width="200"></a> | `overlays.hpp` | Displays a menu to the user, triggered by a button. |
| [Empty](https://dazacode.github.io/shadcn-vi/components.html#empty) | <a href="docs/components/empty.png"><img src="docs/components/empty.png" alt="Empty preview" width="200"></a> | `display.hpp` | Use the Empty component to display an empty state. |
| [Field](https://dazacode.github.io/shadcn-vi/components.html#field) | <a href="docs/components/field.png"><img src="docs/components/field.png" alt="Field preview" width="200"></a> | `display.hpp` | Combine labels, controls, and help text to compose accessible form fields. |
| [Hover Card](https://dazacode.github.io/shadcn-vi/components.html#hover-card) | <a href="docs/components/hover-card.png"><img src="docs/components/hover-card.png" alt="Hover Card preview" width="200"></a> | `overlays.hpp` | For sighted users to preview content available behind a link. |
| [Input](https://dazacode.github.io/shadcn-vi/components.html#input) | <a href="docs/components/input.png"><img src="docs/components/input.png" alt="Input preview" width="200"></a> | `controls.hpp` | Displays a form input field or a component that looks like an input field (TextInput). |
| [Input Group](https://dazacode.github.io/shadcn-vi/components.html#input-group) | <a href="docs/components/input-group.png"><img src="docs/components/input-group.png" alt="Input Group preview" width="200"></a> | `controls.hpp` | Display additional information or actions to an input or textarea. |
| [Input OTP](https://dazacode.github.io/shadcn-vi/components.html#input-otp) | <a href="docs/components/input-otp.png"><img src="docs/components/input-otp.png" alt="Input OTP preview" width="200"></a> | `controls.hpp` | Accessible one-time password component with copy paste functionality. |
| [Item](https://dazacode.github.io/shadcn-vi/components.html#item) | <a href="docs/components/item.png"><img src="docs/components/item.png" alt="Item preview" width="200"></a> | `controls.hpp` | A versatile component that you can use to display any content. |
| [Kbd](https://dazacode.github.io/shadcn-vi/components.html#kbd) | <a href="docs/components/kbd.png"><img src="docs/components/kbd.png" alt="Kbd preview" width="200"></a> | `components.hpp` | Used to display textual user input from keyboard. |
| [Label](https://dazacode.github.io/shadcn-vi/components.html#label) | <a href="docs/components/label.png"><img src="docs/components/label.png" alt="Label preview" width="200"></a> | `display.hpp` | Renders an accessible label associated with controls. |
| [Material](https://dazacode.github.io/shadcn-vi/components.html#material) | <a href="docs/components/material.png"><img src="docs/components/material.png" alt="Material preview" width="200"></a> | `components.hpp` | An Apple-style frosted panel over the game scene (the cover's colour can tint it). |
| [Menubar](https://dazacode.github.io/shadcn-vi/components.html#menubar) | <a href="docs/components/menubar.png"><img src="docs/components/menubar.png" alt="Menubar preview" width="200"></a> | `overlays.hpp` | A visually persistent menu common in desktop applications. |
| [Navigation Menu](https://dazacode.github.io/shadcn-vi/components.html#navigation-menu) | <a href="docs/components/navigation-menu.png"><img src="docs/components/navigation-menu.png" alt="Navigation Menu preview" width="200"></a> | `overlays.hpp` | A collection of links for navigating websites. |
| [Pagination](https://dazacode.github.io/shadcn-vi/components.html#pagination) | <a href="docs/components/pagination.png"><img src="docs/components/pagination.png" alt="Pagination preview" width="200"></a> | `controls.hpp` | Pagination with page navigation, next and previous links. |
| [Popover](https://dazacode.github.io/shadcn-vi/components.html#popover) | <a href="docs/components/popover.png"><img src="docs/components/popover.png" alt="Popover preview" width="200"></a> | `overlays.hpp` | Displays rich content in a portal, triggered by a button. |
| [Progress](https://dazacode.github.io/shadcn-vi/components.html#progress) | <a href="docs/components/progress.png"><img src="docs/components/progress.png" alt="Progress preview" width="200"></a> | `components.hpp` | Displays an indicator showing the completion progress of a task. |
| [Radio Group](https://dazacode.github.io/shadcn-vi/components.html#radio-group) | <a href="docs/components/radio-group.png"><img src="docs/components/radio-group.png" alt="Radio Group preview" width="200"></a> | `controls.hpp` | A set of checkable buttons where no more than one can be checked at a time. |
| [Resizable](https://dazacode.github.io/shadcn-vi/components.html#resizable) | <a href="docs/components/resizable.png"><img src="docs/components/resizable.png" alt="Resizable preview" width="200"></a> | `controls.hpp` | Resizable panel groups (a focusable handle moves with the arrows when there is no mouse). |
| [Scroll Area](https://dazacode.github.io/shadcn-vi/components.html#scroll-area) | <a href="docs/components/scroll-area.png"><img src="docs/components/scroll-area.png" alt="Scroll Area preview" width="200"></a> | `controls.hpp` | A scrolling list; rows are culled (the engine has no clipping). |
| [Select](https://dazacode.github.io/shadcn-vi/components.html#select) | <a href="docs/components/select.png"><img src="docs/components/select.png" alt="Select preview" width="200"></a> | `overlays.hpp` | Displays a list of options for the user to pick from, triggered by a button. |
| [Separator](https://dazacode.github.io/shadcn-vi/components.html#separator) | <a href="docs/components/separator.png"><img src="docs/components/separator.png" alt="Separator preview" width="200"></a> | `components.hpp` | Visually or semantically separates content. |
| [Sheet](https://dazacode.github.io/shadcn-vi/components.html#sheet) | <a href="docs/components/sheet.png"><img src="docs/components/sheet.png" alt="Sheet preview" width="200"></a> | `overlays.hpp` | Extends the Dialog component to display content that complements the main content. |
| [Sidebar](https://dazacode.github.io/shadcn-vi/components.html#sidebar) | <a href="docs/components/sidebar.png"><img src="docs/components/sidebar.png" alt="Sidebar preview" width="200"></a> | `controls.hpp` | A composable, themeable and customizable sidebar component. |
| [Skeleton](https://dazacode.github.io/shadcn-vi/components.html#skeleton) | <a href="docs/components/skeleton.png"><img src="docs/components/skeleton.png" alt="Skeleton preview" width="200"></a> | `display.hpp` | Use to show a placeholder while content is loading. |
| [Slider](https://dazacode.github.io/shadcn-vi/components.html#slider) | <a href="docs/components/slider.png"><img src="docs/components/slider.png" alt="Slider preview" width="200"></a> | `controls.hpp` | An input where the user selects a value from within a given range. |
| [Sonner](https://dazacode.github.io/shadcn-vi/components.html#sonner) | <a href="docs/components/sonner.png"><img src="docs/components/sonner.png" alt="Sonner preview" width="200"></a> | `sonner.hpp` | An opinionated toast stack: success, error, info, loading and action toasts. |
| [Spinner](https://dazacode.github.io/shadcn-vi/components.html#spinner) | <a href="docs/components/spinner.png"><img src="docs/components/spinner.png" alt="Spinner preview" width="200"></a> | `display.hpp` | An indicator that can be used to show a loading state. |
| [Switch](https://dazacode.github.io/shadcn-vi/components.html#switch) | <a href="docs/components/switch.png"><img src="docs/components/switch.png" alt="Switch preview" width="200"></a> | `controls.hpp` | A control that allows the user to toggle between checked and not checked. |
| [Table](https://dazacode.github.io/shadcn-vi/components.html#table) | <a href="docs/components/table.png"><img src="docs/components/table.png" alt="Table preview" width="200"></a> | `display.hpp` | A responsive table component. |
| [Tabs](https://dazacode.github.io/shadcn-vi/components.html#tabs) | <a href="docs/components/tabs.png"><img src="docs/components/tabs.png" alt="Tabs preview" width="200"></a> | `controls.hpp` | A set of layered sections of content, displayed one at a time. |
| [Textarea](https://dazacode.github.io/shadcn-vi/components.html#textarea) | <a href="docs/components/textarea.png"><img src="docs/components/textarea.png" alt="Textarea preview" width="200"></a> | `controls.hpp` | Displays a form textarea or a component that looks like a textarea. |
| [Toggle](https://dazacode.github.io/shadcn-vi/components.html#toggle) | <a href="docs/components/toggle.png"><img src="docs/components/toggle.png" alt="Toggle preview" width="200"></a> | `controls.hpp` | A two-state button that can be either on or off. |
| [Toggle Group](https://dazacode.github.io/shadcn-vi/components.html#toggle-group) | <a href="docs/components/toggle-group.png"><img src="docs/components/toggle-group.png" alt="Toggle Group preview" width="200"></a> | `controls.hpp` | A set of two-state buttons that can be toggled on or off. |
| [Tooltip](https://dazacode.github.io/shadcn-vi/components.html#tooltip) | <a href="docs/components/tooltip.png"><img src="docs/components/tooltip.png" alt="Tooltip preview" width="200"></a> | `overlays.hpp` | A popup that displays information related to an element when it is focused or hovered. |
<!-- /gen:components -->

| Header | Contents |
|---|---|
| `shadcn_vi.hpp` | Includes the portable headers and defines the `sv` namespace alias |
| `core.hpp` | Colours, `Rect`, `Theme`, the type scale, `Backend`, and `Ui` (rounded rects, borders, shadows, text, icons) |
| `components.hpp` | The components |
| `layout.hpp` | `AlignIn`, `CenterIn`, `StackLength`, `Row`, `Column` |
| `anim.hpp` | Easing curves, `Approach`, `Presence` (enter and exit), `Tween`, `FrameClock` |
| `backend_shvi.hpp` | The ScriptHook VI backend |
| `backend_gdiplus.hpp` | GDI+ backend that renders to PNG (previews) |
| `text_dwrite.hpp` | DirectWrite fallback for text beyond Latin-1 |
| `assets.hpp` | Generated: every texture as an embedded PNG |

The [API reference](https://dazacode.github.io/shadcn-vi/api.html) lists every declaration with its comment.

## Theming

```cpp
sv::Ui ui(backend, sv::Theme::Zinc());                  // the default: zinc, dark
ui.theme = sv::Theme::Slate(/*dark=*/false);            // a base colour, light
ui.theme = sv::Theme::Preset("violet");                 // a colour theme by name (sv::kThemePresets lists them)
ui.theme = sv::Theme::Zinc().WithBrand(sv::Rgb(0x1ED760));   // your mod's accent, e.g. Spotify green
```

`Theme` has shadcn/ui's tokens (`background`, `card`, `popover`, `primary`, `secondary`, `muted`, `accent`,
`destructive`, `border`, `input`, `ring`, `chart[5]`), plus `radius`, `surfaceOpacity` (cards over the game let a
little of it through) and `shadowOpacity`. Colours are `0xRRGGBBAA`; `sv::Alpha(c, 0.9f)` is Tailwind's
`bg-primary/90`. Components read `ui.theme` on every call, so a theme change shows on the next frame. See
[Theming](https://dazacode.github.io/shadcn-vi/theming.html).

## Input and controllers

Interactive components go through `sv::Ctx`, an immediate-mode input and focus layer in `input.hpp`. Each frame you
give it one `sv::Input` (the keys pressed this frame, and a pointer if the host has one), draw your components, and
end the frame:

```cpp
#include <shadcn_vi/input_shvi.hpp>

sv::ShviInput keys;   // once: a->keyboard_register(&sv::ShviInput::OnKey, &keys);
sv::Ctx ctx(ui);

// every frame
ctx.Begin(keys.Poll(nowMs));
// ... components ...
ctx.End();            // draws popups and menus on top
```

- **IDs** come from labels plus an ID stack, as in Dear ImGui: `"Save##toolbar"` shows "Save", and
  `ctx.PushID` / `ctx.PopID` scope repeated items.
- **Focus** moves in submission order with Tab and Shift+Tab, and spatially with the arrow keys or the d-pad.
  Enter, Space or Cross activates; Esc or Circle closes the topmost popup.
- **Popups** (dialogs, menus, selects) draw in deferred layers on top. While open they keep focus inside them, and
  when they close focus returns to whatever had it.
- **Focus rings** show only when focus came from the keyboard or pad, as with CSS `:focus-visible`.
- `sv::ShviInput` (`input_shvi.hpp`) fills `sv::Input` from ScriptHook VI's `keyboard_register`. It types text with
  the keyboard layout. On PS5 the runtime maps the pad to the same keys. SDK 0.4.0 reports no mouse pointer, so
  `Input::hasMouse` stays false there; another host can fill in the pointer fields.

`Kbd` and `KeyHint` draw the key caps that tell players what each key or button does.

## Unicode text

The engine's text comes from Dear ImGui font atlases baked with U+0020..U+00FF only, so anything else draws as
boxes. `text_dwrite.hpp` lays out any string with such a code point with DirectWrite and Windows' font fallback
(Japanese, Chinese, Korean, Cyrillic, Greek, Arabic, Thai and others). It renders the text white at 2x on a worker
thread, caches it as a PNG keyed by (text, face, size) and draws it tinted on the engine text's baseline. Truncation
with an ellipsis works by grapheme cluster.

```cpp
#include <shadcn_vi/text_dwrite.hpp>

sv::DWriteText text;
text.SetCacheDir(dataDir / "shadcn-vi" / "text");
ui.SetTextFallback(&text);
// ...
ui.Shutdown();   // at unload: joins the worker
```

## Preview renderer

`backend_gdiplus.hpp` draws the same calls into a bitmap with GDI+ and saves a PNG. It uses the same faces (Segoe UI,
Segoe UI Bold, Bahnschrift) and the SDK's advance-width table, which matches GDI+ to 0.1%, so text measures the same
as in game. The `preview` target renders every image in `docs/` over a blurred stand-in for a game scene.

```bat
build.cmd
```

or, by hand:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSHVI_SDK=C:/sdk/shvi-sdk-0.4.0
cmake --build build
ctest --test-dir build --output-on-failure
cmake --build build --target preview
```

The preview needs the SDK's `shvi/ui.hpp` for text widths. If `SHADCN_VI_PLAYER_UI` points at the Spotify Radio
mod's `src/player_ui.cpp` (the default when `vi-spotify-radio` sits next to this folder), the preview also renders
that mod's panel from its own source.

## How it draws what the engine cannot

- **Rounded corners:** anti-aliased white quarter-disc textures (radii 2 to 32 px, four orientations), tinted by
  `draw_image`, plus three rects. The 9-slice pieces never overlap, so translucent fills stay even.
- **1 px borders:** quarter-ring corner textures and four 1 px rects, drawn over the fill like CSS's border-box.
- **Rounded images:** the image is drawn square, then "mask" corners (white outside the quarter disc) are painted
  over its corners in the colour behind it.
- **Shadows:** a blurred 9-slice (corners and edge gradients) under cards and toasts.
- **Text metrics:** the engine sizes text by the font's full line (ascent + descent = 1.331 em for Segoe UI), so
  `Ui::Scale(type)` is `size * 1.331 / (1080 * 0.06)`, and the glyphs sit in the CSS line box with half-leading.
- Every texture is drawn at 2x its 1080p size (a 1 px border is 2 texels), so bilinear sampling averages exactly 2x2.

`tools/make_assets.py` (pure Python, no packages) draws the textures and writes `include/shadcn_vi/assets.hpp`:
`python -I tools/make_assets.py [--png DIR]`.

## FAQ

**Does it work in GTA Online?** No. ScriptHook VI is for story mode only. shadcn-vi only draws UI; it reads and
changes no game state.

**Why not Dear ImGui?** To draw ImGui, a mod has to hook the game's swap chain and ship a renderer. shadcn-vi uses only
the draw calls ScriptHook VI gives every mod, and aims at one specific look: shadcn/ui.

**Is there mouse support?** The input layer handles a pointer, but ScriptHook VI 0.4.0 does not report one, so in
game today navigation is by keyboard or gamepad focus (see [Input and controllers](#input-and-controllers)).

**Which platforms?** The game and ScriptHook VI run on Windows, and so do the DirectWrite and GDI+ parts. The core
headers (`core`, `components`, `layout`, `anim`) are portable C++20 with no Windows includes.

**Can I use it with GTA V or another game?** Write a `sv::Backend` (five functions) for that renderer. Only
`backend_shvi.hpp` depends on ScriptHook VI.

**Why does it write PNGs to disk?** `texture_load` reads files by path. `Ui::Init` writes the embedded textures
once and keeps files that are already there.

More in the [FAQ on the docs site](https://dazacode.github.io/shadcn-vi/faq.html).

## Roadmap

- [x] Primitives: rounded rects, 1 px borders, image corner masks, shadows, icons, type scale
- [x] DirectWrite fallback for text beyond Latin-1
- [x] GDI+ preview renderer
- [ ] 1.0: the full shadcn/ui component set, an input and focus model, light and dark themes with colour presets
- [ ] More Lucide icons, chosen by what mods ask for
- [ ] Right-to-left text layout
- [ ] Packaging for vcpkg

Suggestions are welcome in [Discussions](https://github.com/dazacode/shadcn-vi/discussions) or as a
[feature request](https://github.com/dazacode/shadcn-vi/issues/new/choose).

## Contributing

Bug reports, components and fixes are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) for the build, the tests,
the preview images and the code style. This project follows the [Contributor Covenant](CODE_OF_CONDUCT.md). To
report a security issue, see [SECURITY.md](SECURITY.md).

## Credits

- The design (tokens, spacing, components) follows [shadcn/ui](https://ui.shadcn.com), MIT licence,
  Copyright (c) 2023 shadcn.
- Icon shapes follow [Lucide](https://lucide.dev), ISC licence, Copyright (c) Lucide Contributors.
- Built on the [ScriptHook VI](https://github.com/modpapi/scripthook-vi) SDK.

shadcn-vi is not affiliated with or endorsed by shadcn, Vercel, Lucide, Rockstar Games or Take-Two Interactive. It
contains no game files.

## License

MIT. See [LICENSE](LICENSE). If you use shadcn-vi in research or want to cite it, see [CITATION.cff](CITATION.cff).
