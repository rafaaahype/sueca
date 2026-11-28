#include "QuintoBot.h"
#include <algorithm>

namespace quinto {
namespace {

int trumpValue(const View& view, int trump) {
    int total = 0;
    for (int card : view.hand)
        if (effectiveSuit(card, trump) == trump) total += 3 + strength(card, trump);
    return total;
}

int bestTrump(const View& view, const std::vector<int>& suits) {
    return *std::max_element(suits.begin(), suits.end(), [&](int a, int b) {
        return trumpValue(view, a) < trumpValue(view, b);
    });
}

Decision play(const View& view) {
    const auto cost = [&](int card) {
        return strength(card, view.trump) + (effectiveSuit(card, view.trump) == view.trump ? 16 : 0);
    };
    auto choices = view.legal;
    std::stable_sort(choices.begin(), choices.end(), [&](int a, int b) { return cost(a) < cost(b); });
    if (view.trick.empty()) {
        if (view.completed == 0 && view.solo) return {Action::Play, choices.back()};
        for (auto candidate = choices.rbegin(); candidate != choices.rend(); ++candidate)
            if (effectiveSuit(*candidate, view.trump) != view.trump) return {Action::Play, *candidate};
        return {Action::Play, choices.back()};
    }
    const int leader = quinto::trickWinner(view.trick, view.trump);
    const auto team = view.teams[view.seat];
    if (team != Allegiance::Unknown && view.teams[leader] == team)
        return {Action::Play, choices.front()};
    auto trick = view.trick;
    trick.push_back({view.seat, 0});
    for (int card : choices) {
        trick.back().card = card;
        if (quinto::trickWinner(trick, view.trump) == view.seat) return {Action::Play, card};
    }
    return {Action::Play, choices.front()};
}

}

Decision decide(const View& view) {
    switch (view.phase) {
        case Phase::Cut: return {Action::Cut, 20};
        case Phase::Solo: return {trumpValue(view, bestTrump(view, {0,1,2,3})) >= 55 ? Action::Beat : Action::Pass};
        case Phase::Bid: {
            const bool choose = !view.legal.empty() &&
                (view.seat == view.dealer || trumpValue(view, bestTrump(view, view.legal)) >= 30);
            return {choose ? Action::Choose : Action::Pass};
        }
        case Phase::Trump: return {Action::Trump, bestTrump(view, view.legal)};
        case Phase::Call: return {Action::Call, view.legal.back()};
        case Phase::Play: return play(view);
        default: return {Action::Continue};
    }
}

}
