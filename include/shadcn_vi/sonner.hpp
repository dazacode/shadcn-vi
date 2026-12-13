// shadcn-vi Sonner: a stack of toasts in a screen corner. Push toasts from anywhere; draw the Toaster once a frame
// (after everything else, or inside a Ctx frame: it draws in its own layer on top).
//
//   sv::Toaster toaster;
//   toaster.Push({sv::ToastKind::Success, "Event has been created", "Sunday, December 03 at 9:00 AM"}, nowMs);
//   every frame:  toaster.Draw(ctx);   // returns the id of a toast whose action was run
#pragma once
#include <cmath>
#include <string>
#include <vector>

#include "overlays.hpp"

namespace shadcn_vi {

enum class ToastKind { Default, Success, Error, Info, Warning, Loading };
struct ToastData {
    ToastKind kind = ToastKind::Default;
    std::string title;
    std::string description;
    std::string action;             // a small primary button ("Undo"); empty: none
    float durationMs = 4000;        // 0: until dismissed (a Loading toast stays until Update)
};

class Toaster {
public:
    ToastPosition position = ToastPosition::BottomRight;
    float width = 356, margin = 24;
    Rect area{0, 0, Ui::kRefW, Ui::kRefH};   // the corner is this rect's
    int visible = 3;                // how many show (the rest wait)
    bool expanded = false;          // true: all visible toasts laid out (Sonner's hover state); false: stacked

    // Adds a toast; returns its id (for Update / Dismiss).
    int Push(ToastData d, double nowMs) {
        toasts_.push_back({next_, std::move(d), nowMs, 0});
        return next_++;
    }
    // Replaces a toast's content (a Loading toast turning into Success), restarting its timer.
    void Update(int id, ToastData d, double nowMs) {
        for (auto& t : toasts_)
            if (t.id == id) t.data = std::move(d), t.born = nowMs;
    }
    void Dismiss(int id) {
        for (auto& t : toasts_)
            if (t.id == id && t.leaving == 0) t.leaving = 1e-6;
    }
    std::size_t Count() const { return toasts_.size(); }

    // Draws the stack (newest in front). The front toast's action button takes focus with the rest of the frame's
    // items; returns the id of the toast whose action was run (that toast is dismissed), or -1.
    int Draw(Ctx& c) {
        Ui& ui = c.ui;
        const double now = c.Now();
        int hit = -1;
        // Expire.
        for (auto& t : toasts_)
            if (t.leaving == 0 && t.data.durationMs > 0 && t.data.kind != ToastKind::Loading && now - t.born > t.data.durationMs)
                t.leaving = now;
        std::erase_if(toasts_, [&](const Item& t) { return t.leaving > 0 && t.leaving > 1 && now - t.leaving > 200; });
        for (auto& t : toasts_)
            if (t.leaving > 0 && t.leaving < 1) t.leaving = now;
        const bool top = position <= ToastPosition::TopCenter;
        float x = 0;
        switch (position) {
            case ToastPosition::TopLeft: case ToastPosition::BottomLeft: x = area.x + margin; break;
            case ToastPosition::TopCenter: case ToastPosition::BottomCenter: x = area.CenterX() - width / 2; break;
            default: x = area.Right() - margin - width; break;
        }
        c.BeginOverlay(0x50AA0E5u, kZToast, false);
        const int n = static_cast<int>(toasts_.size());
        // Lay out newest first (the front), then draw back to front so the newest is on top.
        struct Placed {
            int i, shown;
            float offset;
        };
        std::vector<Placed> placed;
        float offset = 0, frontH = 0;
        for (int i = n - 1, shown = 0; i >= 0 && shown < visible; --i, ++shown) {
            const float h = Height(ui, toasts_[static_cast<std::size_t>(i)].data);
            if (shown == 0) frontH = h;
            placed.push_back({i, shown, offset});
            offset += h + 14;
        }
        for (auto it = placed.rbegin(); it != placed.rend(); ++it) {
            Item& t = toasts_[static_cast<std::size_t>(it->i)];
            const int shown = it->shown;
            const float h = Height(ui, t.data);
            const float age = static_cast<float>(now - t.born);
            const float in = anim::EaseOutCubic(std::min(1.0f, age / 300));
            const float out = t.leaving > 1 ? 1 - std::min(1.0f, static_cast<float>(now - t.leaving) / 200) : 1;
            // Stacked: each one behind peeks out 14 px and is 5 % narrower; expanded: laid out 14 px apart.
            const float depth = static_cast<float>(shown);
            const float scale = expanded ? 1 : 1 - 0.05f * depth;
            const float w = std::round(width * scale);
            const float lift = expanded ? it->offset : 14 * depth;
            const float hh = expanded || shown == 0 ? h : frontH;
            const float slide = (1 - in) * (hh + margin);
            const float y = top ? area.y + margin + lift - slide : area.Bottom() - margin - hh - lift + slide;
            const Rect r{std::round(x + (width - w) / 2), std::round(y), w, hh};
            ScopedOpacity fade(ui, in * out * (expanded || shown < 3 ? 1.0f : 0.0f));
            ui.Shadow(r, 4, 16, ui.theme.dark ? 0.4f : 0.1f);
            ui.RoundedRect(r, ui.theme.RadiusLg(), ui.theme.popover);
            ui.RoundedBorder(r, ui.theme.RadiusLg(), ui.theme.border);
            if (expanded || shown == 0) {
                if (DrawContent(c, r, t)) hit = t.id;
            }
        }
        c.EndOverlay();
        if (hit >= 0) Dismiss(hit);
        return hit;
    }

private:
    struct Item {
        int id;
        ToastData data;
        double born;
        double leaving;   // 0: showing; else when it started to leave
    };
    static const char* Icon(ToastKind k) {
        switch (k) {
            case ToastKind::Success: return "circle-check";
            case ToastKind::Error: return "circle-x";
            case ToastKind::Info: return "info";
            case ToastKind::Warning: return "alert-triangle";
            default: return nullptr;
        }
    }
    float Height(Ui& ui, const ToastData& d) const {
        const float textW = width - 32 - 24 - (d.action.empty() ? 0 : 72);
        float h = 20;
        if (!d.description.empty()) h += 2 + ParagraphHeight(ui, d.description, textW, text::sm);
        return std::max(56.0f, 32 + h);
    }
    // Sonner (richColors off): icon (16 px), title text-sm font-medium, description muted, action button right.
    bool DrawContent(Ctx& c, Rect r, const Item& t) {
        Ui& ui = c.ui;
        const Theme& th = ui.theme;
        Rect in = r.Inset(16);
        const ToastKind k = t.data.kind;
        if (k == ToastKind::Loading) {
            Spinner(ui, {in.x + 8, in.y + 10}, c.Now(), 16, th.mutedForeground);
            in.CutLeft(24);
        } else if (const char* icon = Icon(k)) {
            ui.Icon(icon, {in.x, in.y + 2, 16, 16}, 16, th.foreground);
            in.CutLeft(24);
        }
        bool hit = false;
        if (!t.data.action.empty()) {
            ButtonProps b{ButtonVariant::Default, ButtonSize::Sm, t.data.action};
            const float bw = ButtonWidth(ui, b) - 8, bh = 24;
            const Rect br{in.Right() - bw, std::round(r.CenterY() - bh / 2), bw, bh};
            c.PushID(t.id);
            hit = Button(c, br, b, "action");
            c.PopID();
            in.CutRight(bw + 12);
        }
        const float textH = 20 + (t.data.description.empty() ? 0 : 2 + ParagraphHeight(ui, t.data.description, in.w, text::sm));
        const float y = std::round(r.CenterY() - textH / 2);
        Text(ui, {in.x, y}, t.data.title, {text::sm.Medium(), th.popoverForeground, Align::Left, in.w});
        if (!t.data.description.empty())
            Paragraph(ui, {in.x, y + 22, in.w, 0}, t.data.description, text::sm, th.mutedForeground);
        return hit;
    }

    std::vector<Item> toasts_;
    int next_ = 1;
};

}  // namespace shadcn_vi
