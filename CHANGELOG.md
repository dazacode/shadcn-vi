# Changelog

All notable changes to shadcn-vi are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Docs: Spotify Radio for GTA VI as the example mod, in the README and on its own page of the site, linked to
  its source at dazacode/gta6-spotify-radio.

## [1.0.0] - 2026-12-12

The first release: the full shadcn/ui component set for ScriptHook VI mods.

### Added

- The shadcn/ui component set: Accordion, Alert, Alert Dialog, Aspect Ratio, Avatar, Badge,
  Breadcrumb, Button, Button Group, Calendar, Card, Carousel, Chart, Checkbox, Collapsible, Combobox, Command,
  Context Menu, Data Table, Date Picker, Dialog, Drawer, Dropdown Menu, Empty, Field, Hover Card, Input,
  Input Group, Input OTP, Item, Kbd, Label, Menubar, Navigation Menu, Pagination, Popover, Progress, Radio Group,
  Resizable, Scroll Area, Select, Separator, Sheet, Sidebar, Skeleton, Slider, Sonner, Spinner, Switch, Table,
  Tabs, Textarea, Toggle, Toggle Group and Tooltip, plus the Apple-style Material panel.
- An immediate-mode input and focus layer (`input.hpp`, `sv::Ctx`): tab order, arrow and d-pad navigation, IDs
  from labels with an ID stack, deferred popup layers that capture focus, and focus-visible rings.
  `input_shvi.hpp` fills it from ScriptHook VI's keyboard callback.
- Themes: shadcn's base colours (zinc, slate, stone, neutral, gray) and colour themes (blue, green, orange, rose,
  violet, yellow), each dark or light, switchable at runtime; `chart` colours; a `brand` accent override.
- Primitives in `core.hpp`: rounded rectangles from anti-aliased corner textures, 1 px borders, image corner
  masks, 9-slice shadows, text in the CSS line box, Lucide-style icons at 16, 20, 24 and 32 px, `ScopedOpacity`.
- Layout helpers (`layout.hpp`) and animation helpers (`anim.hpp`: easing, `Presence`, `Tween`, `FrameClock`).
- `text_dwrite.hpp`: a DirectWrite fallback for strings beyond Latin-1 (CJK, Korean, Cyrillic, Greek, Arabic,
  Thai), rendered on a worker thread and truncated by grapheme cluster.
- `backend_gdiplus.hpp` and the `preview` target: offline PNG previews of every component.
- Tests against a recording backend, CI on Windows (MSVC, Debug and Release), and a documentation site.

[Unreleased]: https://github.com/dazacode/shadcn-vi/compare/v1.0.0...HEAD
[1.0.0]: https://github.com/dazacode/shadcn-vi/releases/tag/v1.0.0
