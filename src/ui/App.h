#pragma once

#include "../net/Session.h"
#include "../net/QuintoSession.h"
#include <raylib.h>
#include <deque>
#include <memory>

namespace sueca {

class App {
public:
    App();
    ~App();
    void frame();

private:
    enum class Screen { Menu, Lan, Table, QuintoMenu, QuintoOnline, QuintoTable };
    void menu();
    void lanTables();
    void manageGuests();
    void quintoMenu();
    void quintoTable();
    void quintoControls(const quinto::View& view);
    void beginQuinto(Mode mode);
    void lobby();
    void botDifficultyButtons(int seat, float y);
    void botSettings();
    void table();
    void scoreboard();
    void captured();
    void phaseControls();
    void opponents();
    void trick();
    void hand();
    void result();
    void chooseSize(float y);
    void eventBanner();
    void chatPanel();
    void beginSession(Mode mode, const std::string& address = "");
    void prepareInvite(Mode mode);
    void invitePanel(float x, float y, float width, unsigned short port);
    void leave();
    void text(const std::string& value, float x, float y, float size, Color color,
              bool serif = false, float width = 0) const;
    bool button(Rectangle area, const std::string& label, bool primary = false,
                bool enabled = true);
    void field(Rectangle area, const char* label, std::string& value, int id);
    void face(int card, Rectangle area, float rotation = 0, Color tint = WHITE) const;
    void back(Rectangle area, float rotation = 0) const;

    struct Notice {
        const char* title;
        int team;
    };

    Screen screen = Screen::Menu;
    std::unique_ptr<Session> session;
    Discovery discovery;
    std::size_t lanPage = 0;
    bool managingGuests = false;
    std::unique_ptr<quinto::Session> quintoSession;
    RenderTexture2D canvas{};
    Font regular{};
    Font chatFont{};
    Font display{};
    std::array<Texture2D, 40> cards{};
    std::string name;
    std::string ip;
    std::vector<std::string> inviteAddresses;
    std::size_t inviteAddress = 0;
    bool configuringBots = false;
    bool hosting = false;
    bool inviteCopied = false;
    std::string chatDraft;
    int chatScroll = 0;
    bool chatFocused = false;
    TableSize tableSize = TableSize::Four;
    std::array<Score, 2> previousScores{};
    std::deque<Notice> notices;
    float noticeTime = 0;
    int focus = 0;
    int cut = 19;
    bool showCaptured = false;
    bool clicked = false;
    Vector2 mouse{};
    float elapsed = 0;
    float handLift[40]{};
    std::array<float, MaxSeats> trickProgress{};
    std::array<int, MaxSeats> animatedCards{};
    bool networkReady = false;
};

}
