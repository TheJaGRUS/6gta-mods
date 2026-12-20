#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shvi/natives_full.hpp>
#include <shvi/vi_ui.hpp>

#include <atomic>
#include <algorithm>
#include <bitset>
#include <cmath>
#include <mutex>
#include <string_view>
#include <utility>

#include "session-panel.hpp"
#include "chat-wrap.hpp"

namespace online {
namespace {
namespace ui = shvi::ui;
namespace drawing = shvi::vi;
#include "chat-controls.inc"
enum class Mode { none, players, chat };
std::atomic<Mode> mode{Mode::none};
std::atomic<bool> chatAvailable{}, rosterAvailable{};
std::atomic<int> clicked{-1};
std::atomic<int> chatWheel{}, rosterWheel{};
int rosterOffset{};
std::atomic<unsigned> closingKey{};
std::atomic<bool> popupOpen{};
std::mutex inputLock;
std::bitset<256> typedKeys;
std::wstring draft;
std::wstring submission;
std::string privateRecipient, privateName, submissionRecipient;
struct PointerClick { float x, y; bool right; };
std::optional<PointerClick> chatClick;
constexpr float rowTop = .315f, rowHeight = .046f;
constexpr float teleportX = .532f, teleportWidth = .165f, teleportHeight = .036f;
constexpr float chatScale = .43f, chatLeft = .012f, chatTop = .052f, chatLineHeight = .030f;
constexpr float chatWidth = .32f;
constexpr float menuWidth = .15f, optionHeight = .029f;
constexpr ui::Color white{248, 247, 252, 255};
constexpr ui::Color pink{255, 137, 200, 255};
constexpr int chatItalicFont = 3;  // Segoe UI Bold Italic in the Windows SHVI overlay.
constexpr int displayedLines = 6;
constexpr std::size_t historyLimit = 48;

std::string utf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()),
                                         nullptr, 0, nullptr, nullptr);
    if (!size) return {};
    std::string encoded(size, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()),
                        encoded.data(), size, nullptr, nullptr);
    return encoded;
}

std::wstring wide(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    if (!size) return {};
    std::wstring decoded(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), decoded.data(), size);
    return decoded;
}

auto chatRows(std::string_view text, const ui::Style& sizing) {
    return wrapChat(text, chatWidth, [&](std::string_view glyph) {
        if (glyph.size() > 1) return .68f * chatScale * sizing.textHeight / sizing.aspect;
        return ui::TextWidth(std::string(glyph), chatScale, ui::font::Bold, sizing);
    });
}

void label(drawing::EngineBackend& backend, const std::string& value, float x, float y,
           float scale, bool bold = false, ui::Align align = ui::Align::Left,
           ui::Color color = white, bool italic = false) {
    ui::DrawCmd item{};
    item.kind = ui::DrawCmd::Text;
    item.text = value.c_str();
    item.x = x;
    item.y = y;
    item.scale = scale;
    item.font = italic ? chatItalicFont : bold ? ui::font::Bold : ui::font::Regular;
    item.align = align;
    item.color = color;
    backend.Draw(item);
}

void chatLabel(drawing::EngineBackend& backend, const std::string& value, float y, ui::Color color,
               bool italic = false) {
    const ui::Color shadow{24, 15, 26, color.a};
    label(backend, value, chatLeft + .0007f, y + .0013f, chatScale, true, ui::Align::Left, shadow, italic);
    label(backend, value, chatLeft, y, chatScale, true, ui::Align::Left, color, italic);
}

void rectangle(drawing::EngineBackend& backend, float x, float y, float w, float h, ui::Color color) {
    ui::DrawCmd item{};
    item.kind = ui::DrawCmd::Rect;
    item.x = x; item.y = y; item.w = w; item.h = h; item.color = color;
    backend.Draw(item);
}

}

bool SessionPanel::keyboard(unsigned message, std::uintptr_t key, std::intptr_t keyData) {
    const auto current = mode.load();
    if (message == WM_KILLFOCUS) {
        std::scoped_lock lock(inputLock);
        draft.clear();
        privateRecipient.clear();
        privateName.clear();
        mode = Mode::none;
        clicked = -1;
        closingKey = 0;
        popupOpen = false;
        typedKeys.reset();
        return false;
    }
    if (message == WM_SYSCHAR && current == Mode::chat) return true;
    if (message == WM_CHAR) {
        if (current != Mode::chat) return (rosterAvailable && key == '\t') || (chatAvailable && key == '\r');
        std::scoped_lock lock(inputLock);
        if (key == '\b' && !draft.empty()) {
            const auto code = draft.back();
            draft.pop_back();
            if (code >= 0xDC00 && code <= 0xDFFF && !draft.empty() &&
                draft.back() >= 0xD800 && draft.back() <= 0xDBFF) draft.pop_back();
        } else if (key >= 32 && key <= 0xFFFF && key != 127) {
            const bool pendingPair = !draft.empty() && draft.back() >= 0xD800 && draft.back() <= 0xDBFF;
            const bool low = key >= 0xDC00 && key <= 0xDFFF;
            const bool high = key >= 0xD800 && key <= 0xDBFF;
            if (pendingPair && !low) draft.pop_back();
            if ((!low || pendingPair) && draft.size() + (high ? 2 : 1) <= chatDraftLimit) draft.push_back(wchar_t(key));
        }
        return true;
    }
    if (message != WM_KEYDOWN && message != WM_KEYUP && message != WM_SYSKEYDOWN && message != WM_SYSKEYUP) return false;
    const bool newPress = message == WM_KEYDOWN && !(keyData & (1LL << 30));
    if (current == Mode::chat) {
        std::scoped_lock lock(inputLock);
        if (key < typedKeys.size()) typedKeys.set(key, message == WM_KEYDOWN || message == WM_SYSKEYDOWN);
        if (newPress && (key == VK_RETURN || key == VK_ESCAPE)) {
            if (popupOpen.exchange(false) && key == VK_ESCAPE) return true;
            if (key == VK_RETURN) {
                if (!draft.empty() && draft.back() >= 0xD800 && draft.back() <= 0xDBFF) draft.pop_back();
                submission = std::move(draft);
                submissionRecipient = privateRecipient;
            }
            draft.clear();
            privateRecipient.clear();
            privateName.clear();
            closingKey = unsigned(key);
            mode = Mode::none;
        }
        // Previously held gameplay keys still need their release.
        return message != WM_KEYUP && message != WM_SYSKEYUP;
    }
    if (current == Mode::players) {
        if (newPress && (key == VK_TAB || key == VK_ESCAPE)) {
            mode = Mode::none;
            clicked = -1;
        }
        return true;
    }
    if (!((rosterAvailable && key == VK_TAB) || (chatAvailable && key == VK_RETURN))) return false;
    if (newPress) {
        if (key == VK_RETURN) {
            std::scoped_lock lock(inputLock);
            typedKeys.set(VK_RETURN);
        }
        mode = key == VK_TAB ? Mode::players : Mode::chat;
    }
    return true;
}

bool SessionPanel::blocksRawKey(unsigned key, bool released) {
    if (closingKey == key && key) {
        if (released) closingKey = 0;
        return true;
    }
    const bool chat = mode == Mode::chat;
    if (chat && key < typedKeys.size()) {
        std::scoped_lock lock(inputLock);
        typedKeys.set(key, !released);
    }
    if (key == VK_RETURN && (chatAvailable || chat)) return true;
    return chat && !released;
}

bool SessionPanel::typing() { return mode == Mode::chat; }

void SessionPanel::suppressGameplayInput(bool force) {
    if (!force && !typing()) {
        // A key used inside chat must not resume a gameplay action on the closing frame.
        std::scoped_lock lock(inputLock);
        for (std::size_t key = 0; typedKeys.any() && key < typedKeys.size(); ++key) {
            if (typedKeys.test(key) && !(GetAsyncKeyState(int(key)) & 0x8000)) typedKeys.reset(key);
        }
        if (typedKeys.none()) return;
    }
    for (const auto action : chatControlActions) shvi::nativedb::PAD::DISABLE_CONTROL_ACTION(0, action, true);
}

bool SessionPanel::click(float x, float y, bool right) {
    if (mode == Mode::chat) {
        std::scoped_lock lock(inputLock);
        chatClick = PointerClick{x, y, right};
        return true;
    }
    if (mode != Mode::players) return false;
    if (right) return true;
    if (x >= teleportX && x < teleportX + teleportWidth && y >= rowTop && y < rowTop + 8 * rowHeight) {
        const auto row = int((y - rowTop) / rowHeight);
        if (y - rowTop - row * rowHeight < teleportHeight) clicked = row;
    }
    return true;
}

bool SessionPanel::scroll(int direction) {
    if (mode == Mode::players) {
        rosterWheel.fetch_add(direction);
        return true;
    }
    if (mode != Mode::chat) return false;
    chatWheel.fetch_add(direction);
    return true;
}

bool SessionPanel::active() { return mode != Mode::none; }
void SessionPanel::setAvailable(bool chat, bool roster) { chatAvailable = chat; rosterAvailable = roster; }
void SessionPanel::suspend() {
    setAvailable(false, false);
    mode = Mode::none;
    clicked = -1;
    popupOpen = false;
    replyMenu.reset();
    target.clear();
    feedback = nullptr;
    std::scoped_lock lock(inputLock);
    draft.clear();
    submission.clear();
    privateRecipient.clear();
    privateName.clear();
    submissionRecipient.clear();
    chatClick.reset();
}
bool SessionPanel::wantsPointer(bool admin) const { return mode == Mode::chat || (admin && mode == Mode::players); }

void SessionPanel::updateChat(SessionEvents& events, LocalBridge& bridge, bool open) {
    const auto now = GetTickCount64();
    ui::Style sizing;
    RECT bounds{};
    if (GetClientRect(GetForegroundWindow(), &bounds) && bounds.right > 0 && bounds.bottom > 0) {
        sizing.aspect = float(bounds.right) / bounds.bottom;
    }
    const bool resized = sizing.aspect != chatAspect;
    chatAspect = sizing.aspect;
    const bool historyChanged = !events.chat.empty();
    int addedRows = 0;
    for (auto& line : events.chat) {
        auto style = ChatStyle::speech;
        std::string_view message = line.text;
        const auto command = message.substr(0, 4);
        if (command == "/me " || command == "/do ") {
            const auto body = message.find_first_not_of(' ', 4);
            if (body != std::string_view::npos) {
                style = message[1] == 'm' ? ChatStyle::action : ChatStyle::description;
                message.remove_prefix(body);
            }
        }
        auto text = line.name + " (" + std::to_string(line.number) + ")";
        if (!line.privateName.empty()) text += line.mine ? " [ЛС → " + line.privateName + "]" : " [ЛС]";
        text += ": ";
        text.append(message);
        addedRows += int(chatRows(text, sizing).size());
        const auto replyName = line.mine ? line.privateName : line.name;
        history.push_back({std::move(text), std::move(line.name), std::move(line.replyTo), replyName, style});
        if (history.size() > historyLimit) {
            historyStart += chatRows(history.front().text, sizing).size();
            history.pop_front();
        }
    }
    if (historyChanged || resized) {
        wrappedHistory.clear();
        for (std::size_t i = 0; i < history.size(); ++i) {
            auto lines = chatRows(history[i].text, sizing);
            for (std::size_t j = 0; j < lines.size(); ++j) {
                wrappedHistory.push_back({i, std::move(lines[j]), j == 0});
            }
        }
    }
    events.chat.clear();
    if (events.chatError) {
        chatErrorUntil = now + 4500;
        events.chatError = false;
    }

    std::string input, message, recipient, whisper;
    std::optional<PointerClick> click;
    {
        std::scoped_lock lock(inputLock);
        message = utf8(submission);
        submission.clear();
        recipient = std::exchange(submissionRecipient, {});
        click = std::exchange(chatClick, {});
    }
    if (!message.empty()) bridge.sendChat(message, recipient);
    if (!open || !popupOpen) replyMenu.reset();
    if (open && click) {
        if (click->right) {
            replyMenu.reset();
            const auto link = std::find_if(nickLinks.begin(), nickLinks.end(), [&](const NickLink& row) {
                return click->x >= chatLeft && click->x <= row.right &&
                       click->y >= row.top && click->y < row.top + chatLineHeight;
            });
            if (link != nickLinks.end()) {
                replyMenu = ReplyMenu{std::min(click->x, .99f - menuWidth), click->y, link->name, link->id};
            }
        } else if (replyMenu) {
            const auto& menu = *replyMenu;
            const float row = click->y - menu.y;
            if (click->x >= menu.x && click->x < menu.x + menuWidth && row >= 0.f && row < 2 * optionHeight) {
                std::scoped_lock lock(inputLock);
                const bool direct = row < optionHeight;
                privateRecipient = direct ? menu.id : std::string{};
                privateName = direct ? menu.name : std::string{};
                if (!direct) {
                    draft = L"@" + wide(menu.name) + L" " + draft;
                    if (draft.size() > chatDraftLimit) {
                        draft.resize(chatDraftLimit);
                        if (draft.back() >= 0xD800 && draft.back() <= 0xDBFF) draft.pop_back();
                    }
                }
            }
            replyMenu.reset();
        }
        popupOpen = replyMenu.has_value();
    }
    if (open) {
        std::scoped_lock lock(inputLock);
        input = utf8(draft);
        whisper = privateName;
    }

    const auto wheel = chatWheel.exchange(0);
    const auto size = int(wrappedHistory.size());
    if (open && scrollback > 0) scrollback += addedRows;
    scrollback = open ? std::clamp(scrollback - wheel, 0, std::max(0, size - displayedLines)) : 0;
    const int start = std::max(0, size - displayedLines - scrollback);
    const float destination = float(historyStart + start);
    const float elapsed = lastFrame ? float(now - lastFrame) : 0.f;
    lastFrame = now;
    if (resized || std::abs(destination - firstVisible) > displayedLines) firstVisible = destination;
    else firstVisible += (destination - firstVisible) * (1.f - std::exp(-elapsed / 85.f));

    drawing::EngineBackend backend;
    nickLinks.clear();
    for (int i = 0; i < size; ++i) {
        const auto& row = wrappedHistory[i];
        const auto& line = history[row.message];
        const float slot = float(historyStart + i) - firstVisible;
        if (slot < 0.f || slot >= displayedLines) continue;
        auto color = line.style == ChatStyle::speech ? white : pink;
        color.a = static_cast<std::uint8_t>(255.f * std::min(1.f, displayedLines - slot));
        const float y = chatTop + slot * chatLineHeight;
        chatLabel(backend, row.text, y, color, line.style == ChatStyle::description);
        if (open && row.first && !line.replyTo.empty()) {
            nickLinks.push_back({chatLeft + ui::TextWidth(line.name, chatScale, ui::font::Bold, sizing) + .008f,
                                 y, line.replyName, line.replyTo});
        }
    }
    const float inputY = chatTop + (open ? std::min(size, displayedLines) : displayedLines) * chatLineHeight;
    float statusY = inputY;
    if (open) {
        const auto prompt = whisper.empty() ? std::string{} : "ЛС → " + whisper + ": ";
        const auto rows = chatRows(prompt + ((input.empty() && prompt.empty()) ?
                  "Чат  ·  Enter отправить  ·  Esc закрыть" : input + "|"), sizing);
        for (const auto& row : rows) {
            chatLabel(backend, row, statusY, white);
            statusY += chatLineHeight;
        }
    }
    if (now < chatErrorUntil) chatLabel(backend, "Игрок вышел из сессии", statusY, pink);
    if (replyMenu) {
        const auto& menu = *replyMenu;
        rectangle(backend, menu.x, menu.y, menuWidth, 2 * optionHeight, {30, 25, 38, 238});
        label(backend, "Ответить в ЛС", menu.x + .007f, menu.y + .004f, .32f, true);
        label(backend, "Ответить", menu.x + .007f, menu.y + optionHeight + .004f, .32f, true);
    }
}

std::optional<Pose> SessionPanel::drawAndUpdate(SessionEvents& events, LocalBridge& bridge, bool showTeleport,
                                               bool canTeleport) {
    const auto now = GetTickCount64();
    const auto current = mode.load();
    updateChat(events, bridge, current == Mode::chat);
    const auto row = clicked.exchange(-1);
    if (current != Mode::players) {
        target.clear();
        feedback = nullptr;
    }
    if (showTeleport && target.empty() && current == Mode::players &&
        row >= 0 && std::size_t(row) < displayedPlayers.size()) {
        const auto& id = displayedPlayers[row];
        if (id != events.self) {
            if (!canTeleport) {
                feedback = "Телепорт сейчас недоступен";
            } else if (bridge.teleportToPlayer(id)) {
                target = id;
                targetDeadline = now + 2500;
                feedback = "Получаю позицию игрока…";
            } else {
                feedback = "Не удалось запросить позицию";
            }
        }
    }
    std::optional<Pose> destination;
    if (!target.empty() && target == events.destinationId) {
        if (events.hasDestination && canTeleport) {
            destination = events.destination;
            mode = Mode::none;
        }
        feedback = destination ? nullptr : "Игрок недоступен";
        target.clear();
    } else if (!target.empty() && now >= targetDeadline) {
        feedback = "Сервер не ответил";
        target.clear();
    }
    events.destinationId.clear();
    displayedPlayers.clear();
    drawing::EngineBackend backend;
    if (events.capacity) {
        const auto displayedPlayers = std::min<std::uint64_t>(events.players.size(), events.capacity);
        const auto population = "Онлайн  " + std::to_string(displayedPlayers) + " / " + std::to_string(events.capacity);
        rectangle(backend, .83f, .145f, .143f, .039f, {18, 19, 26, 217});
        label(backend, population, .902f, .152f, .29f, true, ui::Align::Center);
    }
    if (current == Mode::players) {
        ui::Style sizing;
        RECT bounds{};
        if (GetClientRect(GetForegroundWindow(), &bounds) && bounds.bottom) {
            sizing.aspect = float(bounds.right) / bounds.bottom;
        }
        const int total = static_cast<int>(events.players.size());
        const int shown = std::min(total, 8);
        rosterOffset = std::clamp(rosterOffset - rosterWheel.exchange(0), 0, total - shown);
        const float height = .17f + rowHeight * shown;
        rectangle(backend, .28f, .22f, .44f, height, {18, 19, 26, 236});
        label(backend, "Игроки в сессии", .306f, .24f, .45f, true);
        label(backend, "ID", .306f, .288f, .245f, true);
        label(backend, "Игровой ник", .358f, .288f, .245f, true);
        for (int i = 0; i < shown; ++i) {
            const auto& player = events.players[rosterOffset + i];
            displayedPlayers.push_back(player.id);
            const float top = rowTop + rowHeight * float(i);
            label(backend, std::to_string(player.number), .306f, top + .008f, .29f);
            const bool self = player.id == events.self;
            const auto name = ui::FitText(player.name, teleportX - .37f, .29f,
                self ? ui::font::Bold : ui::font::Regular, sizing);
            label(backend, name, .358f, top + .008f, .29f, self);
            if (showTeleport && !self) {
                const auto color = canTeleport && target.empty() ? ui::Color{108, 76, 118, 255} : ui::Color{56, 49, 64, 255};
                rectangle(backend, teleportX, top, teleportWidth, teleportHeight, color);
                label(backend, target == player.id ? "Получаю позицию…" : "Телепортироваться",
                    teleportX + teleportWidth * .5f, top + .007f, .24f, true, ui::Align::Center);
            }
        }
        label(backend, feedback ? feedback : (total > shown ? "Колесо мыши · список   Tab · закрыть" : "Tab или Esc закрыть"), .306f, .354f + rowHeight * shown, .24f);
    }
    if (current != Mode::none) drawing::DisableMenuControls();
    return destination;
}
}
