#pragma once

#include "Game.h"

namespace quinto {

constexpr int Seats = 5;
constexpr int Espadia = 39;
constexpr int Basto = 9;
enum class Phase { Lobby, Cut, Solo, Bid, Trump, Call, Play, Trick, Result, Closed };
enum class Action { Cut, Pass, Beat, Choose, Trump, Call, Play, Continue, End };
enum class Allegiance { Unknown, Attack, Defense };

int effectiveSuit(int card, int trump);
int strength(int card, int trump);
int trickWinner(const std::vector<sueca::Play>& trick, int trump);

struct View {
    Phase phase = Phase::Lobby;
    int seat = 0;
    int dealer = 0;
    int turn = 0;
    int trump = -1;
    int called = -1;
    int caller = -1;
    int round = 0;
    int dealId = 0;
    int completed = 0;
    int winner = -1;
    int postoroca = 0;
    bool solo = false;
    std::array<int, Seats> scores{50, 50, 50, 50, 50};
    std::array<int, Seats> counts{};
    std::array<int, Seats> votes{};
    std::array<Allegiance, Seats> teams{};
    std::array<int, 2> capturedCounts{};
    std::vector<int> hand, legal, captured;
    std::vector<sueca::Play> trick;
};

class Game {
public:
    explicit Game(unsigned seed = std::random_device{}()) : random(seed) {}
    void start();
    bool act(int seat, Action action, int value = 0);
    void resolve();
    View view(int seat) const;

private:
    void prepare();
    void deal(int cut);
    void beginPlay();
    void finish();
    bool canChoose(int seat) const;
    std::vector<int> calls(int seat, int suit) const;
    std::vector<int> trumps(int seat, bool beating) const;
    std::vector<int> legalPlays(int seat) const;
    bool attacking(int seat) const { return seat == caller || seat == partner; }

    std::mt19937 random;
    Phase phase = Phase::Lobby;
    int dealer = 0, turn = 0, trump = -1, caller = -1, called = -1, partner = -1;
    int round = 0, dealId = 0, completed = 0, winner = -1, postoroca = 0, consecutiveTies = 0;
    bool solo = false;
    std::array<int, 40> deck{};
    std::array<int, Seats> scores{50, 50, 50, 50, 50};
    std::array<int, Seats> votes{};
    std::array<std::vector<int>, Seats> hands;
    std::array<std::vector<int>, 2> piles;
    std::vector<sueca::Play> trick;
    std::array<int, 40> originalOwner{};
};

}
