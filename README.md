# shadcn-vi

shadcn/ui's design system for GTA VI ScriptHook mods. A header-only C++20 library that draws shadcn-style cards,
buttons, badges, sliders, key caps, avatars and Sonner toasts with the three primitives ScriptHook VI gives a mod:
a solid rectangle, a line of text and a tinted image.

![Components](docs/components.png)
![Player](docs/player.png)

## Use

```cpp
#include <shadcn_vi/shadcn_vi.hpp>
#include <shadcn_vi/backend_shvi.hpp>

sv::ShviBackend backend;
sv::Ui ui(backend, sv::Theme::Zinc().WithBrand(sv::Rgb(0x1ED760)));

// once, from the script fiber: writes the embedded textures so texture_load can read them
ui.Init(dataDir / "shadcn-vi");

// every frame
const sv::Rect card = sv::Card(ui, {760, 320, 400, 240});
sv::Text(ui, {card.x + 20, card.y + 20}, "Now playing", {sv::text::sm.Medium()});
sv::Button(ui, sv::Vec2{card.x + 20, card.y + 60}, {.variant = sv::ButtonVariant::Ghost,
                                                    .size = sv::ButtonSize::Icon, .icon = "shuffle"});
```

Add `include/` to your include path (CMake: `add_subdirectory` and link `shadcn_vi::shadcn_vi`, or
`target_include_directories`). Units are pixels of a 1920x1080 screen, so shadcn's px values carry over; the
context converts to the engine's 0..1 coordinates and snaps edges to the real screen (`Ui::SetScreen`). Layouts
assume 16:9.

## What is in it

| Header | |
|---|---|
| `core.hpp` | colours (`0xRRGGBBAA`, `Alpha`, `Mix`), `Rect`, `Theme` (zinc dark, radius 8, `brand` accent override, `surfaceOpacity` 0.94), `Type` / `text::xs..xl`, `Backend`, `Ui` (rounded rects, 1 px borders, corner masks, shadows, text, icons, textures), `ScopedOpacity` |
| `components.hpp` | `Text`, `MutedText`, `Dot`, `Card`, `Separator`, `Badge`, `Button`, `Progress`, `Slider`, `Kbd`, `KeyHint`, `Image` (avatar), `Toast`, `Material` (Apple-style frosted panel: translucent fill, optional tint, white hairline, wide shadow) |
| `layout.hpp` | `AlignIn`, `CenterIn`, `StackLength`, `Row`, `Column` |
| `anim.hpp` | easing curves, `Approach`, `Presence` (enter / exit), `Tween`, `FrameClock` |
| `backend_shvi.hpp` | the ScriptHook VI backend |
| `backend_gdiplus.hpp` | a GDI+ backend that renders to a PNG (previews) |
| `assets.hpp` | generated: every texture as an embedded PNG |

## How it draws what the engine cannot

- **Rounded corners**: anti-aliased white quarter-disc textures (radii 2 to 32 px, four orientations), tinted by
  `draw_image`, plus three rects: a 9-slice whose pieces never overlap, so translucent fills stay even.
- **1 px borders**: quarter-ring corner textures and four 1 px rects, drawn over the fill like CSS's border-box.
- **Rounded images**: the image is drawn square, then "mask" corners (white outside the quarter disc) are painted
  over its corners in the colour behind it.
- **Shadows**: a blurred 9-slice (corners and edge gradients) under cards and toasts.
- **Text**: the engine sizes text by the font's full line (ascent + descent = 1.331 em for Segoe UI), so
  `Ui::Scale(type)` is `size * 1.331 / (1080 * 0.06)` and the glyphs sit in the CSS line box with half-leading.
  `Truncate` cuts with an ellipsis using the backend's widths (the SDK's advance table).
- **Non-Latin text**: the engine's ImGui font atlases hold U+0020..U+00FF only. A string with anything beyond
  goes, whole, through `text_dwrite.hpp` (DirectWrite with system font fallback, on a worker thread): a white PNG at
  2x, cached by hash of (text, face, size), drawn tinted on the engine text's baseline; truncation is by grapheme.
  `ui.SetTextFallback(&text)` once, `ui.Shutdown()` at unload.
- Every texture is drawn at 2x its 1080p size (a 1 px border is 2 texels), so bilinear sampling averages exactly 2x2.

`tools/make_assets.py` (pure Python, no packages) draws the textures and writes `include/shadcn_vi/assets.hpp`:
`python -I tools/make_assets.py [--png DIR]`.

## Icons

Lucide shapes on Lucide's 24-unit grid with 2-unit round strokes: play, pause, skip-back, skip-forward (filled, as
music players use them), shuffle, repeat, repeat-1, volume, volume-1, volume-2, volume-x, music, check, x, radio; and SF Symbols-style solid glyphs with rounded corners: play-fill, pause-fill,
backward-fill, forward-fill, speaker-fill, speaker-wave-3-fill. Each at 16, 20, 24 and 32 px. `ui.Icon("shuffle", box, 20, color)`.

## Build, tests, previews

`build.cmd` (MSVC) builds the tests and the preview, runs the tests and renders `docs/*.png` over a blurred
stand-in for a game scene. The preview uses the real layout code through `backend_gdiplus.hpp` (Segoe UI,
Segoe UI Bold and Bahnschrift from Windows; widths from the SDK's table, which matches GDI+ to 0.1%). With
`SHADCN_VI_PLAYER_UI` pointing at vi-spotify-radio's `src/player_ui.cpp` (the default when it sits next to this
folder) the preview also renders that mod's player panel from its own source.

## Credits

- The design (tokens, spacing, components) follows [shadcn/ui](https://ui.shadcn.com), MIT licence,
  Copyright (c) 2023 shadcn.
- Icon shapes follow [Lucide](https://lucide.dev), ISC licence, Copyright (c) Lucide Contributors.

shadcn-vi is not affiliated with or endorsed by shadcn/ui, Lucide, Rockstar Games or Take-Two Interactive.

MIT licence: see [LICENSE](LICENSE).
