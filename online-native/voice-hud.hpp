#pragma once

#include <shvi/vi_ui.hpp>

namespace online {
enum class VoiceIcon { muted, normal, shout };
void drawVoiceIcon(shvi::vi::EngineBackend& hud, VoiceIcon icon, float x, float y,
                   float height, float aspect, shvi::ui::Color color);
float voiceAspect();
}
