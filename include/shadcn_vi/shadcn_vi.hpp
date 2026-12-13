// shadcn-vi: shadcn/ui's design system for GTA VI ScriptHook mods. Header-only, C++20.
//
//   #include <shadcn_vi/shadcn_vi.hpp>
//   #include <shadcn_vi/backend_shvi.hpp>
//   #include <shadcn_vi/input_shvi.hpp>
//   sv::ShviBackend backend;
//   sv::Ui ui(backend, sv::Theme::Preset("zinc"));
//   sv::Ctx ctx(ui);
//   ui.Init(cacheDir);                                      // once: writes the textures
//   api->keyboard_register(&sv::ShviInput::OnKey, &keys);   // once
//   every frame:
//     ctx.Begin(keys.Poll(nowMs));
//     if (sv::Button(ctx, sv::Vec2{760, 320}, {.label = "Save"})) Save();
//     sv::Switch(ctx, {760, 372}, "Airplane mode", airplane);
//     ctx.End();                                            // draws popups on top
#pragma once
#include "anim.hpp"
#include "components.hpp"
#include "controls.hpp"
#include "core.hpp"
#include "data.hpp"
#include "display.hpp"
#include "input.hpp"
#include "layout.hpp"
#include "overlays.hpp"
#include "sonner.hpp"

namespace sv = shadcn_vi;
