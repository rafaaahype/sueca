#pragma once

#include <array>
#include <random>
#include <vector>

namespace sueca {

constexpr std::array<int, 10> CardPoints{0,0,0,0,0,2,3,4,10,11};
constexpr int suit(int card) { return card / 10; }
constexpr int rank(int card) { return card % 10; }

constexpr int MaxSeats = 6;
enum class TableSize { Four = 4, Six = 6 };

struct Rules {
    TableSize size = TableSize::Four;
    constexpr int seats() const { return static_cast<int>(size); }
    constexpr int deckSize() const { return size == TableSize::Six ? 36 : 40; }
    constexpr int handSize() const { return deckSize() / seats(); }
    constexpr int packetSize() const { return size == TableSize::Six ? 3 : 5; }
    constexpr int closingVotes() const { return seats() / 2 + 1; }
};

constexpr int teamOf(int seat) { return seat % 2; }

enum class Phase { Lobby, Cut, Trump, Play, Trick, Result, Closed };
enum class Action { Cut, Trump, Play, Continue, End };

struct Play {
    int seat;
    int card;
};

struct Score {
    int counters = 0;
    int toco = 0;
    int rela = 0;
    int limpa = 0;
    int total() const { return toco + rela + limpa; }
};

int trickWinner(const std::vector<Play>& trick, int trump);

class Game {
public:
    explicit Game(unsigned seed = std::random_device{}(), TableSize size = TableSize::Four)
        : rules{size}, random(seed) {}
    void start();
    bool act(int seat, Action action, int value = 0);
    bool legal(int seat, int card) const;
    void resolve();
    const Rules rules;
    Phase phase = Phase::Lobby;
    int dealer = 0;
    int nextDealer = 0;
    int turn = 0;
    int trump = -1;
    int round = 0;
    int completed = 0;
    int winner = -1;
    int relaTeam = -1;
    std::array<Score, 2> scores{};
    std::array<int, 2> points{};
    std::array<std::vector<int>, MaxSeats> hands;
    std::array<std::vector<int>, 2> captured;
    std::vector<Play> trick;
    std::vector<Play> played;
    std::array<int, MaxSeats> votes{};

private:
    void prepare();
    void deal(int selectedTrump);
    void finish();
    std::mt19937 random;
    std::vector<int> deck;
};

}
