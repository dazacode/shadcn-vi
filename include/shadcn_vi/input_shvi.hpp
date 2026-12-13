// Fills a shadcn-vi Input from ScriptHook VI.
//
//   static sv::ShviInput keys;
//   api->keyboard_register(&sv::ShviInput::OnKey, &keys);   // once
//   every frame:  sv::Input in = keys.Poll(nowMs);  ctx.Begin(in); ...
//
// What the SDK (0.4.0) gives: virtual-key downs and ups from keyboard_register (on the game window's thread, repeats
// as more downs), and input_block to keep keys and the pad's menu navigation from the game. On PS5 the runtime maps the
// pad to the same key codes (d-pad -> arrows, Cross -> Return, Circle -> Backspace), so the pad works through this.
// What it lacks: a pointer (no mouse position or buttons, so Input::hasMouse stays false), typed characters (this
// turns key codes into text with the keyboard layout's ToUnicodeEx: no IME, so no CJK typing, and dead keys are
// skipped), the pad's own state on PC (sticks, triggers, Square / Triangle), and the clipboard.
#pragma once
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

#include "input.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
// Keep DrawText as it was (windows.h would make it DrawTextA, which is Ui::DrawText's name only if windows.h came
// before core.hpp).
#pragma push_macro("DrawText")
#include <windows.h>
#pragma pop_macro("DrawText")
#endif

namespace shadcn_vi {

class ShviInput {
public:
    // Signature matches shvi_keyboard_fn: api->keyboard_register(&ShviInput::OnKey, &input).
    static void OnKey(std::uint32_t vk, int isDown, void* user) {
        auto* self = static_cast<ShviInput*>(user);
        if (self) self->Key(vk, isDown != 0);
    }

    // Everything pressed since the last call, as one frame of Input.
    Input Poll(double timeMs) {
        std::lock_guard lock(mu_);
        Input in = pending_;
        in.shift = shift_;
        in.ctrl = ctrl_;
        in.timeMs = timeMs;
        pending_ = Input{};
        return in;
    }

    // While a text field has focus, keep typed keys from the game (and the pad's menu navigation while any popup
    // is open). Calls shvi::input_block when the SDK is included; returns false when the host lacks it.
    template <typename BlockFn>
    static bool Block(BlockFn&& inputBlock, bool keyboard, bool padNav) {
        return inputBlock((keyboard ? 0x1u : 0u) | (padNav ? 0x2u : 0u)) == 0;
    }

    void Key(std::uint32_t vk, bool down) {
        std::lock_guard lock(mu_);
        switch (vk) {
            case 0x10: case 0xA0: case 0xA1: shift_ = down; return;   // Shift
            case 0x11: case 0xA2: case 0xA3: ctrl_ = down; return;    // Ctrl
            case 0x12: case 0xA4: case 0xA5: alt_ = down; return;     // Alt
            default: break;
        }
        if (!down) return;
        Input& p = pending_;
        switch (vk) {
            case 0x26: case 0x68: p.up = true; return;          // Up, Numpad 8
            case 0x28: case 0x62: p.down = true; return;        // Down, Numpad 2
            case 0x25: case 0x64: p.left = true; return;        // Left, Numpad 4
            case 0x27: case 0x66: p.right = true; return;       // Right, Numpad 6
            case 0x0D: case 0x65: p.accept = true; return;      // Return, Numpad 5
            case 0x1B: case 0x60: p.back = true; return;        // Esc, Numpad 0
            case 0x08: p.backspace = true; return;              // Backspace (pad Circle on PS5)
            case 0x2E: p.del = true; return;
            case 0x09: (shift_ ? p.shiftTab : p.tab) = true; return;
            case 0x21: p.pageUp = true; return;
            case 0x22: p.pageDown = true; return;
            case 0x24: p.home = true; return;
            case 0x23: p.end = true; return;
            case 0x5D: p.menu = true; return;                   // Apps
            case 0x79: if (shift_) p.menu = true; return;       // Shift+F10
            case 0x20: p.space = true; p.text += ' '; return;
            default: break;
        }
        if (ctrl_ && !alt_) {
            if (vk == 'A') p.selectAll = true;
            return;   // no clipboard: Ctrl+C / V / X do nothing
        }
        AppendChar(vk);
    }

private:
    void AppendChar(std::uint32_t vk) {
#ifdef _WIN32
        BYTE state[256] = {};
        if (shift_) state[VK_SHIFT] = 0x80;
        if (ctrl_ && alt_) state[VK_CONTROL] = state[VK_MENU] = 0x80;   // AltGr
        if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 0x01;
        wchar_t buf[8] = {};
        const HKL layout = GetKeyboardLayout(0);
        const UINT scan = MapVirtualKeyExW(vk, MAPVK_VK_TO_VSC, layout);
        // Flag 4: do not change the keyboard's dead-key state (Windows 10 1607+).
        const int n = ToUnicodeEx(vk, scan, state, buf, 8, 0x4, layout);
        if (n <= 0) return;
        for (int i = 0; i < n; ++i) {
            const auto c = static_cast<std::uint32_t>(buf[i]);
            if (c < 0x20 || c == 0x7F) continue;
            std::uint32_t cp = c;
            if (c >= 0xD800 && c <= 0xDBFF && i + 1 < n) {
                cp = 0x10000 + ((c - 0xD800) << 10) + (static_cast<std::uint32_t>(buf[i + 1]) - 0xDC00);
                ++i;
            }
            AppendUtf8(pending_.text, cp);
        }
#else
        if (vk >= 'A' && vk <= 'Z') pending_.text += static_cast<char>(shift_ ? vk : vk + 32);
        else if (vk >= '0' && vk <= '9') pending_.text += static_cast<char>(vk);
#endif
    }
    static void AppendUtf8(std::string& out, std::uint32_t cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) out += static_cast<char>(0xC0 | (cp >> 6)), out += static_cast<char>(0x80 | (cp & 0x3F));
        else if (cp < 0x10000)
            out += static_cast<char>(0xE0 | (cp >> 12)), out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)),
                out += static_cast<char>(0x80 | (cp & 0x3F));
        else
            out += static_cast<char>(0xF0 | (cp >> 18)), out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)),
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)), out += static_cast<char>(0x80 | (cp & 0x3F));
    }

    std::mutex mu_;
    Input pending_;
    bool shift_ = false, ctrl_ = false, alt_ = false;
};

}  // namespace shadcn_vi
