#include "../chat-wrap.hpp"
#include <cassert>

int main() {
    using online::wrapChat;
    const auto width = [](std::string_view) { return 1.f; };
    assert((wrapChat("one two three", 7, width) == std::vector<std::string>{"one two", "three"}));
    assert((wrapChat("777777777", 4, width) == std::vector<std::string>{"7777", "7777", "7"}));
    assert((wrapChat("ёжик😀", 2, width) == std::vector<std::string>{"ёж", "ик", "😀"}));
    assert((wrapChat("nick:   hello", 6, width) == std::vector<std::string>{"nick: ", "hello"}));
}
