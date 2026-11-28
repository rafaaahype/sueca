#include "Quinto.h"

#include <algorithm>
#include <numeric>

namespace quinto {
namespace {

using sueca::rank;
using sueca::suit;

int next(int seat) { return (seat + 1) % Seats; }

int mania(int trump) { return trump * 10 + (trump == 0 || trump == 3 ? 0 : 8); }

bool special(int card, int trump) {
    return card == Espadia || card == Basto || card == mania(trump);
}

bool contains(const std::vector<int>& cards, int card) {
    return std::find(cards.begin(), cards.end(), card) != cards.end();
}

}

int effectiveSuit(int card, int trump) {
    return card == Espadia || card == Basto ? trump : suit(card);
}

int strength(int card, int trump) {
    constexpr std::array<int, 10> Ordinary{1,2,3,4,5,7,8,9,6,0};
    if (effectiveSuit(card, trump) != trump) return Ordinary[rank(card)];
    if (card == Espadia) return 13;
    if (card == mania(trump)) return 12;
    if (card == Basto) return 11;
    if (rank(card) == 9) return 10;
    return Ordinary[rank(card)];
}

int trickWinner(const std::vector<sueca::Play>& trick, int trump) {
    if (trick.empty()) return -1;
    const int lead = effectiveSuit(trick.front().card, trump);
    const auto score = [=](int card) {
        const int cardSuit = effectiveSuit(card, trump);
        return strength(card, trump) + (cardSuit == trump ? 40 : cardSuit == lead ? 20 : 0);
    };
    return std::max_element(trick.begin(), trick.end(), [&](auto first, auto second) {
        return score(first.card) < score(second.card);
    })->seat;
}

void Game::start() {
    if (phase != Phase::Lobby) return;
    dealer = std::uniform_int_distribution<int>(0, Seats - 1)(random);
    prepare();
}

void Game::prepare() {
    ++round;
    ++dealId;
    turn = next(dealer);
    trump = caller = called = partner = winner = -1;
    completed = 0;
    solo = false;
    votes = {};
    hands = {};
    piles = {};
    trick.clear();
    std::iota(deck.begin(), deck.end(), 0);
    std::shuffle(deck.begin(), deck.end(), random);
    phase = Phase::Cut;
}

void Game::deal(int cut) {
    std::rotate(deck.begin(), deck.begin() + cut, deck.end());
    for (int packet = 0; packet < 10; ++packet) {
        const int seat = (turn + packet) % Seats;
        auto first = deck.begin() + packet * 4;
        hands[seat].insert(hands[seat].end(), first, first + 4);
        for (auto card = first; card != first + 4; ++card) originalOwner[*card] = seat;
    }
    for (auto& hand : hands) std::sort(hand.begin(), hand.end());
    phase = Phase::Solo;
}

std::vector<int> Game::calls(int seat, int selectedSuit) const {
    std::vector<int> options;
    for (int cardSuit = 0; cardSuit < 4; ++cardSuit) {
        const int king = cardSuit * 10 + 7;
        if (cardSuit != selectedSuit && !contains(hands[seat], king)) options.push_back(king);
    }
    if (seat == dealer && postoroca == 0 && !contains(hands[seat], Espadia)) options.push_back(Espadia);
    return options;
}

std::vector<int> Game::trumps(int seat, bool beating) const {
    std::vector<int> options;
    for (int selectedSuit = 0; selectedSuit < 4; ++selectedSuit) {
        const bool valid = beating ? std::any_of(hands[seat].begin(), hands[seat].end(), [=](int card) {
            return effectiveSuit(card, selectedSuit) == selectedSuit;
        }) : !calls(seat, selectedSuit).empty();
        if (valid) options.push_back(selectedSuit);
    }
    return options;
}

bool Game::canChoose(int seat) const { return !trumps(seat, false).empty(); }

void Game::beginPlay() {
    phase = Phase::Play;
    turn = solo ? caller : next(dealer);
}

std::vector<int> Game::legalPlays(int seat) const {
    const auto& hand = hands[seat];
    const auto matches = [&](int card, int lead) { return effectiveSuit(card, trump) == lead; };
    std::vector<int> options;
    if (trick.empty()) {
        for (int card : hand) {
            if (solo && completed == 0 && !matches(card, trump)) continue;
            if (!attacking(seat) && matches(card, trump)) continue;
            options.push_back(card);
        }
        return options.empty() ? hand : options;
    }
    const int opening = trick.front().card;
    const int lead = effectiveSuit(opening, trump);
    for (int card : hand) if (matches(card, lead)) options.push_back(card);
    if (lead != trump) return options.empty() ? hand : options;
    if (std::any_of(options.begin(), options.end(), [&](int card) { return !special(card, trump); }))
        return options;

    std::vector<int> required;
    for (int card : options)
        if (strength(opening, trump) > strength(card, trump)) required.push_back(card);
    return required.empty() ? hand : required;
}

bool Game::act(int seat, Action action, int value) {
    if (seat < 0 || seat >= Seats) return false;
    if (phase == Phase::Result) {
        if (votes[seat] || (action != Action::Continue && action != Action::End)) return false;
        votes[seat] = action == Action::End ? -1 : 1;
        if (std::count(votes.begin(), votes.end(), -1) >= 3) phase = Phase::Closed;
        else if (std::count(votes.begin(), votes.end(), 1) >= 3) {
            dealer = next(dealer);
            prepare();
        }
        return true;
    }
    if (seat != turn) return false;
    switch (phase) {
        case Phase::Cut:
            if (action != Action::Cut || value < 1 || value >= 40) return false;
            deal(value);
            return true;
        case Phase::Solo:
        case Phase::Bid:
            if (action == Action::Pass) {
                if (phase == Phase::Bid && seat == dealer) {
                    if (canChoose(seat)) return false;
                    // A hand holding every king can leave the dealer without a legal call.
                    --round;
                    prepare();
                } else {
                    if (seat == dealer) phase = Phase::Bid;
                    turn = next(seat);
                }
                return true;
            }
            if (phase == Phase::Solo && action == Action::Beat) solo = true;
            else if (phase != Phase::Bid || action != Action::Choose || !canChoose(seat)) return false;
            caller = seat;
            phase = Phase::Trump;
            return true;
        case Phase::Trump:
            if (action != Action::Trump || !contains(trumps(seat, solo), value)) return false;
            trump = value;
            if (solo) beginPlay();
            else phase = Phase::Call;
            return true;
        case Phase::Call:
            if (action != Action::Call || !contains(calls(seat, trump), value)) return false;
            called = value;
            partner = originalOwner[called];
            beginPlay();
            return true;
        case Phase::Play: {
            if (action != Action::Play || !contains(legalPlays(seat), value)) return false;
            auto& hand = hands[seat];
            hand.erase(std::find(hand.begin(), hand.end(), value));
            trick.push_back({seat, value});
            if (trick.size() == Seats) {
                winner = quinto::trickWinner(trick, trump);
                phase = Phase::Trick;
            } else turn = next(seat);
            return true;
        }
        default:
            return false;
    }
}

void Game::resolve() {
    if (phase != Phase::Trick) return;
    auto& pile = piles[attacking(winner) ? 0 : 1];
    for (const auto play : trick) pile.push_back(play.card);
    trick.clear();
    ++completed;
    turn = winner;
    if (completed == 8) finish();
    else phase = Phase::Play;
}

void Game::finish() {
    phase = Phase::Result;
    if (piles[0].size() == piles[1].size()) {
        scores[caller] -= solo ? 10 : 5;
        if (!solo) scores[partner] -= 5;
        postoroca += 10;
        ++consecutiveTies;
        return;
    }

    const bool attackWon = piles[0].size() > piles[1].size();
    const bool sweep = piles[0].empty() || piles[1].empty();
    const int sign = attackWon ? 1 : -1;
    std::vector<int> winners;
    for (int seat = 0; seat < Seats; ++seat) {
        int transfer = sweep ? -6 : (solo ? -5 : -3);
        if (seat == caller) transfer = solo ? (sweep ? 24 : 20) : (sweep ? 9 : 5);
        if (seat == partner) transfer = sweep ? 9 : 4;
        scores[seat] += transfer * sign;
        if (attacking(seat) == attackWon) winners.push_back(seat);
    }
    std::array<int, Seats> bestTrump{};
    for (int card = 0; card < 40; ++card) {
        if (effectiveSuit(card, trump) != trump) continue;
        int& best = bestTrump[originalOwner[card]];
        best = std::max(best, strength(card, trump));
    }
    std::stable_sort(winners.begin(), winners.end(), [&](int a, int b) { return bestTrump[a] > bestTrump[b]; });
    const int count = static_cast<int>(winners.size());
    for (int i = 0; i < count; ++i) scores[winners[i]] += postoroca / count + (i < postoroca % count);
    postoroca = consecutiveTies = 0;
}

View Game::view(int seat) const {
    View v;
    v.phase = phase;
    v.seat = seat;
    v.dealer = dealer;
    v.turn = turn;
    v.trump = trump;
    v.called = called;
    v.caller = caller;
    v.round = round;
    v.dealId = dealId;
    v.completed = completed;
    v.winner = winner;
    v.postoroca = postoroca;
    v.solo = solo;
    v.scores = scores;
    v.votes = votes;
    v.hand = hands[seat];
    v.trick = trick;
    for (int other = 0; other < Seats; ++other) {
        v.counts[other] = static_cast<int>(hands[other].size());
        if (phase >= Phase::Play)
            v.teams[other] = attacking(other) ? Allegiance::Attack : Allegiance::Defense;
    }
    if (seat == turn) {
        if (phase == Phase::Play) v.legal = legalPlays(seat);
        if (phase == Phase::Bid || phase == Phase::Trump) v.legal = trumps(seat, solo);
        if (phase == Phase::Call) v.legal = calls(seat, trump);
    }
    if (phase >= Phase::Play) v.captured = piles[attacking(seat) ? 0 : 1];
    if (phase >= Phase::Result) {
        for (int team = 0; team < 2; ++team) v.capturedCounts[team] = static_cast<int>(piles[team].size());
    }
    return v;
}

}
