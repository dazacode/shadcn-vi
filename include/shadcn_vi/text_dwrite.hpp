// shadcn-vi's text fallback for Windows: strings the engine's fonts cannot draw (see NeedsFallback) are laid out with
// DirectWrite (with the system's font fallback: Japanese, Korean, Chinese, Cyrillic, Greek, Thai, Arabic, ...), drawn
// white by Direct2D into a WIC bitmap at 2x, and saved as PNG for texture_load. All of that runs on one worker thread;
// Get only queues. Records are kept by a hash of (text, face, size), so a string is rendered and loaded once.
//
//   sv::DWriteText text;
//   text.SetCacheDir(cacheDir / "text");
//   ui.SetTextFallback(&text);
//   ...
//   ui.Shutdown();   // at unload: joins the worker
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include "core.hpp"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace shadcn_vi {

class DWriteText final : public TextFallback {
public:
    DWriteText() = default;
    ~DWriteText() override { Shutdown(); }
    DWriteText(const DWriteText&) = delete;
    DWriteText& operator=(const DWriteText&) = delete;

    // Where the PNGs go (created if missing). Call before the first Get.
    void SetCacheDir(const std::filesystem::path& dir) {
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        std::lock_guard<std::mutex> l(m_);
        dir_ = dir;
    }

    int maxRecords = 1024;   // strings it will take in a session

    const FallbackText* Get(std::string_view s, int font, float emPx) override {
        const std::uint64_t key = Key(s, font, emPx);
        std::lock_guard<std::mutex> l(m_);
        if (auto it = recs_.find(key); it != recs_.end()) return it->second.get();
        if (stop_ || dir_.empty() || static_cast<int>(recs_.size()) >= maxRecords) return nullptr;
        auto r = std::make_unique<Rec>();
        r->text.assign(s);
        r->font = font;
        r->em = emPx;
        char name[32];
        std::snprintf(name, sizeof(name), "t_%016llx.png", static_cast<unsigned long long>(key));
        const auto u8 = (dir_ / name).u8string();
        r->path.assign(reinterpret_cast<const char*>(u8.c_str()), u8.size());
        Rec* raw = r.get();
        recs_.emplace(key, std::move(r));
        queue_.push_back(raw);
        if (!worker_.joinable()) worker_ = std::thread([this] { Run(); });
        cv_.notify_one();
        return raw;
    }

    // Waits until every queued string is done (previews and tests).
    void Flush() {
        std::unique_lock<std::mutex> l(m_);
        idle_.wait(l, [this] { return (queue_.empty() && !busy_) || stop_; });
    }

    void Shutdown() override {
        {
            std::lock_guard<std::mutex> l(m_);
            stop_ = true;
        }
        cv_.notify_all();
        idle_.notify_all();
        if (worker_.joinable()) worker_.join();
    }

private:
    struct Rec : FallbackText {
        std::string text;
        int font = 0;
        float em = 14;
    };

    static std::uint64_t Key(std::string_view s, int font, float em) {
        std::uint64_t h = 1469598103934665603ull;   // FNV-1a
        auto mix = [&h](unsigned char b) { h = (h ^ b) * 1099511628211ull; };
        for (unsigned char c : s) mix(c);
        mix(static_cast<unsigned char>(font));
        const int q = static_cast<int>(em * 4 + 0.5f);
        for (int i = 0; i < 4; ++i) mix(static_cast<unsigned char>(q >> (8 * i)));
        return h;
    }

    void Run() {
        const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        {
            Microsoft::WRL::ComPtr<IDWriteFactory> dw;
            Microsoft::WRL::ComPtr<ID2D1Factory> d2d;
            Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
            DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                reinterpret_cast<IUnknown**>(dw.GetAddressOf()));
            D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf());
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
            for (;;) {
                Rec* r = nullptr;
                {
                    std::unique_lock<std::mutex> l(m_);
                    busy_ = false;
                    idle_.notify_all();
                    cv_.wait(l, [this] { return stop_ || !queue_.empty(); });
                    if (stop_) break;
                    r = queue_.front();
                    queue_.pop_front();
                    busy_ = true;
                }
                const bool ok = dw && d2d && wic && Render(*r, dw.Get(), d2d.Get(), wic.Get());
                r->failed = !ok;
                r->readyAt = std::chrono::steady_clock::now();
                r->ready.store(true, std::memory_order_release);
            }
        }
        if (com) CoUninitialize();
    }

    static std::wstring Wide(const std::string& s) {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(static_cast<std::size_t>(n > 0 ? n : 0), L'\0');
        if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }

    // Kana: Japanese glyph forms for shared Han characters; Hangul: Korean; otherwise the user's locale.
    static std::wstring Locale(const std::wstring& w) {
        bool hangul = false;
        for (wchar_t c : w) {
            if ((c >= 0x3040 && c <= 0x30FF) || (c >= 0x31F0 && c <= 0x31FF)) return L"ja-jp";
            if ((c >= 0xAC00 && c <= 0xD7AF) || (c >= 0x1100 && c <= 0x11FF) || (c >= 0x3130 && c <= 0x318F)) hangul = true;
        }
        if (hangul) return L"ko-kr";
        wchar_t name[LOCALE_NAME_MAX_LENGTH] = L"en-us";
        GetUserDefaultLocaleName(name, LOCALE_NAME_MAX_LENGTH);
        return name;
    }

    static bool Render(Rec& r, IDWriteFactory* dw, ID2D1Factory* d2d, IWICImagingFactory* wic) {
        using Microsoft::WRL::ComPtr;
        constexpr float k = 2;   // texture px per px
        const std::wstring text = Wide(r.text);
        if (text.empty()) return false;
        const wchar_t* family = r.font == font::Display ? L"Bahnschrift" : L"Segoe UI";
        const DWRITE_FONT_WEIGHT weight = r.font == font::Bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_REGULAR;
        const std::wstring locale = Locale(text);
        ComPtr<IDWriteTextFormat> fmt;
        if (FAILED(dw->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                        r.em * k, locale.c_str(), &fmt)))
            return false;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(dw->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), fmt.Get(), 100000.0f, 10000.0f,
                                        &layout)))
            return false;
        DWRITE_TEXT_METRICS tm{};
        layout->GetMetrics(&tm);
        const float width = tm.widthIncludingTrailingWhitespace;
        layout->SetMaxWidth(width > 1 ? width : 1);
        UINT32 nLines = 0;
        layout->GetLineMetrics(nullptr, 0, &nLines);
        if (!nLines) return false;
        std::vector<DWRITE_LINE_METRICS> lines(nLines);
        layout->GetLineMetrics(lines.data(), nLines, &nLines);
        DWRITE_OVERHANG_METRICS om{};
        layout->GetOverhangMetrics(&om);
        auto up = [](float v) { return static_cast<int>(std::ceil(v > 0 ? v : 0)); };
        const int padL = up(om.left) + 2, padR = up(om.right) + 2, padT = up(om.top) + 2, padB = up(om.bottom) + 2;
        int W = padL + static_cast<int>(std::ceil(width)) + padR, H = padT + static_cast<int>(std::ceil(lines[0].height)) + padB;
        W += W & 1, H += H & 1;   // even: the image is a whole number of px at 1x, so snapping never rescales it

        ComPtr<IWICBitmap> bmp;
        if (FAILED(wic->CreateBitmap(static_cast<UINT>(W), static_cast<UINT>(H), GUID_WICPixelFormat32bppPBGRA,
                                     WICBitmapCacheOnLoad, &bmp)))
            return false;
        ComPtr<ID2D1RenderTarget> rt;
        const auto props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        if (FAILED(d2d->CreateWicBitmapRenderTarget(bmp.Get(), props, &rt))) return false;
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        ComPtr<ID2D1SolidColorBrush> white;
        rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        rt->DrawTextLayout(D2D1::Point2F(static_cast<float>(padL), static_cast<float>(padT)), layout.Get(), white.Get());
        if (FAILED(rt->EndDraw())) return false;
        rt.Reset();

        // Premultiplied white -> straight white with the coverage as alpha (draw_image multiplies by the colour).
        std::vector<BYTE> px(static_cast<std::size_t>(W) * H * 4);
        {
            WICRect all{0, 0, W, H};
            ComPtr<IWICBitmapLock> lock;
            if (FAILED(bmp->Lock(&all, WICBitmapLockRead, &lock))) return false;
            UINT size = 0, stride = 0;
            BYTE* src = nullptr;
            lock->GetStride(&stride);
            lock->GetDataPointer(&size, &src);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x) {
                    const BYTE* s = src + static_cast<std::size_t>(y) * stride + x * 4;
                    BYTE* d = px.data() + (static_cast<std::size_t>(y) * W + x) * 4;
                    d[0] = d[1] = d[2] = 255;
                    d[3] = s[3];
                }
        }
        const bool wrote = WritePng(wic, r.path, W, H, px);
        std::error_code ec;
        if (!wrote && !std::filesystem::exists(std::filesystem::path(Wide(r.path)), ec)) return false;   // (same hash, same image)

        // Metrics, back in 1x px.
        r.width = width / k;
        r.bmpW = static_cast<float>(W) / k;
        r.bmpH = static_cast<float>(H) / k;
        r.originX = static_cast<float>(padL) / k;
        r.baselineY = (static_cast<float>(padT) + lines[0].baseline) / k;
        r.ascent = Ascent(dw, family, weight) * r.em;
        // Grapheme clusters (for truncation), as UTF-8 byte offsets.
        std::vector<std::uint32_t> u8At(text.size() + 1, 0);
        for (std::size_t i = 0, b = 0; i < text.size(); ++i) {
            u8At[i] = static_cast<std::uint32_t>(b);
            const wchar_t c = text[i];
            b += c < 0x80 ? 1 : c < 0x800 ? 2 : (c >= 0xD800 && c <= 0xDBFF) ? 4 : (c >= 0xDC00 && c <= 0xDFFF) ? 0 : 3;
            u8At[i + 1] = static_cast<std::uint32_t>(b);
        }
        UINT32 nc = 0;
        layout->GetClusterMetrics(nullptr, 0, &nc);
        std::vector<DWRITE_CLUSTER_METRICS> cm(nc);
        if (nc) layout->GetClusterMetrics(cm.data(), nc, &nc);
        float acc = 0;
        std::size_t pos = 0;
        for (const auto& c : cm) {
            pos += c.length;
            acc += c.width / k;
            r.cut.push_back(u8At[pos < text.size() ? pos : text.size()]);
            r.advance.push_back(acc);
        }
        ComPtr<IDWriteTextLayout> dots;
        if (SUCCEEDED(dw->CreateTextLayout(L"...", 3, fmt.Get(), 10000.0f, 10000.0f, &dots))) {
            DWRITE_TEXT_METRICS dm{};
            dots->GetMetrics(&dm);
            r.ellipsis = dm.widthIncludingTrailingWhitespace / k;
        }
        return true;
    }

    // The engine face's ascent in em (the engine puts its baseline this far below the line's top).
    static float Ascent(IDWriteFactory* dw, const wchar_t* family, DWRITE_FONT_WEIGHT weight) {
        using Microsoft::WRL::ComPtr;
        ComPtr<IDWriteFontCollection> sys;
        ComPtr<IDWriteFontFamily> fam;
        ComPtr<IDWriteFont> font;
        UINT32 index = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(dw->GetSystemFontCollection(&sys)) && SUCCEEDED(sys->FindFamilyName(family, &index, &exists)) &&
            exists && SUCCEEDED(sys->GetFontFamily(index, &fam)) &&
            SUCCEEDED(fam->GetFirstMatchingFont(weight, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font))) {
            DWRITE_FONT_METRICS m{};
            font->GetMetrics(&m);
            if (m.designUnitsPerEm) return static_cast<float>(m.ascent) / m.designUnitsPerEm;
        }
        return 1.0791f;   // Segoe UI
    }

    static bool WritePng(IWICImagingFactory* wic, const std::string& utf8Path, int W, int H, std::vector<BYTE>& px) {
        using Microsoft::WRL::ComPtr;
        const std::wstring path = Wide(utf8Path);
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> enc;
        ComPtr<IWICBitmapFrameEncode> frame;
        if (FAILED(wic->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)))
            return false;
        if (FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) ||
            FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
            FAILED(enc->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)))
            return false;
        WICPixelFormatGUID f = GUID_WICPixelFormat32bppBGRA;
        if (FAILED(frame->SetSize(static_cast<UINT>(W), static_cast<UINT>(H))) || FAILED(frame->SetPixelFormat(&f)) ||
            f != GUID_WICPixelFormat32bppBGRA)
            return false;
        if (FAILED(frame->WritePixels(static_cast<UINT>(H), static_cast<UINT>(W) * 4, static_cast<UINT>(px.size()),
                                      px.data())))
            return false;
        return SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
    }

    std::mutex m_;
    std::condition_variable cv_, idle_;
    std::deque<Rec*> queue_;
    std::unordered_map<std::uint64_t, std::unique_ptr<Rec>> recs_;
    std::filesystem::path dir_;
    std::thread worker_;
    bool stop_ = false, busy_ = false;
};

}  // namespace shadcn_vi
