#pragma once

#include "local-bridge.hpp"

#include <deque>
#include <optional>

namespace online {
class SessionPanel {
public:
    static bool keyboard(unsigned message, std::uintptr_t key, std::intptr_t keyData);
    static bool blocksRawKey(unsigned key, bool released);
    static bool typing();
    static void suppressGameplayInput(bool force = false);
    static bool click(float x, float y, bool right);
    static bool scroll(int direction);
    static bool active();
    void setAvailable(bool chat, bool roster);
    void suspend();
    bool wantsPointer(bool admin) const;
    std::optional<Pose> drawAndUpdate(SessionEvents& events, LocalBridge& bridge, bool showTeleport,
                                      bool canTeleport);

private:
    enum class ChatStyle { speech, action, description };
    struct ChatLine {
        std::string text, name, replyTo, replyName;
        ChatStyle style;
    };
    struct NickLink { float right, top; std::string name, id; };
    struct ChatRow { std::size_t message; std::string text; bool first; };
    struct ReplyMenu { float x, y; std::string name, id; };
    void updateChat(SessionEvents& events, LocalBridge& bridge, bool open);
    std::deque<ChatLine> history;
    std::vector<ChatRow> wrappedHistory;
    float chatAspect{};
    std::vector<NickLink> nickLinks;
    std::optional<ReplyMenu> replyMenu;
    std::uint64_t historyStart{}, lastFrame{};
    float firstVisible{};
    int scrollback{};
    std::uint64_t chatErrorUntil{};
    std::vector<std::string> displayedPlayers;
    std::string target;
    std::uint64_t targetDeadline{};
    const char* feedback{};
};
}
