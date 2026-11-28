#include "Bot.h"
#include <algorithm>
#include <bitset>
#include <limits>

namespace sueca {

namespace {

using Cards = std::bitset<40>;
using Voids = std::array<std::bitset<4>, MaxSeats>;
using Hands = std::array<std::vector<int>, MaxSeats>;

int easyCard(const Game& game, const Cards& seen) {
    const int seat = game.turn;
    const auto& trick = game.trick;
    const bool partnerWinning = !trick.empty() &&
        teamOf(trickWinner(trick, game.trump)) == teamOf(seat);
    int selected = -1;
    int best = std::numeric_limits<int>::min();
    for (int card : game.hands[seat]) {
        if (!game.legal(seat, card)) continue;
        auto candidate = trick;
        candidate.push_back({seat, card});
        const int winner = trickWinner(candidate, game.trump);
        const int cost = rank(card) + (suit(card) == game.trump ? 12 : 0);
        int score = -cost;
        if (partnerWinning && teamOf(winner) == teamOf(seat) && winner != seat) {
            score = 50 + CardPoints[rank(card)] * 2 - cost;
        } else if (!trick.empty() && winner == seat) {
            score = 30 - cost;
        }
        if (trick.empty() && rank(card) < 9 && seen[suit(card) * 10 + 9]) {
            bool strongest = true;
            for (int r = rank(card) + 1; r < 10; ++r) strongest &= seen[suit(card) * 10 + r];
            if (strongest) score += 6;
        }
        if (score > best) {
            selected = card;
            best = score;
        }
    }
    return selected;
}

void remember(const std::vector<Play>& trick, Cards& seen, Voids& voids) {
    if (trick.empty()) return;
    const int lead = suit(trick.front().card);
    for (const auto play : trick) {
        seen.set(play.card);
        if (suit(play.card) != lead) voids[play.seat].set(lead);
    }
}

int pointsIn(const std::vector<Play>& trick) {
    int points = 0;
    for (auto play : trick) points += CardPoints[rank(play.card)];
    return points;
}

int estimate(const std::vector<int>& hand, int seat, const std::vector<Play>& trick,
             int trump, Rules rules, const Cards& seen, const Voids& voids, int card) {
    const int cardSuit = suit(card);
    const int cardRank = rank(card);
    const int points = CardPoints[cardRank];
    const bool isTrump = cardSuit == trump;
    const int lead = trick.empty() ? cardSuit : suit(trick.front().card);
    auto next = trick;
    next.push_back({seat, card});
    const int leader = trickWinner(next, trump);
    const auto winning = std::find_if(next.begin(), next.end(), [=](Play play) { return play.seat == leader; });
    const int winningSuit = suit(winning->card);
    const int winningRank = rank(winning->card);
    const bool friendly = teamOf(leader) == teamOf(seat);
    const auto available = [&](int c) {
        return !seen[c] && std::find(hand.begin(), hand.end(), c) == hand.end();
    };

    int threats = 0;
    int laterEnemies = 0;
    for (int offset = 1; offset <= rules.seats() - static_cast<int>(next.size()); ++offset) {
        const int other = (seat + offset) % rules.seats();
        if (teamOf(other) == teamOf(seat)) continue;
        ++laterEnemies;
        const bool voidLead = voids[other][lead];
        if (winningSuit == lead && !voidLead) {
            for (int r = winningRank + 1; r < 10; ++r)
                threats += available(lead * 10 + r);
        }
        if (lead != trump && !voids[other][trump]) {
            const int low = winningSuit == trump ? winningRank + 1 : 0;
            for (int r = low; r < 10; ++r)
                threats += available(trump * 10 + r) ? (voidLead ? 4 : 1) : 0;
        }
    }
    const int cost = cardRank + (isTrump ? 8 : 0);
    const int pot = pointsIn(next);
    if (!friendly) return -3 * points - cost;
    if (!laterEnemies || !threats)
        return 24 + 3 * pot - cost + (trick.empty() && !isTrump ? 7 : 0);
    return 18 + 2 * pot - cost - std::min(32, threats * 2) - points * std::min(4, threats) / 2;
}

int mediumCard(const std::vector<int>& hand, int seat, const std::vector<Play>& trick, int trump,
               Rules rules, const Cards& seen, const Voids& voids) {
    int selected = -1;
    int best = std::numeric_limits<int>::min();
    const int lead = trick.empty() ? -1 : suit(trick.front().card);
    const bool mustFollow = std::any_of(hand.begin(), hand.end(), [=](int card) { return suit(card) == lead; });
    for (int card : hand) {
        if (mustFollow && suit(card) != lead) continue;
        const int score = estimate(hand, seat, trick, trump, rules, seen, voids, card);
        if (score > best) {
            best = score;
            selected = card;
        }
    }
    return selected;
}

// Each unknown card is matched to a remaining seat slot whose suit is still possible.
bool sampleHands(const Game& game, const Cards& seen, const Voids& voids,
                 std::mt19937& random, Hands& sample) {
    const int seat = game.turn;
    sample[seat] = game.hands[seat];
    std::vector<int> cards, slots;
    for (int card = 0; card < 40; ++card) {
        if (game.rules.size == TableSize::Six && rank(card) == 0) continue;
        if (!seen[card] && std::find(sample[seat].begin(), sample[seat].end(), card) == sample[seat].end())
            cards.push_back(card);
    }
    for (int other = 0; other < game.rules.seats(); ++other)
        if (other != seat) slots.insert(slots.end(), game.hands[other].size(), other);
    if (slots.size() != cards.size()) return false;
    std::shuffle(cards.begin(), cards.end(), random);
    std::shuffle(slots.begin(), slots.end(), random);
    std::array<int, 40> assigned;
    assigned.fill(-1);
    const auto match = [&](const auto& self, int card, Cards& visited) -> bool {
        for (std::size_t i = 0; i < slots.size(); ++i) {
            if (visited[i] || voids[slots[i]][suit(card)]) continue;
            visited.set(i);
            if (assigned[i] < 0 || self(self, assigned[i], visited)) {
                assigned[i] = card;
                return true;
            }
        }
        return false;
    };
    for (int card : cards) {
        Cards visited;
        if (!match(match, card, visited)) return false;
    }
    for (std::size_t i = 0; i < slots.size(); ++i) sample[slots[i]].push_back(assigned[i]);
    for (auto& hand : sample) std::sort(hand.begin(), hand.end());
    return true;
}

int finalValue(const std::array<int, 2>& points, const std::array<int, 2>& rela, int us) {
    const int margin = points[us] - points[1 - us];
    int value = margin + (margin > 0 ? 45 : margin < 0 ? -45 : 0);
    value += 35 * (rela[us] - rela[1 - us]);
    if (points[1 - us] == 0) value += 35;
    if (points[us] == 0) value -= 35;
    return value;
}

struct Simulation {
    const Game& game;
    Hands hands;
    Cards seen;
    Voids voids;
    std::vector<Play> trick = game.trick;
    std::array<int, 2> points = game.points;
    std::array<int, 2> rela{};

    int play(int seat, int card) {
        auto& hand = hands[seat];
        hand.erase(std::find(hand.begin(), hand.end(), card));
        trick.push_back({seat, card});
        remember(trick, seen, voids);
        if (trick.size() < static_cast<std::size_t>(game.rules.seats()))
            return (seat + 1) % game.rules.seats();
        const int winner = trickWinner(trick, game.trump);
        points[teamOf(winner)] += pointsIn(trick);
        int ace = -1, seven = -1;
        for (const auto played : trick) {
            if (played.card == game.trump * 10 + 9) ace = teamOf(played.seat);
            if (played.card == game.trump * 10 + 8) seven = teamOf(played.seat);
        }
        if (ace >= 0 && seven >= 0 && ace != seven) ++rela[ace];
        trick.clear();
        return winner;
    }

    int endgame(int seat, int us, int alpha, int beta) const {
        const auto& hand = hands[seat];
        if (hand.empty()) return finalValue(points, rela, us);
        const int lead = trick.empty() ? -1 : suit(trick.front().card);
        const bool follow = std::any_of(hand.begin(), hand.end(), [=](int card) { return suit(card) == lead; });
        const bool maximize = teamOf(seat) == us;
        int best = maximize ? std::numeric_limits<int>::min() : std::numeric_limits<int>::max();
        for (int card : hand) {
            if (follow && suit(card) != lead) continue;
            auto next = *this;
            const int nextSeat = next.play(seat, card);
            const int value = next.endgame(nextSeat, us, alpha, beta);
            if (maximize) {
                best = std::max(best, value);
                alpha = std::max(alpha, best);
            } else {
                best = std::min(best, value);
                beta = std::min(beta, best);
            }
            if (alpha >= beta) break;
        }
        return best;
    }
};

int rollout(const Game& game, int first, const Hands& hands, const Cards& seen, const Voids& voids,
            bool searchEndgame) {
    Simulation state{game, hands, seen, voids};
    const int us = teamOf(game.turn);
    int seat = state.play(game.turn, first);
    if (searchEndgame) {
        return state.endgame(seat, us, std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
    }
    while (!state.hands[seat].empty()) {
        const int card = mediumCard(state.hands[seat], seat, state.trick, game.trump,
                                    game.rules, state.seen, state.voids);
        seat = state.play(seat, card);
    }
    return finalValue(state.points, state.rela, us);
}

}

int botCard(const Game& game, Difficulty difficulty) {
    std::mt19937 random(0);
    return botCard(game, difficulty, random);
}

int botCard(const Game& game, Difficulty difficulty, std::mt19937& random) {
    if (game.phase != Phase::Play) return -1;
    Cards seen;
    Voids voids{};
    if (game.rules.size == TableSize::Six)
        for (int card = 0; card < 40; card += 10) seen.set(card);
    const std::size_t seats = game.rules.seats();
    for (std::size_t i = 0; i + seats <= game.played.size(); i += seats) {
        const auto first = game.played.begin() + i;
        remember({first, first + seats}, seen, voids);
    }
    remember(game.trick, seen, voids);
    if (difficulty == Difficulty::Easy) return easyCard(game, seen);
    const auto& hand = game.hands[game.turn];
    const int fallback = mediumCard(hand, game.turn, game.trick, game.trump, game.rules, seen, voids);
    std::vector<int> legal;
    for (int card : hand) if (game.legal(game.turn, card)) legal.push_back(card);
    if (legal.size() < 2) return fallback;

    std::array<int, 40> values{};
    const int samples = difficulty == Difficulty::Medium ? 8 :
        game.completed >= game.rules.handSize() - 3 ? 128 : 64;
    const bool searchEndgame = difficulty == Difficulty::Hard && game.completed >= game.rules.handSize() - 2;
    for (int i = 0; i < samples; ++i) {
        Hands sample;
        if (!sampleHands(game, seen, voids, random, sample)) return fallback;
        for (int card : legal) values[card] += rollout(game, card, sample, seen, voids, searchEndgame);
    }
    return *std::max_element(legal.begin(), legal.end(), [&](int a, int b) {
        if (values[a] != values[b]) return values[a] < values[b];
        return b == fallback && a != fallback;
    });
}

bool forcedSeven(const Game& game, int seat, int card) {
    if (game.trick.empty() || rank(card) != 8 || suit(card) != suit(game.trick.front().card) ||
        !game.legal(seat, card)) return false;
    const auto& hand = game.hands[seat];
    return std::count_if(hand.begin(), hand.end(), [card](int held) { return suit(held) == suit(card); }) == 1;
}

std::vector<int> sevenCaughtByAce(const Game& game) {
    std::vector<int> caught;
    if (game.phase != Phase::Trick) return caught;
    const auto winner = std::find_if(game.trick.begin(), game.trick.end(), [&](Play play) {
        return play.seat == game.winner;
    });
    if (winner == game.trick.end() || rank(winner->card) != 9) return caught;
    for (const auto play : game.trick)
        if (rank(play.card) == 8 && teamOf(play.seat) != teamOf(winner->seat)) caught.push_back(play.seat);
    return caught;
}

std::vector<BotQuip> botQuips(const Game& game) {
    if (game.phase != Phase::Result || game.points[0] == game.points[1]) return {};
    const int losingTeam = game.points[0] < game.points[1] ? 0 : 1;
    const int losingPoints = game.points[losingTeam];
    const auto lostTricks = game.captured[losingTeam].size() / game.rules.seats();
    std::vector<BotQuip> quips;
    if (losingPoints * 2 <= game.points[1 - losingTeam]) {
        quips.push_back({1 - losingTeam, "Conte indo e voltando pra vê se dá os pontos"});
    }
    if (losingPoints > 0 && lostTricks >= 1 && lostTricks <= 2) {
        quips.push_back({losingTeam, "Com uma mão dessas eu dou mesa limpa"});
    }
    return quips;
}

}
