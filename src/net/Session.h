#pragma once

#include "Tcp.h"
#include "../core/Game.h"
#include <string>

namespace sueca {

struct View {
    Rules rules;
    Phase phase = Phase::Lobby;
    int seat = 0;
    int dealer = 0;
    int turn = 0;
    int trump = -1;
    int round = 0;
    int completed = 0;
    int winner = -1;
    int relaTeam = -1;
    std::array<int, 2> points{};
    std::array<Score, 2> scores{};
    std::array<std::string, MaxSeats> names{};
    std::array<int, MaxSeats> counts{};
    std::array<int, MaxSeats> votes{};
    std::vector<int> hand;
    std::vector<int> legalCards;
    std::vector<int> captured;
    std::vector<Play> trick;
};

enum class Mode { Offline, Host, Client };

class Session {
public:
    Session(Mode mode, const std::string& name, const std::string& ip = "",
            TableSize size = TableSize::Four);
    void update(float elapsed);
    void start();
    void submit(Action action, int value = 0);
    const View& state() const { return view; }
    const std::string& status() const { return message; }
    bool failed() const { return failure; }
    bool canStart() const;

private:
    void publish();
    void addBot(int seat);
    View makeView(int seat) const;
    void receive(int seat, const std::string& line);
    void advanceClock();
    bool apply(int seat, Action action, int value);

    Mode mode;
    Game game;
    View view;
    Tcp listener;
    Tcp server;
    std::array<Tcp, MaxSeats> peers;
    std::array<float, MaxSeats> peerWait{};
    std::array<std::string, MaxSeats> names;
    std::array<bool, MaxSeats> bots{};
    std::vector<std::string> availableBotNames;
    std::string message;
    float clock = 0;
    float waiting = 0;
    bool receivedView = false;
    bool failure = false;
};

}
