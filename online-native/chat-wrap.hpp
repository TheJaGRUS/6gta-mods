#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace online {
inline constexpr std::size_t chatDraftLimit = 100;

template <typename Width>
std::vector<std::string> wrapChat(std::string_view text, float maxWidth, Width width) {
    std::vector<std::string> lines;
    while (!text.empty()) {
        const auto start = text.find_first_not_of(' ');
        if (start == std::string_view::npos) break;
        text.remove_prefix(start);
        std::size_t end = 0, space = std::string_view::npos;
        float advance = 0.f;
        while (end < text.size()) {
            std::size_t next = end + 1;
            while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
            const auto glyph = text.substr(end, next - end);
            advance += width(glyph);
            if (glyph == " ") space = end;
            if (advance > maxWidth && end) break;
            end = next;
        }
        if (end < text.size() && space != std::string_view::npos && space > 0) end = space;
        lines.emplace_back(text.substr(0, end));
        text.remove_prefix(end);
    }
    return lines;
}
}
