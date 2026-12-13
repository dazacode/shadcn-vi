// shadcn-vi layout helpers: flex-like rows and columns with a gap, and alignment of a box in another.
#pragma once
#include <initializer_list>

#include "core.hpp"

namespace shadcn_vi {

enum class VAlign { Top, Center, Bottom };

// A w x h box placed in `outer` (items-* / justify-*).
constexpr Rect AlignIn(Rect outer, float w, float h, Align ax = Align::Center, VAlign ay = VAlign::Center) {
    const float x = ax == Align::Left ? outer.x : ax == Align::Center ? outer.x + (outer.w - w) / 2 : outer.Right() - w;
    const float y = ay == VAlign::Top ? outer.y : ay == VAlign::Center ? outer.y + (outer.h - h) / 2 : outer.Bottom() - h;
    return {x, y, w, h};
}
constexpr Rect CenterIn(Rect outer, float w, float h) { return AlignIn(outer, w, h); }

// Total length of items with a gap between them.
inline float StackLength(std::initializer_list<float> sizes, float gap) {
    float sum = 0;
    int n = 0;
    for (float s : sizes) sum += s, ++n;
    return n ? sum + gap * static_cast<float>(n - 1) : 0;
}

// flex-row: items left to right from x with `gap`, each h tall (items vertically centred by AlignIn if smaller).
struct Row {
    float x = 0, y = 0, h = 0, gap = 0;
    float cursor = 0;
    Row(float x_, float y_, float h_, float gap_) : x(x_), y(y_), h(h_), gap(gap_), cursor(x_) {}
    // A row of total width `width` placed in `outer` by `align` (justify-start / center / end).
    static Row In(Rect outer, float width, float gap, Align align = Align::Center) {
        const Rect r = AlignIn(outer, width, outer.h, align, VAlign::Top);
        return Row(r.x, r.y, outer.h, gap);
    }
    Rect Next(float w) {
        Rect r{cursor, y, w, h};
        cursor += w + gap;
        return r;
    }
    Rect Next(float w, float itemH) { return AlignIn(Next(w), w, itemH, Align::Left, VAlign::Center); }
    float Used() const { return cursor > x ? cursor - gap - x : 0; }
};

// flex-col: items top to bottom from y with `gap`.
struct Column {
    float x = 0, y = 0, w = 0, gap = 0;
    float cursor = 0;
    Column(float x_, float y_, float w_, float gap_) : x(x_), y(y_), w(w_), gap(gap_), cursor(y_) {}
    Rect Next(float h) {
        Rect r{x, cursor, w, h};
        cursor += h + gap;
        return r;
    }
    float Used() const { return cursor > y ? cursor - gap - y : 0; }
};

}  // namespace shadcn_vi
