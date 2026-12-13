// shadcn-vi's backend for ScriptHook VI (SDK 0.4.0): UI_DRAW_RECT, UI_DRAW_TEXT, draw_image and texture_load.
// Script fiber / tick callbacks only (the draw calls run on the game thread).
#pragma once
#include <shvi/shvi.hpp>
#include <shvi/ui.hpp>
#include <shvi/vi_ui.hpp>

#include "core.hpp"

namespace shadcn_vi {

class ShviBackend final : public Backend {
public:
    void Rect(float x, float y, float w, float h, Color rgba) override {
        shvi::invoke<void>(shvi::vi::engine::UI_DRAW_RECT, x, y, w, h, rgba);
    }
    void Text(const char* utf8, float x, float y, float scale, int font, Color rgba, int align) override {
        shvi::invoke<void>(shvi::vi::engine::UI_DRAW_TEXT, utf8, x, y, scale, font, rgba, align);
    }
    void Image(std::uint32_t id, float x, float y, float w, float h, Color rgba) override {
        shvi::draw_image(id, x, y, w, h, rgba);
    }
    float TextWidth(std::string_view s, float scale, int font) override {
        return shvi::ui::TextWidth(std::string(s), scale, font, style_);
    }
    bool TextureLoad(const char* path, std::uint32_t* id) override { return shvi::texture_load(path, id) == SHVI_OK; }

    shvi::ui::Style& style() { return style_; }   // textHeight / aspect used for measuring

private:
    shvi::ui::Style style_;
};

}  // namespace shadcn_vi
