// shadcn-vi's preview backend: draws into a 32-bit bitmap with GDI+ (Windows) and saves it as a PNG, so layouts can
// be looked at without the game. It mirrors the engine's contract: text is sized by its full line (ascent + descent)
// with the line's top at y, in Segoe UI / Segoe UI Bold / Bahnschrift; images are tinted by multiplying; widths
// for layout come from the SDK's advance table (shvi/ui.hpp), as in game.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>

#include <algorithm>
namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <shvi/ui.hpp>

#include "core.hpp"

#pragma comment(lib, "gdiplus.lib")

namespace shadcn_vi {

class GdiplusBackend final : public Backend {
public:
    GdiplusBackend(int width, int height)
        : w_(width), h_(height), bmp_(width, height, PixelFormat32bppPARGB), g_(&bmp_) {
        g_.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g_.SetSmoothingMode(Gdiplus::SmoothingModeNone);
        g_.SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        g_.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
        g_.SetCompositingQuality(Gdiplus::CompositingQualityHighSpeed);
        style_.aspect = static_cast<float>(width) / static_cast<float>(height);
    }

    Gdiplus::Bitmap& bitmap() { return bmp_; }
    Gdiplus::Graphics& graphics() { return g_; }

    void Rect(float x, float y, float w, float h, Color c) override {
        Gdiplus::SolidBrush b(Argb(c));
        g_.FillRectangle(&b, x * w_, y * h_, w * w_, h * h_);
    }

    void Text(const char* utf8, float x, float y, float scale, int font, Color c, int align) override {
        const int face = font >= 0 && font <= 2 ? font : 0;
        const float em = scale * kEngineTextHeight * static_cast<float>(h_) / kFontLine[face];
        Gdiplus::Font& f = Font(face, em);
        Gdiplus::StringFormat fmt(Gdiplus::StringFormat::GenericTypographic());
        fmt.SetFormatFlags(fmt.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces |
                           Gdiplus::StringFormatFlagsNoWrap);
        fmt.SetAlignment(align == 1 ? Gdiplus::StringAlignmentCenter
                         : align == 2 ? Gdiplus::StringAlignmentFar : Gdiplus::StringAlignmentNear);
        const std::wstring s = Wide(utf8);
        Gdiplus::SolidBrush b(Argb(c));
        // GenericTypographic puts the cell's top (the ascent line) at y, like the engine's line top.
        g_.DrawString(s.c_str(), static_cast<INT>(s.size()), &f, Gdiplus::PointF(x * w_, y * h_), &fmt, &b);
    }

    void Image(std::uint32_t id, float x, float y, float w, float h, Color c) override {
        if (id == 0 || id > images_.size()) return;
        Gdiplus::Bitmap& img = *images_[id - 1];
        const float k[4] = {((c >> 24) & 0xFF) / 255.0f, ((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f,
                            (c & 0xFF) / 255.0f};
        Gdiplus::ColorMatrix m = {{{k[0], 0, 0, 0, 0}, {0, k[1], 0, 0, 0}, {0, 0, k[2], 0, 0}, {0, 0, 0, k[3], 0},
                                   {0, 0, 0, 0, 1}}};
        Gdiplus::ImageAttributes at;
        at.SetColorMatrix(&m);
        at.SetWrapMode(Gdiplus::WrapModeTileFlipXY);   // no fade at the texture's edges (a GPU clamps)
        const Gdiplus::RectF dst(x * w_, y * h_, w * w_, h * h_);
        g_.DrawImage(&img, dst, 0, 0, static_cast<Gdiplus::REAL>(img.GetWidth()),
                     static_cast<Gdiplus::REAL>(img.GetHeight()), Gdiplus::UnitPixel, &at);
    }

    float TextWidth(std::string_view s, float scale, int font) override {
        return shvi::ui::TextWidth(std::string(s), scale, font, style_);
    }

    bool TextureLoad(const char* path, std::uint32_t* id) override {
        auto img = std::make_unique<Gdiplus::Bitmap>(Wide(path).c_str());
        if (img->GetLastStatus() != Gdiplus::Ok) return false;
        // Copy into a PARGB bitmap so the file is not held open and drawing is fast.
        auto copy = std::make_unique<Gdiplus::Bitmap>(img->GetWidth(), img->GetHeight(), PixelFormat32bppPARGB);
        {
            Gdiplus::Graphics g(copy.get());
            g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
            g.DrawImage(img.get(), 0, 0, img->GetWidth(), img->GetHeight());
        }
        images_.push_back(std::move(copy));
        *id = static_cast<std::uint32_t>(images_.size());
        return true;
    }

    // Real width of the text as GDI+ lays it out, in screen widths (to check the SDK's table against).
    float MeasuredWidth(const char* utf8, float scale, int font) {
        const int face = font >= 0 && font <= 2 ? font : 0;
        const float em = scale * kEngineTextHeight * static_cast<float>(h_) / kFontLine[face];
        Gdiplus::StringFormat fmt(Gdiplus::StringFormat::GenericTypographic());
        fmt.SetFormatFlags(fmt.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces);
        const std::wstring s = Wide(utf8);
        Gdiplus::RectF box;
        g_.MeasureString(s.c_str(), static_cast<INT>(s.size()), &Font(face, em), Gdiplus::PointF(0, 0), &fmt, &box);
        return box.Width / static_cast<float>(w_);
    }

    // The whole image, or (crop.w > 0) the part of it in crop (px).
    bool SavePng(const std::wstring& path, shadcn_vi::Rect crop = {}) {
        CLSID png{};
        UINT n = 0, size = 0;
        Gdiplus::GetImageEncodersSize(&n, &size);
        std::vector<BYTE> buf(size);
        auto* enc = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
        Gdiplus::GetImageEncoders(n, size, enc);
        for (UINT i = 0; i < n; ++i)
            if (std::wstring(enc[i].MimeType) == L"image/png") png = enc[i].Clsid;
        if (crop.w <= 0) return bmp_.Save(path.c_str(), &png, nullptr) == Gdiplus::Ok;
        std::unique_ptr<Gdiplus::Bitmap> part(bmp_.Clone(static_cast<INT>(crop.x), static_cast<INT>(crop.y),
                                                         static_cast<INT>(crop.w), static_cast<INT>(crop.h),
                                                         PixelFormat32bppARGB));
        return part && part->Save(path.c_str(), &png, nullptr) == Gdiplus::Ok;
    }

    static std::wstring Wide(const char* s) {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
        std::wstring w(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
        if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
        return w;
    }

private:
    static Gdiplus::Color Argb(Color c) {
        return Gdiplus::Color(static_cast<BYTE>(c & 0xFF), static_cast<BYTE>(c >> 24), static_cast<BYTE>(c >> 16),
                              static_cast<BYTE>(c >> 8));
    }
    Gdiplus::Font& Font(int face, float em) {
        const auto key = std::make_pair(face, static_cast<int>(em * 100 + 0.5f));
        auto it = fonts_.find(key);
        if (it != fonts_.end()) return *it->second;
        const wchar_t* family = face == 2 ? L"Bahnschrift" : L"Segoe UI";
        const INT style = face == 1 ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular;
        auto f = std::make_unique<Gdiplus::Font>(family, em, style, Gdiplus::UnitPixel);
        return *fonts_.emplace(key, std::move(f)).first->second;
    }

    int w_, h_;
    Gdiplus::Bitmap bmp_;
    Gdiplus::Graphics g_;
    shvi::ui::Style style_;
    std::vector<std::unique_ptr<Gdiplus::Bitmap>> images_;
    std::map<std::pair<int, int>, std::unique_ptr<Gdiplus::Font>> fonts_;
};

// GDI+ must be started before a GdiplusBackend is made and stopped after.
class GdiplusSession {
public:
    GdiplusSession() { Gdiplus::GdiplusStartup(&token_, &input_, nullptr); }
    ~GdiplusSession() { Gdiplus::GdiplusShutdown(token_); }

private:
    Gdiplus::GdiplusStartupInput input_;
    ULONG_PTR token_ = 0;
};

}  // namespace shadcn_vi
