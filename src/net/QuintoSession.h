#pragma once

#include "../core/Quinto.h"
#include "Session.h"

namespace quinto {

constexpr unsigned short Port = 45322;
using sueca::Mode;

class Session {
public:
    Session(Mode mode, const std::string& name, const std::string& ip = "");
    bool canStart() const;
    void start();
    void update(float seconds);
    void act(Action action, int value = 0);
    const View& state() const { return current; }
    const std::array<std::string, Seats>& names() const { return players; }
    const std::string& status() const { return message; }
    bool failed() const { return error; }

private:
    struct Peer {
        sueca::Tcp socket;
        int seat = -1;
        float waiting = 0;
        std::string lastState;
    };

    bool apply(int seat, Action action, int value);
    void updateHost(float seconds);
    void updateClient(float seconds);
    void advance(float seconds);
    void publish();
    void assignBot(int seat);

    Mode mode;
    Game game;
    View current;
    std::array<std::string, Seats> players;
    std::array<bool, Seats> bots{};
    std::vector<std::string> availableBotNames;
    sueca::Tcp listener, server;
    std::vector<Peer> peers;
    std::string message;
    float timer = 0;
    float waiting = 0;
    bool error = false;
};

}
