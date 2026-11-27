#include "Bot.h"
#include <limits>

namespace sueca {

int botCard(const Game& game) {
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
        if (score > best) {
            selected = card;
            best = score;
        }
    }
    return selected;
}

}
