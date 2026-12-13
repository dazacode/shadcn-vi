// shadcn-vi animation helpers: easing curves and small state holders driven by a frame time in milliseconds.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>

namespace shadcn_vi::anim {

constexpr float Clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
constexpr float Linear(float t) { return Clamp01(t); }
constexpr float EaseOutCubic(float t) { t = 1 - Clamp01(t); return 1 - t * t * t; }
constexpr float EaseInCubic(float t) { t = Clamp01(t); return t * t * t; }
constexpr float EaseInOutCubic(float t) {
    t = Clamp01(t);
    return t < 0.5f ? 4 * t * t * t : 1 - (-2 * t + 2) * (-2 * t + 2) * (-2 * t + 2) / 2;
}
constexpr float Smoothstep(float t) { t = Clamp01(t); return t * t * (3 - 2 * t); }
constexpr float Lerp(float a, float b, float t) { return a + (b - a) * t; }

// Moves `cur` toward `target` in a straight line that takes `durationMs` end to end.
inline float Approach(float cur, float target, float dtMs, float durationMs) {
    const float step = durationMs <= 0 ? 1.0f : dtMs / durationMs;
    return cur < target ? std::min(target, cur + step) : std::max(target, cur - step);
}

// Shown / hidden with an enter and an exit transition (tailwindcss-animate's fade-in + slide-in-from-top).
struct Presence {
    float t = 0;          // 0 hidden .. 1 shown (linear time)
    bool shown = false;

    void Update(bool show, float dtMs, float enterMs = 200, float exitMs = 150) {
        shown = show;
        t = Approach(t, show ? 1.0f : 0.0f, dtMs, show ? enterMs : exitMs);
    }
    bool Visible() const { return t > 0; }
    // Eased progress: ease-out on the way in, ease-in on the way out (so both start fast and land softly).
    float Eased() const { return shown ? EaseOutCubic(t) : 1 - EaseInCubic(1 - t); }
    float Opacity() const { return Eased(); }
    // A slide of `px` that is 0 when fully shown.
    float Slide(float px) const { return (1 - Eased()) * px; }
};

// Follows a moving value smoothly (exponential, `timeMs` to cover ~63% of a jump).
struct Tween {
    float value = 0;
    bool started = false;
    float Update(float target, float dtMs, float timeMs = 90) {
        if (!started) { started = true; value = target; return value; }
        const float k = timeMs <= 0 ? 1.0f : 1.0f - std::exp(-dtMs / timeMs);
        value += (target - value) * k;
        return value;
    }
};

// Milliseconds since the previous Tick (16 on the first, clamped to 0..100 so a hitch does not jump animations).
class FrameClock {
public:
    float Tick() {
        const auto now = std::chrono::steady_clock::now();
        float dt = last_ == std::chrono::steady_clock::time_point{}
                       ? 16.0f
                       : std::chrono::duration<float, std::milli>(now - last_).count();
        last_ = now;
        return std::clamp(dt, 0.0f, 100.0f);
    }

private:
    std::chrono::steady_clock::time_point last_{};
};

}  // namespace shadcn_vi::anim
