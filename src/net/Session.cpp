#include "Session.h"
#include "../ai/Bot.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace sueca {
namespace {

constexpr int Protocol = SuecaProtocol;
constexpr std::array<const char*, 16> BotNames{
    "Giovanna", "Almir", "Luis", "Luis Felipe", "Tereza", "Biró", "Gabriel",
    "Rafael", "Daniel", "Henrique", "Baixinha", "Rosinha", "Kevilly", "Pedro", "Vilma", "Dedé"
};

bool validText(const std::string& text, std::size_t limit) {
    return text.size() <= limit && text.find_first_not_of(' ') != std::string::npos &&
        std::none_of(text.begin(), text.end(), [](unsigned char c) { return c < 32 || c == 127; });
}

bool validName(const std::string& name) { return validText(name, 48); }

std::string encode(const View& v) {
    std::ostringstream out;
    out << "S " << Protocol << ' ' << v.rules.seats() << ' ' << static_cast<int>(v.phase) << ' ' << v.seat << ' '
        << v.dealer << ' ' << v.turn << ' ' << v.trump << ' ' << v.round << ' '
        << v.completed << ' ' << v.winner << ' ' << v.relaTeam;
    for (int team = 0; team < 2; ++team) {
        const auto& score = v.scores[team];
        out << ' ' << v.points[team] << ' ' << score.counters << ' ' << score.toco
            << ' ' << score.rela << ' ' << score.limpa;
    }
    for (int seat = 0; seat < v.rules.seats(); ++seat) {
        out << ' ' << std::quoted(v.names[seat]) << ' ' << v.counts[seat] << ' ' << v.votes[seat];
    }
    for (const auto* cards : {&v.hand, &v.legalCards, &v.captured}) {
        out << ' ' << cards->size();
        for (int card : *cards) out << ' ' << card;
    }
    out << ' ' << v.trick.size();
    for (Play play : v.trick) out << ' ' << play.seat << ' ' << play.card;
    return out.str();
}

bool readRange(std::istream& in, int& value, int min, int max) {
    return (in >> value) && value >= min && value <= max;
}

bool decode(std::istream& in, View& v) {
    int protocol, seats, phase;
    if (!readRange(in, protocol, Protocol, Protocol) ||
        !(in >> seats) || (seats != 4 && seats != 6)) return false;
    v.rules.size = static_cast<TableSize>(seats);
    if (!readRange(in, phase, 0, static_cast<int>(Phase::Closed)) ||
        !readRange(in, v.seat, 0, seats - 1) || !readRange(in, v.dealer, 0, seats - 1) ||
        !readRange(in, v.turn, 0, seats - 1) || !readRange(in, v.trump, -1, 3) ||
        !readRange(in, v.round, 0, 1000000) || !readRange(in, v.completed, 0, v.rules.handSize()) ||
        !readRange(in, v.winner, -1, seats - 1) || !readRange(in, v.relaTeam, -1, 1)) return false;
    v.phase = static_cast<Phase>(phase);
    for (int team = 0; team < 2; ++team) {
        auto& score = v.scores[team];
        if (!readRange(in, v.points[team], 0, 120) || !readRange(in, score.counters, 0, 3) ||
            !readRange(in, score.toco, 0, v.round) || !readRange(in, score.rela, 0, v.round) ||
            !readRange(in, score.limpa, 0, v.round)) return false;
    }
    for (int seat = 0; seat < v.rules.seats(); ++seat) {
        if (!(in >> std::quoted(v.names[seat])) ||
            (!v.names[seat].empty() && !validName(v.names[seat])) ||
            !readRange(in, v.counts[seat], 0, v.rules.handSize()) ||
            !readRange(in, v.votes[seat], -1, 1)) return false;
    }
    for (auto* cards : {&v.hand, &v.legalCards, &v.captured}) {
        int count;
        if (!readRange(in, count, 0, cards == &v.captured ? v.rules.deckSize() : v.rules.handSize())) return false;
        for (int i = 0; i < count; ++i) {
            int card;
            if (!readRange(in, card, 0, 39)) return false;
            cards->push_back(card);
        }
    }
    int count;
    if (!readRange(in, count, 0, seats)) return false;
    for (int i = 0; i < count; ++i) {
        Play play{};
        if (!readRange(in, play.seat, 0, seats - 1) || !readRange(in, play.card, 0, 39)) return false;
        v.trick.push_back(play);
    }
    if (v.phase == Phase::Trick && (v.winner < 0 || v.trick.size() != static_cast<std::size_t>(seats))) return false;
    if ((v.phase == Phase::Play || v.phase == Phase::Trick) && v.trump < 0) return false;
    return (in >> std::ws).eof();
}

}

Session::Session(Mode selected, const std::string& name, const std::string& ip, TableSize size)
    : mode(selected), game(std::random_device{}(), size) {
    difficulties.fill(Difficulty::Medium);
    if (mode != Mode::Client) {
        auto shuffled = BotNames;
        std::shuffle(shuffled.begin(), shuffled.end(), botRandom);
        std::copy_n(shuffled.begin(), game.rules.seats(), botNames.begin());
    }
    const std::string player = validName(name) ? name : "Jogador";
    names[0] = player;
    if (mode == Mode::Offline) {
        publish();
    } else if (mode == Mode::Host) {
        failure = !listener.listen(Port);
        if (failure) message = "Não foi possível abrir a porta TCP 45321.";
        else discovery.start(true);
        publish();
    } else {
        failure = !server.connect(ip, Port);
        if (failure) {
            message = "Não foi possível conectar. Confira o endereço IPv4.";
        } else {
            std::ostringstream hello;
            hello << "H " << Protocol << ' ' << std::quoted(player);
            server.queue(hello.str());
            message = "Conectando à mesa…";
        }
    }
}

bool Session::configurableBot(int seat) const {
    if (failure || mode == Mode::Client || seat < 1 || seat >= game.rules.seats()) return false;
    if (game.phase == Phase::Lobby) return !peers[seat].open() && names[seat].empty();
    return game.phase == Phase::Result && bots[seat] && reservations[seat].empty();
}

const std::string& Session::botName(int seat) const { return botNames[seat]; }

void Session::setBotDifficulty(int seat, Difficulty difficulty) {
    if (configurableBot(seat)) difficulties[seat] = difficulty;
}

bool Session::canStart() const {
    if (failure || mode == Mode::Client || game.phase != Phase::Lobby) return false;
    for (int seat = 1; seat < game.rules.seats(); ++seat) {
        if (peers[seat].open() && names[seat].empty()) return false;
    }
    return true;
}

void Session::start() {
    if (!canStart()) return;
    for (int seat = 1; seat < game.rules.seats(); ++seat) {
        if (names[seat].empty()) addBot(seat);
    }
    game.start();
    advanceClock();
    publish();
}

void Session::addBot(int seat) {
    names[seat] = botNames[seat];
    bots[seat] = true;
}

bool Session::canKick(int seat) const {
    return mode == Mode::Host && game.phase != Phase::Closed &&
        seat > 0 && seat < game.rules.seats() && peers[seat].open() &&
        ((!bots[seat] && !names[seat].empty()) || !reservations[seat].empty());
}

std::string Session::guestName(int seat) const {
    if (!canKick(seat)) return {};
    return reservations[seat].empty() ? names[seat] : reservations[seat] + " (aguardando)";
}

void Session::reject(Tcp& peer, const char* reason) {
    peer.queue(reason);
    peer.pump();
    peer.close();
}

void Session::kick(int seat) {
    if (!canKick(seat)) return;
    reject(peers[seat], "K");
    reservations[seat].clear();
    if (game.phase == Phase::Lobby) names[seat].clear();
    else if (!bots[seat]) {
        game.votes[seat] = 0;
        addBot(seat);
    }
    publish();
}

View Session::makeView(int seat) const {
    View v;
    v.rules = game.rules;
    v.phase = game.phase;
    v.seat = seat;
    v.dealer = game.dealer;
    v.turn = game.turn;
    v.trump = game.trump;
    v.round = game.round;
    v.completed = game.completed;
    v.winner = game.winner;
    v.relaTeam = game.relaTeam;
    v.points = game.points;
    v.scores = game.scores;
    v.names = names;
    v.votes = game.votes;
    v.hand = game.hands[seat];
    v.captured = game.captured[seat % 2];
    v.trick = game.trick;
    for (int i = 0; i < game.rules.seats(); ++i) v.counts[i] = static_cast<int>(game.hands[i].size());
    for (int card : v.hand) {
        if (game.legal(seat, card)) v.legalCards.push_back(card);
    }
    return v;
}

void Session::publish() {
    view = makeView(0);
    for (int seat = 1; seat < game.rules.seats(); ++seat) {
        if (peers[seat].open() && !bots[seat] && !names[seat].empty())
            peers[seat].queue(encode(makeView(seat)));
    }
}

void Session::advanceClock() {
    clock = game.phase == Phase::Trick ? 1.75f : 0.75f;
}

bool Session::apply(int seat, Action action, int value) {
    const bool forced = action == Action::Play && forcedSeven(game, seat, value);
    const auto previousPhase = game.phase;
    if (!game.act(seat, action, value)) return false;
    if (previousPhase == Phase::Result && game.phase != Phase::Result) {
        for (int guest = 1; guest < game.rules.seats(); ++guest) {
            if (reservations[guest].empty()) continue;
            if (peers[guest].open() && game.phase == Phase::Cut) {
                names[guest] = std::move(reservations[guest]);
                bots[guest] = false;
            } else if (peers[guest].open()) {
                reject(peers[guest], "X");
            }
            reservations[guest].clear();
        }
    }
    if (action == Action::Play) {
        botForcedSeven[seat] = bots[seat] && forced;
        if (game.phase == Phase::Trick) {
            for (int caught : sevenCaughtByAce(game)) {
                if (botForcedSeven[caught]) broadcastChat(caught, "Era seco");
            }
        }
    }
    if (game.phase == Phase::Result && seat == 0 && mode == Mode::Offline) {
        for (int bot = 1; bot < game.rules.seats() && game.phase == Phase::Result; ++bot) {
            game.act(bot, action);
        }
    }
    advanceClock();
    publish();
    return true;
}

void Session::submit(Action action, int value) {
    message.clear();
    if (mode != Mode::Client) {
        if (!apply(0, action, value)) {
            message = action == Action::Play ? "Você precisa assistir ao naipe, se tiver." : "Ação indisponível.";
        }
        return;
    }
    if (!receivedView || failure) return;
    std::ostringstream out;
    out << "A " << view.round << ' ' << static_cast<int>(view.phase) << ' ' << view.completed
        << ' ' << view.trick.size() << ' ' << static_cast<int>(action) << ' ' << value;
    server.queue(out.str());
}

bool Session::chatEnabled() const {
    return !failure && view.phase != Phase::Lobby;
}

bool Session::sendChat(const std::string& text) {
    if (!chatEnabled() || !validText(text, ChatMessageLimit)) return false;
    if (mode != Mode::Client) {
        broadcastChat(0, text);
        return true;
    }
    std::ostringstream out;
    out << "C " << std::quoted(text);
    return server.queue(out.str());
}

void Session::addChat(ChatMessage entry) {
    constexpr std::size_t HistoryLimit = 48;
    if (chatHistory.size() == HistoryLimit) chatHistory.pop_front();
    chatHistory.push_back(std::move(entry));
}

void Session::broadcastChat(int seat, const std::string& text) {
    ChatMessage entry{names[seat], text};
    if (mode == Mode::Host) {
        std::ostringstream out;
        out << "C " << std::quoted(entry.sender) << ' ' << std::quoted(entry.text);
        const std::string line = out.str();
        for (int guest = 1; guest < game.rules.seats(); ++guest) {
            if (peers[guest].open() && !bots[guest] && !names[guest].empty()) peers[guest].queue(line);
        }
    }
    addChat(std::move(entry));
}

void Session::announceBotQuips() {
    for (const auto& quip : botQuips(game)) {
        std::vector<int> speakers;
        for (int seat = quip.team; seat < game.rules.seats(); seat += 2) {
            const auto& name = names[seat];
            if (bots[seat] && (name == "Gabriel" || name == "Daniel" || name == "Henrique")) {
                speakers.push_back(seat);
            }
        }
        if (!speakers.empty()) {
            std::uniform_int_distribution<std::size_t> pick(0, speakers.size() - 1);
            broadcastChat(speakers[pick(botRandom)], quip.text);
        }
    }
}

void Session::chooseBotTrump(int seat) {
    constexpr int Hearts = 2;
    constexpr int Spades = 3;
    const auto& name = names[seat];
    const int trump = name == "Henrique" || name == "Pedro" ? Spades : (game.round + seat) % 4;

    if (name == "Pedro") {
        for (int other = 0; other < game.rules.seats(); ++other) {
            if (bots[other] && names[other] == "Luis") {
                if (std::bernoulli_distribution(0.5)(botRandom)) {
                    broadcastChat(other, "Vai mudar o trunfo?");
                    broadcastChat(seat, "Não");
                }
                break;
            }
        }
    }

    if (apply(seat, Action::Trump, trump) && name == "Gabriel" && trump == Hearts)
        broadcastChat(seat, "Copas me toca");
}

void Session::receive(int seat, const std::string& line) {
    std::istringstream in(line);
    char kind;
    if (!(in >> kind)) return;
    if (!reservations[seat].empty()) return;
    if (names[seat].empty() || bots[seat]) {
        int protocol;
        std::string name;
        if (kind != 'H' || !(in >> protocol >> std::quoted(name)) || protocol != Protocol ||
            !validName(name) || !(in >> std::ws).eof()) {
            peers[seat].close();
            return;
        }
        if (bots[seat]) {
            reservations[seat] = std::move(name);
            peers[seat].queue("W");
        } else {
            names[seat] = std::move(name);
            publish();
        }
        return;
    }
    if (kind == 'C') {
        std::string text;
        if (game.phase != Phase::Lobby && (in >> std::quoted(text)) &&
            (in >> std::ws).eof() && validText(text, ChatMessageLimit)) {
            broadcastChat(seat, text);
        }
        return;
    }
    int round, phase, completed, trickSize, action, value;
    if (kind != 'A' || !(in >> round >> phase >> completed >> trickSize) ||
        !readRange(in, action, 0, static_cast<int>(Action::End)) || !(in >> value) ||
        !(in >> std::ws).eof()) return;
    if (round != game.round || phase != static_cast<int>(game.phase) ||
        completed != game.completed || trickSize != static_cast<int>(game.trick.size())) return;
    if (!apply(seat, static_cast<Action>(action), value)) peers[seat].queue("E");
}

void Session::update(float elapsed) {
    if (failure) return;
    if (mode == Mode::Client) {
        waiting += elapsed;
        for (const auto& line : server.pump()) {
            std::istringstream in(line);
            char kind;
            if (!(in >> kind)) continue;
            View next;
            if (kind == 'S' && decode(in, next)) {
                view = std::move(next);
                receivedView = true;
                waitingForRound = false;
                message.clear();
            } else if (kind == 'W' && !receivedView) {
                waitingForRound = true;
                message = "Lugar reservado. Aguarde o início da próxima partida.";
            } else if (kind == 'K' || kind == 'X' || kind == 'F') {
                failure = true;
                server.close();
                message = kind == 'K' ? "O anfitrião expulsou você da mesa." :
                          kind == 'X' ? "A mesa foi encerrada." : "A mesa está sem vagas.";
                return;
            } else if (kind == 'C') {
                ChatMessage entry;
                if ((in >> std::quoted(entry.sender) >> std::quoted(entry.text)) && (in >> std::ws).eof() &&
                    validName(entry.sender) && validText(entry.text, ChatMessageLimit)) {
                    addChat(std::move(entry));
                }
            } else if (kind == 'E') {
                message = "Jogada recusada. Confira o naipe da vaza.";
            }
        }
        if (!server.open() || (!receivedView && !waitingForRound && waiting >= 8)) {
            failure = true;
            server.close();
            message = receivedView || waitingForRound ? "O anfitrião encerrou a conexão." :
                "Mesa indisponível. Confira o IP, a rede e a porta TCP 45321.";
        }
        return;
    }

    if (mode == Mode::Host) {
        int vacancies = 0;
        for (int seat = 1; seat < game.rules.seats(); ++seat) {
            if (game.phase == Phase::Closed || peers[seat].open() ||
                (!names[seat].empty() && !bots[seat])) continue;
            auto incoming = listener.accept();
            if (incoming.open()) {
                peers[seat] = std::move(incoming);
                peerWait[seat] = 0;
            } else {
                ++vacancies;
            }
        }
        if (vacancies == 0) {
            auto extra = listener.accept();
            if (extra.open()) reject(extra, game.phase == Phase::Closed ? "X" : "F");
        }
        const LanTable table{"", names[0], game.rules.seats(), vacancies, game.phase != Phase::Lobby};
        discovery.update(elapsed, game.phase == Phase::Closed ? nullptr : &table);
    }
    for (int seat = 1; seat < game.rules.seats(); ++seat) {
        for (const auto& line : peers[seat].pump()) {
            if (!peers[seat].open()) break;
            receive(seat, line);
        }
        if (peers[seat].open() && reservations[seat].empty() && (names[seat].empty() || bots[seat])) {
            peerWait[seat] += elapsed;
            if (peerWait[seat] >= 5) peers[seat].close();
        }
        if (!peers[seat].open()) reservations[seat].clear();
        if (mode == Mode::Host && !peers[seat].open() && !names[seat].empty() && !bots[seat]) {
            if (game.phase == Phase::Lobby) names[seat].clear();
            else addBot(seat);
            publish();
        }
    }

    clock -= elapsed;
    if (clock > 0) return;
    if (game.phase == Phase::Trick) {
        game.resolve();
        advanceClock();
        publish();
        if (game.phase == Phase::Result) announceBotQuips();
    } else if (game.phase == Phase::Result && mode == Mode::Host) {
        const bool everyHumanVoted = [&] {
            for (int seat = 0; seat < game.rules.seats(); ++seat) {
                if (!bots[seat] && game.votes[seat] == 0) return false;
            }
            return true;
        }();
        if (everyHumanVoted) {
            const bool allHumansWantEnd = std::count(game.votes.begin(), game.votes.end(), 1) == 0;
            for (int seat = 1; seat < game.rules.seats() && game.phase == Phase::Result; ++seat) {
                if (bots[seat] && game.votes[seat] == 0) {
                    apply(seat, allHumansWantEnd ? Action::End : Action::Continue, 0);
                }
            }
        }
    } else if (bots[game.turn]) {
        if (game.phase == Phase::Cut) apply(game.turn, Action::Cut, 19);
        else if (game.phase == Phase::Trump) chooseBotTrump(game.turn);
        else if (game.phase == Phase::Play) apply(game.turn, Action::Play, botCard(game, difficulties[game.turn], botRandom));
    }
}

}
