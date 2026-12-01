#pragma once

#include "Tcp.h"
#include "../ai/Bot.h"
#include <deque>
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

constexpr std::size_t ChatMessageLimit = 240;

struct ChatMessage {
    std::string sender;
    std::string text;
};

enum class Mode { Offline, Host, Client };

class Session {
public:
    Session(Mode mode, const std::string& name, const std::string& ip = "",
            TableSize size = TableSize::Four);
    bool configurableBot(int seat) const;
    const std::string& botName(int seat) const;
    Difficulty botDifficulty(int seat) const { return difficulties[seat]; }
    void setBotDifficulty(int seat, Difficulty difficulty);
    void update(float elapsed);
    void start();
    void submit(Action action, int value = 0);
    bool sendChat(const std::string& text);
    bool chatEnabled() const;
    const std::deque<ChatMessage>& chat() const { return chatHistory; }
    const View& state() const { return view; }
    const std::string& status() const { return message; }
    bool failed() const { return failure; }
    bool canStart() const;
    bool canKick(int seat) const;
    void kick(int seat);
    std::string guestName(int seat) const;

private:
    void publish();
    void addBot(int seat);
    void addChat(ChatMessage entry);
    void broadcastChat(int seat, const std::string& text);
    void announceBotQuips();
    void chooseBotTrump(int seat);
    View makeView(int seat) const;
    void receive(int seat, const std::string& line);
    void reject(Tcp& peer, const char* reason);
    void advanceClock();
    bool apply(int seat, Action action, int value);

    Mode mode;
    Game game;
    View view;
    Tcp listener;
    Discovery discovery;
    Tcp server;
    std::array<Tcp, MaxSeats> peers;
    std::array<float, MaxSeats> peerWait{};
    std::array<std::string, MaxSeats> names;
    std::array<std::string, MaxSeats> reservations;
    std::array<bool, MaxSeats> bots{};
    std::array<std::string, MaxSeats> botNames;
    std::array<Difficulty, MaxSeats> difficulties;
    std::array<bool, MaxSeats> botForcedSeven{};
    std::mt19937 botRandom{std::random_device{}()};
    std::deque<ChatMessage> chatHistory;
    std::string message;
    float clock = 0;
    float waiting = 0;
    bool receivedView = false;
    bool waitingForRound = false;
    bool failure = false;
};

}
