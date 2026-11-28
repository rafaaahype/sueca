#include "QuintoSession.h"
#include "../ai/QuintoBot.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace quinto {
namespace {

constexpr std::array<const char*, 8> BotNames{
    "Gabriel", "Daniel", "Baixinha", "Pedro", "Almir", "Tereza", "Biró", "Dedé"
};

bool validName(const std::string& name) {
    return name.size() <= 48 && name.find_first_not_of(' ') != std::string::npos &&
        std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; });
}

bool readRange(std::istream& in, int& value, int min, int max) {
    return (in >> value) && value >= min && value <= max;
}

std::string actionKey(const View& v) {
    std::ostringstream out;
    out << v.dealId << ':' << static_cast<int>(v.phase) << ':' << v.turn << ':' << v.completed << ':' << v.trick.size();
    return out.str();
}

std::string encode(const View& v, const std::array<std::string, Seats>& names) {
    std::ostringstream out;
    out << "QS1 " << static_cast<int>(v.phase) << ' ' << v.seat << ' ' << v.dealer << ' ' << v.turn
        << ' ' << v.trump << ' ' << v.called << ' ' << v.caller << ' ' << v.round << ' ' << v.dealId << ' ' << v.completed
        << ' ' << v.winner << ' ' << v.postoroca << ' ' << v.solo;
    for (int seat = 0; seat < Seats; ++seat) {
        out << ' ' << std::quoted(names[seat]) << ' ' << v.scores[seat] << ' ' << v.counts[seat]
            << ' ' << v.votes[seat] << ' ' << static_cast<int>(v.teams[seat]);
    }
    for (int count : v.capturedCounts) out << ' ' << count;
    for (const auto* cards : {&v.hand, &v.legal, &v.captured}) {
        out << ' ' << cards->size();
        for (int card : *cards) out << ' ' << card;
    }
    out << ' ' << v.trick.size();
    for (auto play : v.trick) out << ' ' << play.seat << ' ' << play.card;
    return out.str();
}

bool decode(std::istream& in, View& v, std::array<std::string, Seats>& names) {
    int phase;
    if (!readRange(in, phase, 0, static_cast<int>(Phase::Closed)) ||
        !readRange(in, v.seat, 0, Seats - 1) || !readRange(in, v.dealer, 0, Seats - 1) ||
        !readRange(in, v.turn, 0, Seats - 1) || !readRange(in, v.trump, -1, 3) ||
        !readRange(in, v.called, -1, 39) || !readRange(in, v.caller, -1, Seats - 1) ||
        !(in >> v.round >> v.dealId) || !readRange(in, v.completed, 0, 8) ||
        !readRange(in, v.winner, -1, Seats - 1) || !(in >> v.postoroca >> v.solo)) return false;
    v.phase = static_cast<Phase>(phase);
    for (int seat = 0; seat < Seats; ++seat) {
        int team;
        if (!(in >> std::quoted(names[seat]) >> v.scores[seat]) ||
            (!names[seat].empty() && !validName(names[seat])) ||
            !readRange(in, v.counts[seat], 0, 8) || !readRange(in, v.votes[seat], -1, 1) ||
            !readRange(in, team, 0, static_cast<int>(Allegiance::Defense))) return false;
        v.teams[seat] = static_cast<Allegiance>(team);
    }
    for (int& count : v.capturedCounts) if (!readRange(in, count, 0, 40)) return false;
    for (auto* cards : {&v.hand, &v.legal, &v.captured}) {
        int count;
        if (!readRange(in, count, 0, cards == &v.captured ? 40 : 8)) return false;
        for (int i = 0; i < count; ++i) {
            int card;
            const int max = cards == &v.legal && (v.phase == Phase::Trump || v.phase == Phase::Bid) ? 3 : 39;
            if (!readRange(in, card, 0, max)) return false;
            cards->push_back(card);
        }
    }
    int count;
    if (!readRange(in, count, 0, Seats)) return false;
    for (int i = 0; i < count; ++i) {
        sueca::Play play{};
        if (!readRange(in, play.seat, 0, Seats - 1) || !readRange(in, play.card, 0, 39)) return false;
        v.trick.push_back(play);
    }
    return (in >> std::ws).eof();
}

}

Session::Session(Mode selected, const std::string& name, const std::string& ip) : mode(selected) {
    const auto label = validName(name) ? name : "Jogador";
    if (mode == Mode::Client) {
        std::ostringstream hello;
        hello << "QH1 " << std::quoted(label);
        error = !server.connect(ip, Port) || !server.queue(hello.str());
        message = error ? "Não foi possível conectar." : "Conectando ao anfitrião…";
        return;
    }
    availableBotNames.assign(BotNames.begin(), BotNames.end());
    std::mt19937 random(std::random_device{}());
    std::shuffle(availableBotNames.begin(), availableBotNames.end(), random);
    players[0] = label;
    if (mode == Mode::Offline) start();
    else {
        error = !listener.listen(Port);
        if (error) message = "Não foi possível abrir a porta TCP 45322.";
    }
}

bool Session::canStart() const {
    return mode != Mode::Client && !error && current.phase == Phase::Lobby;
}

void Session::start() {
    if (!canStart()) return;
    listener.close();
    for (int seat = 1; seat < Seats; ++seat) {
        if (players[seat].empty()) assignBot(seat);
    }
    game.start();
    publish();
}

void Session::assignBot(int seat) {
    players[seat] = std::move(availableBotNames.back());
    availableBotNames.pop_back();
    bots[seat] = true;
}

bool Session::apply(int seat, Action action, int value) {
    if (!game.act(seat, action, value)) return false;
    timer = 0;
    return true;
}

void Session::act(Action action, int value) {
    if (error) return;
    if (mode == Mode::Client) {
        std::ostringstream out;
        out << "QA1 " << actionKey(current) << ' ' << static_cast<int>(action) << ' ' << value;
        server.queue(out.str());
    } else if (apply(0, action, value)) publish();
}

void Session::publish() {
    current = game.view(0);
    for (auto& peer : peers) {
        if (peer.seat < 0) continue;
        auto snapshot = encode(game.view(peer.seat), players);
        if (snapshot != peer.lastState && peer.socket.queue(snapshot)) peer.lastState = std::move(snapshot);
    }
}

void Session::updateHost(float seconds) {
    if (peers.size() < Seats - 1) {
        auto socket = listener.accept();
        if (socket.open()) peers.push_back({std::move(socket), -1, 0, {}});
    }
    for (auto& peer : peers) {
        peer.waiting += seconds;
        for (const auto& line : peer.socket.pump()) {
            std::istringstream in(line);
            std::string type;
            in >> type;
            if (peer.seat < 0) {
                auto free = std::find(players.begin() + 1, players.end(), "");
                std::string name;
                if (type != "QH1" || current.phase != Phase::Lobby || free == players.end() ||
                    !(in >> std::quoted(name)) || !validName(name) || !(in >> std::ws).eof()) {
                    peer.socket.close();
                    break;
                }
                peer.seat = static_cast<int>(free - players.begin());
                *free = name;
            } else if (type == "QA1") {
                std::string key;
                int action, value;
                const auto view = game.view(peer.seat);
                if ((in >> key) && key == actionKey(view) &&
                    readRange(in, action, 0, static_cast<int>(Action::End)) &&
                    (in >> value) && (in >> std::ws).eof()) apply(peer.seat, static_cast<Action>(action), value);
            }
        }
        if (peer.seat < 0 && peer.waiting > 8) peer.socket.close();
        if (!peer.socket.open() && peer.seat >= 0) {
            if (current.phase == Phase::Lobby) players[peer.seat].clear();
            else assignBot(peer.seat);
        }
    }
    peers.erase(std::remove_if(peers.begin(), peers.end(), [](const Peer& p) { return !p.socket.open(); }), peers.end());
}

void Session::updateClient(float seconds) {
    for (const auto& line : server.pump()) {
        std::istringstream in(line);
        std::string type;
        View view;
        std::array<std::string, Seats> names;
        if ((in >> type) && type == "QS1" && decode(in, view, names)) {
            current = std::move(view);
            players = std::move(names);
            message.clear();
        } else server.close();
    }
    waiting += seconds;
    if (!server.open() || (!message.empty() && waiting > 10)) {
        server.close();
        error = true;
        message = "Conexão com o anfitrião indisponível.";
    }
}

void Session::advance(float seconds) {
    timer += seconds;
    const auto view = game.view(0);
    if (view.phase == Phase::Trick && timer >= .85f) {
        game.resolve();
        timer = 0;
    } else if (view.phase == Phase::Result && timer >= .3f) {
        int humans = 0, votesCast = 0, endVotes = 0;
        for (int seat = 0; seat < Seats; ++seat) {
            if (bots[seat]) continue;
            ++humans;
            votesCast += view.votes[seat] != 0;
            endVotes += view.votes[seat] < 0;
        }
        if (votesCast != humans) return;
        for (int seat = 0; seat < Seats; ++seat) {
            if (bots[seat] && !view.votes[seat]) {
                apply(seat, endVotes > humans / 2 ? Action::End : Action::Continue, 0);
                break;
            }
        }
    } else if (view.phase >= Phase::Cut && view.phase <= Phase::Play &&
               bots[view.turn] && timer >= .32f) {
        const auto decision = decide(game.view(view.turn));
        apply(view.turn, decision.action, decision.value);
    }
}

void Session::update(float seconds) {
    if (error) return;
    if (mode == Mode::Client) {
        updateClient(seconds);
        return;
    }
    if (mode == Mode::Host) updateHost(seconds);
    advance(seconds);
    publish();
}

}
