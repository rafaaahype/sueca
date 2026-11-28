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
