#include "Game.h"
#include <algorithm>
#include <numeric>

namespace sueca {

int trickWinner(const std::vector<Play>& trick, int trump) {
    const int lead = suit(trick.front().card);
    const auto strength = [lead, trump](int card) {
        const int cardSuit = suit(card);
        return rank(card) + (cardSuit == trump ? 20 : cardSuit == lead ? 10 : 0);
    };
    return std::max_element(trick.begin(), trick.end(), [&](Play a, Play b) {
        return strength(a.card) < strength(b.card);
    })->seat;
}

void Game::start() {
    if (phase != Phase::Lobby) return;
    for (int card = 0; card < 40; ++card) {
        if (rules.size == TableSize::Four || rank(card) != 0) deck.push_back(card);
    }
    std::shuffle(deck.begin(), deck.end(), random);
    std::vector<int> candidates(rules.seats());
    std::iota(candidates.begin(), candidates.end(), 0);
    auto draw = deck.begin();
    while (candidates.size() > 1) {
        if (deck.end() - draw < static_cast<int>(candidates.size())) {
            std::shuffle(deck.begin(), deck.end(), random);
            draw = deck.begin();
        }
        int best = -1;
        std::vector<int> tied;
        for (int seat : candidates) {
            const int drawn = rank(*draw++);
            if (drawn > best) {
                tied.clear();
                best = drawn;
            }
            if (drawn == best) tied.push_back(seat);
        }
        candidates = std::move(tied);
    }
    dealer = candidates.front();
    prepare();
}

void Game::prepare() {
    ++round;
    turn = (dealer + 1) % rules.seats();
    trump = -1;
    winner = -1;
    relaTeam = -1;
    completed = 0;
    points = {};
    votes = {};
    captured = {};
    hands = {};
    trick.clear();
    played.clear();
    std::shuffle(deck.begin(), deck.end(), random);
    phase = Phase::Cut;
}

void Game::deal(int selectedTrump) {
    trump = selectedTrump;
    const int packetSize = rules.packetSize();
    for (int offset = 0; offset < rules.deckSize(); offset += packetSize) {
        const auto first = deck.begin() + offset;
        auto& hand = hands[(turn + offset / packetSize) % rules.seats()];
        hand.insert(hand.end(), first, first + packetSize);
    }
    for (auto& hand : hands) std::sort(hand.begin(), hand.end());
    phase = Phase::Play;
}

bool Game::legal(int seat, int card) const {
    if (phase != Phase::Play || seat < 0 || seat >= rules.seats() || seat != turn) return false;
    const auto& hand = hands[seat];
    if (std::find(hand.begin(), hand.end(), card) == hand.end()) return false;
    if (trick.empty()) return true;
    const int lead = suit(trick.front().card);
    return suit(card) == lead || std::none_of(hand.begin(), hand.end(), [lead](int c) {
        return suit(c) == lead;
    });
}

bool Game::act(int seat, Action action, int value) {
    if (seat < 0 || seat >= rules.seats()) return false;
    if (phase == Phase::Result && (action == Action::Continue || action == Action::End)) {
        votes[seat] = action == Action::End ? -1 : 1;
        const auto last = votes.begin() + rules.seats();
        if (std::count(votes.begin(), last, -1) >= rules.closingVotes()) {
            phase = Phase::Closed;
        } else if (std::find(votes.begin(), last, 0) == last) {
            dealer = nextDealer;
            prepare();
        }
        return true;
    }
    if (seat != turn) return false;
    if (phase == Phase::Cut && action == Action::Cut && value >= 1 && value < rules.deckSize()) {
        std::rotate(deck.begin(), deck.begin() + value, deck.end());
        phase = Phase::Trump;
        return true;
    }
    if (phase == Phase::Trump && action == Action::Trump && value >= 0 && value < 4) {
        deal(value);
        return true;
    }
    if (action != Action::Play || !legal(seat, value)) return false;
    auto& hand = hands[seat];
    hand.erase(std::find(hand.begin(), hand.end(), value));
    trick.push_back({seat, value});
    turn = (turn + 1) % rules.seats();
    if (trick.size() == static_cast<std::size_t>(rules.seats())) {
        winner = trickWinner(trick, trump);
        int ace = -1;
        int seven = -1;
        for (Play play : trick) {
            if (play.card == trump * 10 + 9) ace = teamOf(play.seat);
            if (play.card == trump * 10 + 8) seven = teamOf(play.seat);
        }
        relaTeam = ace >= 0 && seven >= 0 && ace != seven ? ace : -1;
        if (relaTeam >= 0) ++scores[relaTeam].rela;
        phase = Phase::Trick;
    }
    return true;
}

void Game::resolve() {
    if (phase != Phase::Trick) return;
    played.insert(played.end(), trick.begin(), trick.end());
    const int team = teamOf(winner);
    for (Play play : trick) {
        captured[team].push_back(play.card);
        points[team] += CardPoints[rank(play.card)];
    }
    turn = winner;
    ++completed;
    if (completed == rules.handSize()) finish();
    else {
        trick.clear();
        phase = Phase::Play;
    }
}

void Game::finish() {
    phase = Phase::Result;
    nextDealer = dealer;
    if (points[0] == points[1]) return;
    const int winningTeam = points[0] > points[1] ? 0 : 1;
    if (points[1 - winningTeam] == 0) ++scores[winningTeam].limpa;
    const int tocoTeam = teamOf((dealer + 1) % rules.seats());
    if (winningTeam == tocoTeam) {
        scores[tocoTeam].counters = 0;
        nextDealer = (dealer + 1) % rules.seats();
    } else if (++scores[tocoTeam].counters == 4) {
        scores[tocoTeam].counters = 0;
        ++scores[winningTeam].toco;
        nextDealer = (dealer + 2) % rules.seats();
    }
}

}
