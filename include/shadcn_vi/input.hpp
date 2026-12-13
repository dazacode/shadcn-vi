// shadcn-vi input: an immediate-mode input and focus layer for keyboard, controller and (when the host has one) a
// mouse.
//
//   sv::Ctx ctx(ui);
//   every frame:  ctx.Begin(input);  ...components...;  ctx.End();
//
// Each interactive component takes the Ctx, makes an ID from its label (plus the ID stack, like Dear ImGui's PushID)
// and registers itself with ctx.Item(). Focus moves in submission order with Tab / Shift+Tab and spatially with the
// arrows (the d-pad); Enter / Space / Cross activates; Esc / Circle closes the topmost popup. Popups draw into
// deferred layers (BeginOverlay) that End() draws on top, and a popup that captures input keeps focus and the
// pointer inside it until it closes, when focus goes back to whatever had it before.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core.hpp"

namespace shadcn_vi {

// ---- one frame of input ---------------------------------------------------------------------------------------------
// Key fields are presses this frame (auto-repeat counts as more presses); held modifiers are states.
struct Input {
    bool up = false, down = false, left = false, right = false;   // arrows / d-pad
    bool accept = false;     // Enter, pad Cross / A
    bool space = false;      // Space: activates, except in a text field (where it is typed, in `text`)
    bool back = false;       // Esc, pad Circle / B
    bool tab = false, shiftTab = false;
    bool pageUp = false, pageDown = false, home = false, end = false;
    bool backspace = false, del = false;
    bool menu = false;       // the context-menu key (Apps, Shift+F10)
    bool selectAll = false;  // Ctrl+A
    bool shift = false, ctrl = false;                              // held
    std::string text;        // UTF-8 typed this frame (no control characters)

    bool hasMouse = false;   // the host reports a pointer
    Vec2 mouse{};            // in 1920x1080 reference px
    bool mouseDown = false, mousePressed = false, mouseReleased = false, mouseRightPressed = false;
    float wheel = 0;         // notches, + is up

    double timeMs = 0;       // a monotonic clock (animations, caret blink, tooltip delays)
};

using Id = std::uint32_t;

// FNV-1a, 32-bit, continuing from `seed`.
constexpr Id HashId(std::string_view s, Id seed = 2166136261u) {
    Id h = seed;
    for (char c : s) {
        h ^= static_cast<unsigned char>(c);
        h *= 16777619u;
    }
    return h ? h : 1;
}

// A label's visible part: "Save##toolbar" shows "Save" (the rest only makes the ID unique); "Save###id" hashes
// only "id", so the visible text can change without changing the ID.
constexpr std::string_view VisibleLabel(std::string_view label) {
    const auto k = label.find("##");
    return k == std::string_view::npos ? label : label.substr(0, k);
}

enum ItemFlag : std::uint32_t {
    kFocusable = 1u << 0,
    kWantsUp = 1u << 1,          // the Up arrow goes to the item, not to focus navigation
    kWantsLeft = 1u << 2,        // Left likewise
    kWantsDown = 1u << 7,
    kWantsRight = 1u << 8,
    kWantsText = 1u << 3,        // a text field: Space and Backspace are typing, not activate / back
    kWantsPage = 1u << 4,        // Page Up / Down, Home / End
    kDisabled = 1u << 5,         // skipped by navigation, never active
    kDefaultFocus = 1u << 6,     // takes focus when focus enters its popup
    kWantsUpDown = kWantsUp | kWantsDown,
    kWantsLeftRight = kWantsLeft | kWantsRight,
    kWantsArrows = kWantsUpDown | kWantsLeftRight,
};

// What happened to an item this frame.
struct ItemState {
    bool focused = false;        // it has focus (keyboard / pad, or clicked)
    bool focusVisible = false;   // focused and focus came from the keyboard / pad: draw the ring
    bool hovered = false;        // the pointer is over it
    bool held = false;           // the pointer is down on it, or it was activated in the last 120 ms
    bool activated = false;      // Enter / Space / Cross while focused, or a click released on it
    bool Highlight() const { return focused || hovered; }
};

// Records draw calls for a deferred layer and replays them later. Measures and loads through the real backend.
class RecordingBackend final : public Backend {
public:
    explicit RecordingBackend(Backend& real) : real_(&real) {}
    void Rect(float x, float y, float w, float h, Color c) override { cmds_.push_back({0, x, y, w, h, c, 0, 0, 0, {}}); }
    void Text(const char* s, float x, float y, float scale, int font, Color c, int align) override {
        cmds_.push_back({1, x, y, scale, 0, c, static_cast<std::uint32_t>(font), align, 0, s});
    }
    void Image(std::uint32_t id, float x, float y, float w, float h, Color c) override {
        cmds_.push_back({2, x, y, w, h, c, id, 0, 0, {}});
    }
    float TextWidth(std::string_view s, float scale, int font) override { return real_->TextWidth(s, scale, font); }
    bool TextureLoad(const char* p, std::uint32_t* id) override { return real_->TextureLoad(p, id); }
    void Replay(Backend& to) const {
        for (const Cmd& c : cmds_) {
            if (c.kind == 0) to.Rect(c.x, c.y, c.w, c.h, c.color);
            else if (c.kind == 1) to.Text(c.text.c_str(), c.x, c.y, c.w, static_cast<int>(c.id), c.color, c.align);
            else to.Image(c.id, c.x, c.y, c.w, c.h, c.color);
        }
    }
    std::size_t Size() const { return cmds_.size(); }

private:
    struct Cmd {
        int kind;
        float x, y, w, h;
        Color color;
        std::uint32_t id;
        int align;
        int pad;
        std::string text;
    };
    Backend* real_;
    std::vector<Cmd> cmds_;
};

class Ctx {
public:
    explicit Ctx(Ui& u) : ui(u) {}
    Ctx(const Ctx&) = delete;
    Ctx& operator=(const Ctx&) = delete;

    Ui& ui;
    Input in;   // this frame's input; navigation keys that moved focus are already cleared

    // ---- frame ------------------------------------------------------------------------------------------------
    void Begin(const Input& input) {
        in = input;
        dt_ = prevTime_ > 0 ? static_cast<float>(std::clamp(in.timeMs - prevTime_, 0.0, 100.0)) : 16.0f;
        prevTime_ = in.timeMs;
        prev_.swap(items_);
        items_.clear();
        prevOverlays_.swap(overlays_);
        overlays_.clear();
        idStack_.clear();
        scopeStack_.clear();
        dismissed_ = 0;
        if (in.hasMouse && (in.mousePressed || in.wheel != 0 || in.mouse.x != lastMouse_.x || in.mouse.y != lastMouse_.y))
            mouseActive_ = true;
        lastMouse_ = in.mouse;

        // The popup that captures input: the topmost capturing overlay of the last frame.
        capture_ = 0;
        int bestZ = -1 << 30;
        for (const OverlayInfo& o : prevOverlays_)
            if (o.capture && o.z >= bestZ) capture_ = o.scope, bestZ = o.z;

        // A popup that closed gives focus back to whatever had it before it opened.
        for (auto it = returns_.begin(); it != returns_.end();) {
            const bool alive = std::any_of(prevOverlays_.begin(), prevOverlays_.end(),
                                           [&](const OverlayInfo& o) { return o.scope == it->scope; });
            if (alive) { ++it; continue; }
            if (InScope(focus_, it->scope)) focus_ = it->focus;
            it = returns_.erase(it);
        }

        const PrevItem* f = FindPrev(focus_);
        const std::uint32_t ff = f ? f->flags : 0;
        // Focus entering a capturing popup.
        if (capture_ && (!f || f->scope != capture_)) {
            returns_.push_back({capture_, focus_});
            const PrevItem* first = nullptr;
            for (const PrevItem& p : prev_)
                if (p.scope == capture_ && Navigable(p)) {
                    if (!first) first = &p;
                    if (p.flags & kDefaultFocus) { first = &p; break; }
                }
            focus_ = first ? first->id : 0;
            focusVisible_ = true;
        }

        // In a text field Space and Backspace are typing; elsewhere they activate and go back.
        if (!(ff & kWantsText)) {
            if (in.space) in.accept = true;
            if (in.backspace) in.back = true, in.backspace = false;
        }
        // Back closes the capturing popup (its component asks Dismissed()).
        if (in.back && capture_) {
            dismissed_ = capture_;
            in.back = false;
        }

        // Navigation.
        if (in.tab || in.shiftTab) {
            MoveInOrder(in.shiftTab ? -1 : +1);
            in.tab = in.shiftTab = false;
        }
        struct Dir { bool* key; float dx, dy; std::uint32_t wants; };
        Dir dirs[] = {{&in.up, 0, -1, kWantsUp}, {&in.down, 0, 1, kWantsDown},
                      {&in.left, -1, 0, kWantsLeft}, {&in.right, 1, 0, kWantsRight}};
        for (Dir& d : dirs) {
            if (!*d.key) continue;
            if (f && (ff & d.wants)) continue;   // the focused item takes it
            if (MoveSpatial(d.dx, d.dy)) *d.key = false;
        }
        if (in.accept && focus_) activatedAt_ = in.timeMs, activatedId_ = focus_;
        if (in.hasMouse && in.mouseReleased) active_ = 0;
    }

    // Draws the deferred layers on top (lowest z first) and ends the frame.
    void End() {
        std::stable_sort(layers_.begin(), layers_.end(),
                         [](const std::unique_ptr<Layer>& a, const std::unique_ptr<Layer>& b) { return a->z < b->z; });
        for (const auto& l : layers_) l->rec.Replay(ui.backend());
        layers_.clear();
        if (in.hasMouse && in.mousePressed && !hotThisFrame_ && !capture_) focus_ = 0;   // a click on nothing
        hotThisFrame_ = false;
    }

    // ---- IDs --------------------------------------------------------------------------------------------------
    Id GetID(std::string_view label) const {
        const auto k = label.find("###");
        return HashId(k == std::string_view::npos ? label : label.substr(k + 3), Seed());
    }
    Id GetID(int n) const {
        const auto u = static_cast<std::uint32_t>(n);
        const char b[4] = {static_cast<char>(u), static_cast<char>(u >> 8), static_cast<char>(u >> 16),
                           static_cast<char>(u >> 24)};
        return HashId(std::string_view(b, 4), Seed() ^ 0x9E3779B9u);
    }
    void PushID(std::string_view s) { idStack_.push_back(GetID(s)); }
    void PushID(int n) { idStack_.push_back(GetID(n)); }
    void PushID(Id id, bool raw) { idStack_.push_back(raw ? id : GetID(static_cast<int>(id))); }
    void PopID() {
        if (!idStack_.empty()) idStack_.pop_back();
    }

    // ---- items ------------------------------------------------------------------------------------------------
    // Registers an interactive item for this frame and returns its state. `r` is where it is (for the pointer and
    // for spatial navigation). Call once per item per frame, in the order Tab should visit them.
    ItemState Item(Id id, Rect r, std::uint32_t flags = kFocusable) {
        items_.push_back({id, r, flags, CurrentScope()});
        ItemState s;
        const bool disabled = (flags & kDisabled) != 0;
        const bool reachable = !disabled && (!capture_ || CurrentScope() == capture_);
        if (!reachable) {
            if (focus_ == id && disabled) focus_ = 0;
            return s;
        }
        if (in.hasMouse && mouseActive_ && r.Contains(in.mouse) && !Occluded(in.mouse)) {
            s.hovered = true;
            hotThisFrame_ = true;
            if (in.mousePressed) {
                active_ = id;
                if (flags & kFocusable) focus_ = id, focusVisible_ = false;
            }
            if (in.mouseReleased && active_ == 0 && pressedOn_ == id) s.activated = true;
        }
        if (in.hasMouse && in.mousePressed && s.hovered) pressedOn_ = id;
        s.focused = focus_ == id;
        s.focusVisible = s.focused && focusVisible_;
        if (s.focused && in.accept && (flags & kFocusable)) {
            s.activated = true;
            in.accept = false;   // one item per press
        }
        s.held = (active_ == id && in.mouseDown) || (activatedId_ == id && in.timeMs - activatedAt_ < 120);
        return s;
    }
    ItemState Item(std::string_view label, Rect r, std::uint32_t flags = kFocusable) {
        return Item(GetID(label), r, flags);
    }

    Id Focus() const { return focus_; }
    bool IsFocused(Id id) const { return focus_ == id; }
    void SetFocus(Id id, bool visible = true) { focus_ = id, focusVisible_ = visible; }
    bool FocusVisible() const { return focusVisible_; }
    // The item the pointer is down on (dragging a slider), 0 if none.
    Id Active() const { return active_; }
    bool PointerHeld(Id id) const { return in.hasMouse && in.mouseDown && active_ == id; }

    // ---- popups and layers -----------------------------------------------------------------------------------
    // Everything drawn between BeginOverlay and EndOverlay is deferred and drawn by End() above the base layer,
    // higher z on top. Items registered inside belong to `scope`. A capturing overlay (menus, dialogs, open selects)
    // takes focus and the keys while it is open; Esc / Circle then sets Dismissed(scope). `bounds` blocks the
    // pointer from what is under it (the whole screen for a modal).
    void BeginOverlay(Id scope, int z, bool capture, Rect bounds = {}) {
        auto layer = std::make_unique<Layer>(ui.backend());
        layer->z = z;
        layer->saved = ui.SwapBackend(&layer->rec);
        layerStack_.push_back(layer.get());
        layers_.push_back(std::move(layer));
        scopeStack_.push_back(scope);
        overlays_.push_back({scope, z, capture, bounds});
    }
    void EndOverlay() {
        if (layerStack_.empty()) return;
        ui.SwapBackend(layerStack_.back()->saved);
        layerStack_.pop_back();
        if (!scopeStack_.empty()) scopeStack_.pop_back();
    }
    // Esc / Circle was pressed while `scope` was the capturing popup: close it.
    bool Dismissed(Id scope) const { return dismissed_ == scope && scope != 0; }
    // The popup that has the keys this frame (0: none).
    Id Capture() const { return capture_; }
    bool IsOpenScope(Id scope) const {
        return std::any_of(prevOverlays_.begin(), prevOverlays_.end(), [&](const OverlayInfo& o) { return o.scope == scope; });
    }
    // A pointer press this frame outside `r` (to close a popover on a click elsewhere).
    bool ClickedOutside(Rect r) const { return in.hasMouse && in.mousePressed && !r.Contains(in.mouse); }

    // ---- time and per-ID values ------------------------------------------------------------------------------
    double Now() const { return in.timeMs; }
    float Dt() const { return dt_; }
    // A value kept per ID that eases toward target over `ms` (open / close fractions, hover fades).
    float Animate(Id id, float target, float ms = 150) {
        auto it = anims_.find(id);
        if (it == anims_.end()) it = anims_.emplace(id, target).first;
        float& v = it->second;
        if (ms <= 0) return v = target;
        const float step = dt_ / ms;
        v = v < target ? std::min(target, v + step) : std::max(target, v - step);
        return v;
    }
    // How long `id` has been focused or hovered (ms; 0 when it is not). For tooltip and hover-card delays.
    float HoverTime(Id id, bool on) {
        auto& t = hoverStart_[id];
        if (!on) return static_cast<float>(t = 0);
        if (t == 0) t = in.timeMs > 0 ? in.timeMs : 1e-3;
        return static_cast<float>(in.timeMs - t);
    }

private:
    struct PrevItem {
        Id id;
        Rect r;
        std::uint32_t flags;
        Id scope;
    };
    struct OverlayInfo {
        Id scope;
        int z;
        bool capture;
        Rect bounds;
    };
    struct Layer {
        explicit Layer(Backend& real) : rec(real) {}
        RecordingBackend rec;
        int z = 0;
        Backend* saved = nullptr;
    };
    struct Return {
        Id scope, focus;
    };

    Id Seed() const { return idStack_.empty() ? 2166136261u : idStack_.back(); }
    Id CurrentScope() const { return scopeStack_.empty() ? 0 : scopeStack_.back(); }
    static bool Navigable(const PrevItem& p) { return (p.flags & kFocusable) && !(p.flags & kDisabled); }
    const PrevItem* FindPrev(Id id) const {
        if (!id) return nullptr;
        for (const PrevItem& p : prev_)
            if (p.id == id) return &p;
        return nullptr;
    }
    bool InScope(Id item, Id scope) const {
        const PrevItem* p = FindPrev(item);
        return !p || p->scope == scope;
    }
    // Items focus can move between now: those of the capturing popup, else all.
    bool Candidate(const PrevItem& p) const { return Navigable(p) && (!capture_ || p.scope == capture_); }

    void MoveInOrder(int dir) {
        std::vector<const PrevItem*> c;
        for (const PrevItem& p : prev_)
            if (Candidate(p)) c.push_back(&p);
        if (c.empty()) return;
        int at = -1;
        for (int i = 0; i < static_cast<int>(c.size()); ++i)
            if (c[static_cast<std::size_t>(i)]->id == focus_) at = i;
        const int n = static_cast<int>(c.size());
        const int next = at < 0 ? (dir > 0 ? 0 : n - 1) : ((at + dir) % n + n) % n;
        focus_ = c[static_cast<std::size_t>(next)]->id;
        focusVisible_ = true;
    }
    // The nearest candidate in direction (dx, dy) from the focused item; with nothing focused, the first item.
    bool MoveSpatial(float dx, float dy) {
        const PrevItem* f = FindPrev(focus_);
        if (!f || !Candidate(*f)) {
            for (const PrevItem& p : prev_)
                if (Candidate(p)) {
                    focus_ = p.id;
                    focusVisible_ = true;
                    return true;
                }
            return false;
        }
        const float fx = f->r.CenterX(), fy = f->r.CenterY();
        const PrevItem* best = nullptr;
        float bestScore = 1e30f;
        for (const PrevItem& p : prev_) {
            if (&p == f || !Candidate(p)) continue;
            // Along the direction: from the focused item's far edge to the candidate's near edge.
            float along, across;
            if (dx != 0) {
                along = dx > 0 ? p.r.x - (f->r.Right() - 1) : f->r.x + 1 - p.r.Right();
                across = std::max(0.0f, std::max(p.r.y - f->r.Bottom(), f->r.y - p.r.Bottom()));
                if (across == 0) across = std::fabs(p.r.CenterY() - fy) * 0.1f;
            } else {
                along = dy > 0 ? p.r.y - (f->r.Bottom() - 1) : f->r.y + 1 - p.r.Bottom();
                across = std::max(0.0f, std::max(p.r.x - f->r.Right(), f->r.x - p.r.Right()));
                if (across == 0) across = std::fabs(p.r.CenterX() - fx) * 0.1f;
            }
            if (along < 0) continue;
            const float score = along + 2 * across;
            if (score < bestScore) bestScore = score, best = &p;
        }
        if (!best) return false;
        focus_ = best->id;
        focusVisible_ = true;
        return true;
    }
    bool Occluded(Vec2 m) const {
        // Covered by an overlay of the last frame above the current scope.
        const Id scope = CurrentScope();
        int myZ = -1 << 30;
        for (const OverlayInfo& o : prevOverlays_)
            if (o.scope == scope) myZ = o.z;
        for (const OverlayInfo& o : prevOverlays_)
            if (o.scope != scope && o.z > myZ && o.bounds.w > 0 && o.bounds.Contains(m)) return true;
        return false;
    }

    std::vector<PrevItem> items_, prev_;
    std::vector<OverlayInfo> overlays_, prevOverlays_;
    std::vector<std::unique_ptr<Layer>> layers_;
    std::vector<Layer*> layerStack_;
    std::vector<Id> idStack_, scopeStack_;
    std::vector<Return> returns_;
    std::unordered_map<Id, float> anims_;
    std::unordered_map<Id, double> hoverStart_;
    Id focus_ = 0, active_ = 0, pressedOn_ = 0, capture_ = 0, dismissed_ = 0, activatedId_ = 0;
    bool focusVisible_ = true, mouseActive_ = false, hotThisFrame_ = false;
    double prevTime_ = 0, activatedAt_ = -1e9;
    float dt_ = 16;
    Vec2 lastMouse_{-1, -1};
};

// ---- the focus ring ------------------------------------------------------------------------------------------------
// focus-visible:border-ring focus-visible:ring-[3px] focus-visible:ring-ring/50: a 1 px ring-colour border on the
// item's edge and a 3 px half-transparent halo outside it.
inline void FocusRing(Ui& ui, Rect r, float radius) {
    const Color halo = Alpha(ui.theme.ring, 0.5f);
    for (int k = 1; k <= 3; ++k) {
        const float f = static_cast<float>(k);
        ui.RoundedBorder(r.Inset(-f, -f, -f, -f), radius + f, halo);
    }
    ui.RoundedBorder(r, radius, ui.theme.ring);
}

// ---- text editing ----------------------------------------------------------------------------------------------------
// A text field's state, owned by the caller. caret and anchor are UTF-8 byte offsets; the selection is between them.
struct TextState {
    std::string text;
    std::size_t caret = 0, anchor = 0;
    float scroll = 0;            // px the single-line view is scrolled by
    float preferredX = -1;       // Textarea: the x the caret keeps moving up / down
    bool HasSelection() const { return caret != anchor; }
    std::size_t SelStart() const { return std::min(caret, anchor); }
    std::size_t SelEnd() const { return std::max(caret, anchor); }
    void Set(std::string_view s) { text = s, caret = anchor = text.size(); }
};

namespace textedit {
inline bool IsCont(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }
inline std::size_t Prev(const std::string& s, std::size_t i) {
    if (i == 0) return 0;
    --i;
    while (i > 0 && IsCont(s[i])) --i;
    return i;
}
inline std::size_t Next(const std::string& s, std::size_t i) {
    if (i >= s.size()) return s.size();
    ++i;
    while (i < s.size() && IsCont(s[i])) ++i;
    return i;
}
inline bool IsWord(char c) { return c != ' ' && c != '\n' && c != '\t'; }
inline std::size_t PrevWord(const std::string& s, std::size_t i) {
    while (i > 0 && !IsWord(s[i - 1])) i = Prev(s, i);
    while (i > 0 && IsWord(s[i - 1])) i = Prev(s, i);
    return i;
}
inline std::size_t NextWord(const std::string& s, std::size_t i) {
    while (i < s.size() && IsWord(s[i])) i = Next(s, i);
    while (i < s.size() && !IsWord(s[i])) i = Next(s, i);
    return i;
}
inline std::size_t CodePoints(std::string_view s) {
    std::size_t n = 0;
    for (char c : s) n += IsCont(c) ? 0 : 1;
    return n;
}
}  // namespace textedit

struct EditOptions {
    bool multiline = false;
    std::size_t maxChars = 0;        // 0: no limit (code points)
    bool digitsOnly = false;         // Input OTP
};

// Applies this frame's keys to `st` (the field has focus). Returns true when the text changed. Left / Right move the
// caret (Ctrl: by word; Shift: extend the selection); Home / End; Backspace / Delete; Ctrl+A; typed text replaces the
// selection. In a multiline field Enter types a newline (Up / Down are handled by the Textarea, which knows the
// layout).
inline bool ApplyEdit(TextState& st, Input& in, const EditOptions& o = {}) {
    using namespace textedit;
    std::string& s = st.text;
    st.caret = std::min(st.caret, s.size());
    st.anchor = std::min(st.anchor, s.size());
    bool changed = false;
    auto eraseSel = [&] {
        if (!st.HasSelection()) return false;
        s.erase(st.SelStart(), st.SelEnd() - st.SelStart());
        st.caret = st.anchor = st.SelStart();
        return true;
    };
    auto move = [&](std::size_t to) {
        st.caret = to;
        if (!in.shift) st.anchor = to;
        st.preferredX = -1;
    };
    if (in.selectAll) st.anchor = 0, st.caret = s.size(), in.selectAll = false;
    if (in.left) {
        if (st.HasSelection() && !in.shift) move(st.SelStart());
        else move(in.ctrl ? PrevWord(s, st.caret) : Prev(s, st.caret));
        in.left = false;
    }
    if (in.right) {
        if (st.HasSelection() && !in.shift) move(st.SelEnd());
        else move(in.ctrl ? NextWord(s, st.caret) : Next(s, st.caret));
        in.right = false;
    }
    if (in.home) {
        std::size_t to = 0;
        if (o.multiline && !in.ctrl)
            for (std::size_t i = st.caret; i > 0; --i)
                if (s[i - 1] == '\n') { to = i; break; }
        move(to);
        in.home = false;
    }
    if (in.end) {
        std::size_t to = s.size();
        if (o.multiline && !in.ctrl) {
            const auto nl = s.find('\n', st.caret);
            to = nl == std::string::npos ? s.size() : nl;
        }
        move(to);
        in.end = false;
    }
    if (in.backspace) {
        if (!eraseSel() && st.caret > 0) {
            const std::size_t from = in.ctrl ? PrevWord(s, st.caret) : Prev(s, st.caret);
            s.erase(from, st.caret - from);
            st.caret = st.anchor = from;
        }
        changed = true;
        in.backspace = false;
    }
    if (in.del) {
        if (!eraseSel() && st.caret < s.size()) {
            const std::size_t to = in.ctrl ? NextWord(s, st.caret) : Next(s, st.caret);
            s.erase(st.caret, to - st.caret);
        }
        changed = true;
        in.del = false;
    }
    std::string typed;
    for (char c : in.text) {
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7F) continue;
        if (o.digitsOnly && (c < '0' || c > '9')) continue;
        typed += c;
    }
    if (o.multiline && in.accept) typed += '\n', in.accept = false;
    if (!typed.empty()) {
        changed = eraseSel() || changed;
        if (o.maxChars) {
            const std::size_t have = CodePoints(s), room = have >= o.maxChars ? 0 : o.maxChars - have;
            std::size_t cut = 0, n = 0;
            while (cut < typed.size() && n < room) cut = Next(typed, cut), ++n;
            typed.resize(cut);
        }
        s.insert(st.caret, typed);
        st.caret += typed.size();
        st.anchor = st.caret;
        st.preferredX = -1;
        changed = changed || !typed.empty();
        in.text.clear();
    }
    return changed;
}

}  // namespace shadcn_vi
