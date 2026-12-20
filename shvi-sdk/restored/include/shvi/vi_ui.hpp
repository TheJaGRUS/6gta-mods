#pragma once
#include <cstdint>
#include <string>
#include <cstring>
#include "natives_full.hpp"

namespace shvi {
namespace ui {
    struct Color { std::uint8_t r = 255, g = 255, b = 255, a = 255; };
    enum class Align { Left, Center, Right };
    namespace font { inline constexpr int Regular = 0; inline constexpr int Bold = 1; }
    struct Style { float aspect = 16.f / 9.f; float textHeight = 0.022f; };
    struct DrawCmd {
        enum Kind { Rect, Text, Line, Circle } kind = Rect;
        const char* text = nullptr;
        float x = 0, y = 0, w = 0, h = 0, scale = 0.3f;
        int font = 0;
        Align align = Align::Left;
        Color color{};
    };
    inline float TextWidth(const std::string& text, float scale, int font, const Style& style) {
        float w = 0;
        for (unsigned char c : text) w += (c >= 0xC0 ? 0.68f : (c == ' ' ? 0.32f : 0.55f));
        return w * scale * 0.030f * style.textHeight / style.aspect * (font == font::Bold ? 1.04f : 1.0f);
    }
    inline std::string FitText(const char* text, float maxWidth, float scale, int font, const Style& style) {
        std::string s = text ? text : "";
        if (TextWidth(s, scale, font, style) <= maxWidth) return s;
        while (s.size() > 3 && TextWidth(s + "...", scale, font, style) > maxWidth) s.pop_back();
        return s + "...";
    }
}
namespace vi {
    class EngineBackend {
    public:
        void Draw(const ui::DrawCmd& cmd) const {
            auto* api = shvi::api();
            if (!api) return;
            if (cmd.kind == ui::DrawCmd::Rect) {
                api->native_init(shvi_engine_hash("UI_DRAW_RECT"));
                for (float v : {cmd.x, cmd.y, cmd.w, cmd.h}) { std::uint32_t u; std::memcpy(&u, &v, 4); api->native_push64(u); }
                for (std::uint8_t c : {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a}) api->native_push64(c);
                api->native_call();
            } else if (cmd.kind == ui::DrawCmd::Text && cmd.text) {
                api->native_init(shvi_engine_hash("UI_DRAW_TEXT"));
                api->native_push64(shvi_p2u(const_cast<char*>(cmd.text)));
                for (float v : {cmd.x, cmd.y, cmd.scale}) { std::uint32_t u; std::memcpy(&u, &v, 4); api->native_push64(u); }
                api->native_push64(cmd.font);
                api->native_push64(static_cast<std::uint64_t>(cmd.align));
                for (std::uint8_t c : {cmd.color.r, cmd.color.g, cmd.color.b, cmd.color.a}) api->native_push64(c);
                api->native_call();
            }
        }
    };
}
}
