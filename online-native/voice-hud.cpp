#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "voice-hud.hpp"

namespace online {
namespace ui = shvi::ui;
namespace {
struct Line { unsigned x, y, width, height; };
#include "voice-muted.inc"
constexpr Line speaker[]{{1,6,3,4},{4,5,1,6},{5,4,1,8},{6,3,1,10},
                         {9,6,1,4},{10,7,1,2},{11,5,1,1},{11,10,1,1},{12,6,1,4}};
constexpr Line waves[]{{13,3,1,2},{13,11,1,2},{14,5,1,6},{15,6,1,4}};
}

float voiceAspect() {
    RECT rect{};
    return GetClientRect(GetForegroundWindow(), &rect) && rect.right && rect.bottom
        ? float(rect.right) / rect.bottom : 16.f / 9.f;
}

void drawVoiceIcon(shvi::vi::EngineBackend& hud, VoiceIcon icon, float x, float y,
                   float height, float aspect, ui::Color color) {
    const float unitY = height / 16.f, unitX = unitY / aspect;
    const auto block = [&](const Line& line, ui::Color fill, float offset) {
        ui::DrawCmd box;
        box.x = x + (line.x + offset) * unitX;
        box.y = y + (line.y + offset) * unitY;
        box.w = line.width * unitX;
        box.h = line.height * unitY;
        box.color = fill;
        hud.Draw(box);
    };
    const auto draw = [&](ui::Color fill, float offset) {
        if (icon == VoiceIcon::muted) {
            for (const auto& line : muted) block(line, fill, offset);
        } else {
            for (const auto& line : speaker) block(line, fill, offset);
            if (icon == VoiceIcon::shout) for (const auto& line : waves) block(line, fill, offset);
        }
    };
    draw({20, 15, 25, color.a}, .6f);
    draw(color, 0.f);
}
}
