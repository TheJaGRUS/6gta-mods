#pragma once

#include <shvi/shvi.h>

#include <charconv>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace dev_console {
struct Request {
    std::uint64_t hash = 0;
    std::string name;
    std::vector<std::uint64_t> args;
    bool player = false;
};

inline std::string decode(std::string_view value) {
    std::string out;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '+') { out.push_back(' '); continue; }
        if (value[i] != '%' || i + 2 >= value.size()) { out.push_back(value[i]); continue; }
        auto hex = [](char ch) -> int {
            if (ch >= '0' && ch <= '9') return ch - '0';
            if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
            if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
            return -1;
        };
        const int high = hex(value[i + 1]), low = hex(value[i + 2]);
        if (high < 0 || low < 0) return {};
        out.push_back(static_cast<char>((high << 4) | low));
        i += 2;
    }
    return out;
}

inline bool argument(std::string_view text, std::uint64_t& value) {
    if (text == "true") { value = 1; return true; }
    if (text == "false") { value = 0; return true; }
    if (text.rfind("f:", 0) == 0) {
        const std::string number(text.substr(2));
        char* end = nullptr;
        const float parsed = std::strtof(number.c_str(), &end);
        if (end != number.c_str() + number.size()) return false;
        value = shvi_f2u(parsed);
        return true;
    }
    const int base = text.rfind("0x", 0) == 0 ? 16 : 10;
    if (base == 16) text.remove_prefix(2);
    if (text.empty()) return false;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value, base);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

inline bool parse(std::string_view uri, Request& request) {
    if (uri.rfind("/call?", 0) != 0) return false;
    request = {};
    std::string args;
    for (std::string_view query = uri.substr(6); !query.empty();) {
        const auto next = query.find('&');
        const auto part = query.substr(0, next);
        query = next == std::string_view::npos ? std::string_view{} : query.substr(next + 1);
        const auto equal = part.find('=');
        if (equal == std::string_view::npos) return false;
        const auto key = part.substr(0, equal);
        const auto value = decode(part.substr(equal + 1));
        if (key == "native") request.name = value;
        else if (key == "player") request.player = value == "1";
        else if (key == "args") args = value;
        else return false;
    }
    if (request.name.empty() || request.name.size() > 127) return false;
    for (char ch : request.name)
        if (!(ch == '_' || ch >= 'A' && ch <= 'Z' || ch >= 'a' && ch <= 'z' || ch >= '0' && ch <= '9')) return false;
    request.hash = shvi_engine_hash(request.name.c_str());
    for (std::string_view rest = args; !rest.empty();) {
        const auto next = rest.find(',');
        const auto item = rest.substr(0, next);
        rest = next == std::string_view::npos ? std::string_view{} : rest.substr(next + 1);
        std::uint64_t value{};
        if (request.args.size() >= 30 || !argument(item, value)) return false;
        request.args.push_back(value);
    }
    return true;
}
}  // namespace dev_console
