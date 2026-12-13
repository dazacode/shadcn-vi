// shadcn-vi: shadcn/ui's design system for GTA VI ScriptHook mods. Header-only, C++20.
//
//   #include <shadcn_vi/shadcn_vi.hpp>
//   #include <shadcn_vi/backend_shvi.hpp>
//   sv::ShviBackend backend;
//   sv::Ui ui(backend, sv::Theme::Zinc().WithBrand(sv::Rgb(0x1ED760)));
//   ui.Init(cacheDir);                                 // once: writes the textures
//   sv::Card(ui, {760, 320, 400, 240});                // every frame
#pragma once
#include "anim.hpp"
#include "components.hpp"
#include "core.hpp"
#include "layout.hpp"

namespace sv = shadcn_vi;
