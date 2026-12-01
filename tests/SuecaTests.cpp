#include "../src/ai/Bot.h"
#include "../src/ai/QuintoBot.h"
#include "../src/net/QuintoSession.h"
#include "../src/net/Session.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <numeric>
#include <thread>

using namespace sueca;

namespace {

void check(bool passed, const char* message) {
    if (passed) return;
    std::cerr << message << '\n';
    std::exit(1);
}

void rules() {
    check(trickWinner({{0, 8}, {1, 7}, {2, 19}, {3, 6}}, 3) == 0, "Sete vence rei");
    check(trickWinner({{2, 9}, {3, 7}, {0, 30}, {1, 6}}, 3) == 0, "Trunfo vence ás");
    check(std::accumulate(CardPoints.begin(), CardPoints.end(), 0) * 4 == 120, "120 pontos");

    Game game(42);
    game.start();
    const int cutter = (game.dealer + 1) % 4;
    check(!game.act(game.dealer, Action::Cut, 10), "Só o toco pode cortar");
    check(game.act(cutter, Action::Cut, 15), "Cortar");
    check(game.act(cutter, Action::Trump, 0), "Escolher trunfo");
    std::vector<int> cards;
    for (int seat = 0; seat < game.rules.seats(); ++seat) {
        const auto& hand = game.hands[seat];
        check(hand.size() == 10, "Dez cartas por assento");
        cards.insert(cards.end(), hand.begin(), hand.end());
    }
    std::sort(cards.begin(), cards.end());
    for (int i = 0; i < 40; ++i) check(cards[i] == i, "Baralho sem duplicatas");

    game.turn = 0;
    game.hands = {{{8}, {9,13}, {7}, {17}}};
    check(game.act(0, Action::Play, 8), "Puxar");
    check(!game.act(1, Action::Play, 13), "Assistir ao naipe");
    check(game.act(1, Action::Play, 9), "Ás de trunfo");
    check(game.act(2, Action::Play, 7), "Rei de trunfo");
    check(game.act(3, Action::Play, 17), "Descarte sem naipe");
    check(game.winner == 1 && game.scores[1].rela == 1, "Rela entre adversários");
    game.resolve();
    check(game.turn == 1 && game.captured[1].size() == 4, "Vencedor puxa e leva o monte");

    game.dealer = 1;
    game.points = {0,93};
    game.completed = 9;
    game.scores[0].counters = 3;
    game.phase = Phase::Trick;
    game.trick = {{1,8},{2,9},{3,15},{0,27}};
    game.winner = 1;
    game.resolve();
    check(game.points[1] == 120 && game.scores[1].limpa == 1, "Limpa por zero pontos");
    check(game.scores[1].toco == 1 && game.scores[0].counters == 0 && game.nextDealer == 3,
          "Quarto toco dá ficha e manda o baralho ao parceiro");
    check(game.act(0, Action::End) && game.act(1, Action::End) &&
          game.phase == Phase::Result, "Dois votos não encerram");
    check(game.act(2, Action::End) && game.phase == Phase::Closed, "Maioria encerra");

    for (unsigned seed = 0; seed < 24; ++seed) {
        Game simulated(seed);
        simulated.start();
        simulated.act(simulated.turn, Action::Cut, 20);
        simulated.act(simulated.turn, Action::Trump, seed % 4);
        for (int trick = 0; trick < 10; ++trick) {
            for (int play = 0; play < 4; ++play) {
                check(simulated.act(simulated.turn, Action::Play, botCard(simulated)), "Bot joga legalmente");
            }
            check(simulated.phase == Phase::Trick, "Vaza resolvida após quatro jogadas");
            simulated.resolve();
        }
        check(simulated.phase == Phase::Result && simulated.points[0] + simulated.points[1] == 120,
              "Partida completa de dez vazas");
    }
}

void quips() {
    Game game(1, TableSize::Six);
    game.phase = Phase::Result;
    game.points = {92, 28};
    game.captured[1].resize(12);
    auto lines = botQuips(game);
    check(lines.size() == 2, "As duas provocações aparecem quando ambas as condições valem");
    check(lines[0].team == 0 && std::string(lines[0].text) == "Conte indo e voltando pra vê se dá os pontos", "Frase da derrota");
    check(lines[1].team == 1 && std::string(lines[1].text) == "Com uma mão dessas eu dou mesa limpa", "Frase de quase limpa");
    std::swap(game.points[0], game.points[1]);
    std::swap(game.captured[0], game.captured[1]);
    const auto reversed = botQuips(game);
    check(reversed.size() == 2 && reversed[0].team == 1 && reversed[1].team == 0,
          "A fala sobre mesa limpa pertence à equipe perdedora em ambos os assentos");
    std::swap(game.captured[0], game.captured[1]);
    game.points = {80, 40};
    check(botQuips(game).size() == 2, "Dobrar para empatar ainda não vence");
    game.points = {120, 0};
    check(botQuips(game).size() == 1, "Uma limpa de verdade não dispara a segunda frase");
    game.points = {60, 60};
    check(botQuips(game).empty(), "Empate sem provocação");
}

void suecaBotDecisions() {
    Game game(72, TableSize::Six);
    game.start();
    game.act(game.turn, Action::Cut, 18);
    game.act(game.turn, Action::Trump, 2);
    for (int i = 0; i < game.rules.seats(); ++i)
        check(game.act(game.turn, Action::Play, botCard(game, Difficulty::Easy)), "Bot fácil joga legalmente");
    const auto publicTrick = game.trick;
    game.resolve();
    check(game.played.size() == publicTrick.size() && game.played.front().card == publicTrick.front().card,
          "A memória registra as vazas completas em ordem");
    const int seat = game.turn;
    auto differentHiddenHands = game;
    std::swap(differentHiddenHands.hands[(seat + 1) % 6], differentHiddenHands.hands[(seat + 2) % 6]);
    for (auto difficulty : {Difficulty::Medium, Difficulty::Hard}) {
        std::mt19937 first(79), second(79);
        const int card = botCard(game, difficulty, first);
        check(game.legal(seat, card) && card == botCard(differentHiddenHands, difficulty, second),
              "Bots avaliam cartas públicas e a própria mão sem consultar mãos escondidas");
    }

    game.phase = Phase::Play;
    game.turn = 1;
    game.hands[1] = {8, 12};
    game.trick = {{0, 9}};
    check(forcedSeven(game, 1, 8), "Sete seco é obrigatório ao assistir ao naipe");
    game.hands[1].push_back(5);
    check(!forcedSeven(game, 1, 8), "Outra carta do naipe permite guardar o sete");
    game.hands[1].pop_back();
    game.trick = {{0, 24}};
    check(!forcedSeven(game, 1, 8), "Descartar um sete seco é opcional");
    game.trick.clear();
    check(!forcedSeven(game, 1, 8), "Abrir com sete seco é opcional");

    game.phase = Phase::Trick;
    game.winner = 1;
    game.trick = {{0, 28}, {1, 29}, {2, 8}, {3, 18}, {4, 21}, {5, 31}};
    check(sevenCaughtByAce(game) == std::vector<int>{0, 2}, "Setes capturados pelo ás inimigo");
    game.winner = 4;
    check(sevenCaughtByAce(game).empty(), "Sem aviso quando a carta vencedora não é ás");
}

void sixPlayerRules() {
    Game game(42, TableSize::Six);
    game.start();
    const int cutter = (game.dealer + 1) % 6;
    check(game.rules.packetSize() == 3, "Pacotes de três");
    check(!game.act(cutter, Action::Cut, 36), "Corte limitado ao baralho de 36");
    check(game.act(cutter, Action::Cut, 35) && game.act(cutter, Action::Trump, 2), "Corte e trunfo no toco");
    std::vector<int> dealt;
    for (const auto& hand : game.hands) {
        check(hand.size() == 6, "Seis cartas por lugar");
        dealt.insert(dealt.end(), hand.begin(), hand.end());
    }
    std::sort(dealt.begin(), dealt.end());
    int index = 0;
    for (int card = 0; card < 40; ++card) {
        if (rank(card) != 0) check(dealt[index++] == card, "36 cartas únicas sem os dois");
    }
    for (int trick = 0; trick < 6; ++trick) {
        const int lead = game.turn;
        for (int play = 0; play < 6; ++play) {
            check(game.turn == (lead + play) % 6, "Rotação anti-horária em seis lugares");
            check(game.act(game.turn, Action::Play, botCard(game)), "Bot do trio joga legalmente");
        }
        check(game.phase == Phase::Trick && game.trick.size() == 6, "Seis cartas na vaza");
        game.resolve();
    }
    check(game.phase == Phase::Result && game.points[0] + game.points[1] == 120,
          "Seis vazas somam 120 pontos");
    for (int seat = 0; seat < 3; ++seat) check(game.act(seat, Action::End), "Voto registrado");
    check(game.phase == Phase::Result, "Três de seis não encerram a mesa");
    check(game.act(3, Action::End) && game.phase == Phase::Closed, "Quatro de seis encerram a mesa");

    const std::array<std::string, 16> allowed{
        "Giovanna", "Almir", "Luis", "Luis Felipe", "Tereza", "Biró", "Gabriel",
        "Rafael", "Daniel", "Henrique", "Baixinha", "Rosinha", "Kevilly", "Pedro", "Vilma", "Dedé"
    };
    Session offline(Mode::Offline, "Jogador", "", TableSize::Six);
    check(offline.canStart() && offline.configurableBot(1), "Modo offline abre na configuração");
    offline.setBotDifficulty(1, Difficulty::Hard);
    const auto selectedName = offline.botName(1);
    offline.start();
    check(offline.botDifficulty(1) == Difficulty::Hard && offline.state().names[1] == selectedName,
          "Configuração do bot é mantida ao iniciar");
    check(offline.sendChat("Olá, bots!"), "Chat aceita mensagens sem conexão");
    check(offline.chat().size() == 1 && offline.chat().back().sender == "Jogador" &&
          offline.chat().back().text == "Olá, bots!", "Mensagem offline aparece no histórico local");
    const auto& names = offline.state().names;
    for (auto name = names.begin() + 1; name != names.end(); ++name) {
        check(std::find(allowed.begin(), allowed.end(), *name) != allowed.end(), "Nome da lista");
        check(std::find(names.begin() + 1, name, *name) == name, "Bots sem nomes repetidos");
    }
}

void lan(TableSize size) {
    Session host(Mode::Host, "Anfitrião", "", size);
    const Rules rules{size};
    check(!host.failed(), "Anfitrião abriu TCP 45321");
    Discovery discovery;
    check(discovery.start(false), "Busca de mesas abriu socket UDP");
    const auto discover = [&](bool playing, int vacancies) {
        for (int attempt = 0; attempt < 10; ++attempt) {
            discovery.update(1.5f);
            host.update(0);
            discovery.update(0);
            for (const auto& table : discovery.tables()) {
                if (table.ip == "127.0.0.1" && table.playing == playing && table.vacancies == vacancies &&
                    table.host == "Anfitrião" && table.seats == rules.seats()) return true;
            }
        }
        return false;
    };
    check(discover(false, rules.seats() - 1), "Busca mostra o lobby com vagas");
    std::vector<std::unique_ptr<Session>> guests(rules.seats() - 1);
    for (int i = 0; i < rules.seats() - 1; ++i) {
        guests[i] = std::make_unique<Session>(Mode::Client, "Convidado " + std::to_string(i), "127.0.0.1");
    }
    const auto cycle = [&] {
        host.update(.1f);
        for (auto& guest : guests) if (guest) guest->update(.1f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    };
    for (int i = 0; i < 100; ++i) cycle();
    for (const auto& guest : guests) {
        check(!guest->failed() && guest->state().seat > 0 && guest->state().rules.size == size, "Cliente entrou e recebeu seu assento");
    }
    check(host.canStart() && !host.state().names[rules.seats() - 1].empty(), "Lobby completo");
    check(!host.sendChat("No lobby"), "Chat abre com a partida");
    host.start();
    for (int i = 0; i < 10; ++i) cycle();
    check(discover(true, 0), "Busca mostra mesa em jogo sem vagas");
    const std::string guestText = "Olá, \"turma\"!";
    check(!host.sendChat("  ") && !host.sendChat("uma\nlinha"), "Chat rejeita mensagens inválidas");
    check(!host.sendChat(std::string(ChatMessageLimit + 1, 'a')), "Chat limita o tamanho");
    check(host.sendChat("Bem-vindos!") && guests.back()->sendChat(guestText), "Chat nos dois sentidos");
    for (int i = 0; i < 30; ++i) cycle();
    check(host.chat().size() == 2 && host.chat().back().text == guestText, "Anfitrião recebeu a mensagem");
    for (const auto& guest : guests) {
        check(guest->chat().size() == 2 && guest->chat().front().sender == "Anfitrião" &&
              guest->chat().back().text == guestText &&
              guest->chat().back().sender == host.state().names[guests.back()->state().seat],
              "Todos recebem as mensagens na ordem e com o nome do assento");
    }
    const auto player = [&](int seat) -> Session& {
        if (seat == 0) return host;
        for (auto& guest : guests) if (guest && guest->state().seat == seat) return *guest;
        check(false, "Cliente do assento existe");
        return host;
    };
    const auto playUntilResult = [&] {
        for (int steps = 0; steps < 2000 && host.state().phase != Phase::Result; ++steps) {
            cycle();
            const auto& v = host.state();
            if (v.phase != Phase::Cut && v.phase != Phase::Trump && v.phase != Phase::Play) continue;
            if (v.turn != 0 && std::none_of(guests.begin(), guests.end(), [&](const auto& guest) {
                return guest && !guest->failed() && guest->state().seat == v.turn;
            })) continue;
            auto& active = player(v.turn);
            const auto& clientView = active.state();
            if (clientView.phase != v.phase || clientView.turn != v.turn ||
                clientView.completed != v.completed || clientView.trick.size() != v.trick.size()) continue;
            if (v.phase == Phase::Cut) active.submit(Action::Cut, 13);
            else if (v.phase == Phase::Trump) active.submit(Action::Trump, 2);
            else {
                check(!clientView.legalCards.empty(), "Jogador recebe jogadas válidas");
                active.submit(Action::Play, clientView.legalCards.front());
            }
        }
    };
    playUntilResult();
    for (int i = 0; i < 10; ++i) cycle();
    check(host.state().phase == Phase::Result, "Partida LAN completa");
    for (const auto& guest : guests) {
        const auto& v = guest->state();
        check(v.phase == Phase::Result && v.completed == rules.handSize() && v.points == host.state().points,
              "Resultado LAN sincronizado");
        check(v.hand.empty() && v.captured.size() <= static_cast<std::size_t>(rules.deckSize()),
              "Estado individual sincronizado");
        for (int team = 0; team < 2; ++team) {
            const auto& remote = v.scores[team];
            const auto& local = host.state().scores[team];
            check(remote.rela == local.rela && remote.toco == local.toco && remote.limpa == local.limpa,
                  "Fichas usadas pelos avisos são sincronizadas em todos os clientes");
        }
        if (v.seat % 2 == 0) check(v.captured == host.state().captured, "Parceiros consultam o mesmo monte");
        else for (int card : v.captured) {
            check(std::find(host.state().captured.begin(), host.state().captured.end(), card) ==
                  host.state().captured.end(), "Monte adversário permanece privado");
        }
    }

    for (int seat = 0; seat < rules.seats(); ++seat) player(seat).submit(Action::Continue);
    for (int i = 0; i < 100; ++i) cycle();
    check(host.state().round == 2 && host.state().phase == Phase::Cut, "Votos iniciam a partida seguinte");
    const int disconnected = guests[0]->state().seat;
    const auto originalName = host.state().names[disconnected];
    guests[0].reset();
    for (int i = 0; i < 60; ++i) cycle();
    check(host.state().names[disconnected] != originalName && !host.state().names[disconnected].empty(), "Desconexão é coberta por um bot");

    const int expelled = guests[1]->state().seat;
    guests[1]->kick(expelled);
    check(host.canKick(expelled) && !guests[1]->failed(), "Somente anfitrião pode expulsar");
    host.kick(expelled);
    for (int i = 0; i < 10; ++i) cycle();
    check(guests[1]->failed() && guests[1]->status().find("expulsou") != std::string::npos &&
          !host.canKick(expelled), "Expulsão avisa o convidado e devolve o assento a um bot");
    check(discover(true, 2), "Busca anuncia os lugares que os bots passaram a ocupar");

    guests[0] = std::make_unique<Session>(Mode::Client, "Reserva", "127.0.0.1");
    for (int i = 0; i < 100; ++i) cycle();
    check(!guests[0]->failed() && guests[0]->state().phase == Phase::Lobby &&
          guests[0]->status().find("reservado") != std::string::npos &&
          !guests[0]->sendChat("Ainda aguardando"), "Reserva aguarda sem acesso à partida em curso");
    int reservedSeat = -1;
    for (int seat = 1; seat < rules.seats(); ++seat) {
        if (host.guestName(seat) == "Reserva (aguardando)") reservedSeat = seat;
    }
    check(reservedSeat > 0 && host.state().names[reservedSeat] != "Reserva", "Bot mantém o assento durante a partida");
    check(discover(true, 1), "Lugar reservado não aparece entre as vagas");
    playUntilResult();
    check(host.state().phase == Phase::Result, "Bots completam a partida com reserva na fila");
    for (int i = 0; i < 10; ++i) cycle();
    host.submit(Action::Continue);
    for (std::size_t i = 2; i < guests.size(); ++i) guests[i]->submit(Action::Continue);
    for (int i = 0; i < 100; ++i) cycle();
    check(guests[0]->state().round == 3 && guests[0]->state().seat == reservedSeat &&
          host.state().names[reservedSeat] == "Reserva" && guests[0]->state().phase != Phase::Lobby,
          "Reserva assume o assento no início da próxima partida");
}

void quintoRules() {
    using QPhase = quinto::Phase;
    using QAction = quinto::Action;
    check(quinto::effectiveSuit(quinto::Espadia, 1) == 1 &&
          quinto::effectiveSuit(quinto::Basto, 2) == 2, "Espadia e Basto são trunfos fixos");
    for (int trump = 0; trump < 4; ++trump) {
        const int mania = trump * 10 + (trump == 0 || trump == 3 ? 0 : 8);
        check(quinto::strength(quinto::Espadia, trump) > quinto::strength(mania, trump) &&
              quinto::strength(mania, trump) > quinto::strength(quinto::Basto, trump) &&
              quinto::strength(quinto::Basto, trump) > quinto::strength(trump * 10 + 7, trump),
              "Hierarquia dos três trunfos maiores");
    }
    check(quinto::trickWinner({{0,28},{1,27},{2,26},{3,25},{4,17}}, 3) == 1,
          "Rei vence vaza de naipe comum");

    int ties = 0, payouts = 0, solos = 0, calls = 0;
    for (unsigned seed = 0; seed < 72; ++seed) {
        quinto::Game game(seed);
        game.start();
        for (int round = 0; round < 5; ++round) {
            auto v = game.view(0);
            const int previousPot = v.postoroca;
            const auto previousScores = v.scores;
            check(v.turn == (v.dealer + 1) % quinto::Seats, "Mão corta depois do Pé");
            check(!game.act(v.dealer, QAction::Cut, 12) && !game.act(v.turn, QAction::Cut, 40),
                  "Corte valida assento e posição");
            check(game.act(v.turn, QAction::Cut, 12), "Mão corta");
            std::array<int, 40> owners{};
            std::array<bool, 40> seen{};
            for (int seat = 0; seat < quinto::Seats; ++seat) {
                const auto hand = game.view(seat).hand;
                check(hand.size() == 8, "Quinto distribui oito cartas por jogador");
                for (int card : hand) {
                    check(!seen[card], "Cada carta é distribuída uma vez");
                    seen[card] = true;
                    owners[card] = seat;
                }
            }
            for (int step = 0; step < 90; ++step) {
                v = game.view(game.view(0).turn);
                if (v.phase == QPhase::Result) break;
                if (v.phase == QPhase::Trick) {
                    game.resolve();
                    continue;
                }
                auto decision = quinto::decide(v);
                if (v.phase == QPhase::Solo)
                    decision.action = seed % 3 == 0 ? QAction::Beat : QAction::Pass;
                if (v.phase == QPhase::Call) {
                    for (int card : v.hand) check(!game.act(v.seat, QAction::Call, card), "Não chama a própria carta");
                    if (v.seat != v.dealer || v.postoroca > 0)
                        check(!game.act(v.seat, QAction::Call, quinto::Espadia), "Chamada restrita da Espadia");
                }
                check(game.act(v.seat, decision.action, decision.value), "Bot usa ação legal do Quinto");
                if (v.phase == QPhase::Call) {
                    ++calls;
                    const int partner = owners[decision.value];
                    for (int viewer = 0; viewer < quinto::Seats; ++viewer) {
                        const auto opening = game.view(viewer);
                        check(opening.phase == QPhase::Play && opening.trick.empty(),
                              "A chamada define as equipes antes da primeira vaza");
                        for (int seat = 0; seat < quinto::Seats; ++seat) {
                            const auto expected = seat == partner || seat == v.seat ?
                                quinto::Allegiance::Attack : quinto::Allegiance::Defense;
                            check(opening.teams[seat] == expected, "Todos veem os dois times após a chamada");
                        }
                    }
                }
                if (v.phase == QPhase::Trump && v.solo) {
                    ++solos;
                    const auto opening = game.view(v.seat);
                    check(opening.turn == v.seat && !opening.legal.empty(), "Quem bate abre a primeira vaza");
                    for (int seat = 0; seat < quinto::Seats; ++seat)
                        check(opening.teams[seat] == (seat == v.seat ?
                              quinto::Allegiance::Attack : quinto::Allegiance::Defense),
                              "Batida revela a equipe de cada assento antes da primeira vaza");
                    for (int card : opening.legal)
                        check(quinto::effectiveSuit(card, opening.trump) == opening.trump, "Batida sai de trunfo");
                }
            }
            v = game.view(0);
            check(v.phase == QPhase::Result && v.completed == 8 &&
                  v.capturedCounts[0] + v.capturedCounts[1] == 40, "Oito vazas e quarenta cartas no resultado");
            check(std::accumulate(v.scores.begin(), v.scores.end(), v.postoroca) == 250,
                  "Saldos e postoroca conservam os 250 pontos");
            if (v.capturedCounts[0] == 20) {
                ++ties;
                check(v.postoroca == previousPot + 10, "Empate acumula dez pontos");
                for (int seat = 0; seat < quinto::Seats; ++seat) {
                    const int penalty = v.teams[seat] == quinto::Allegiance::Attack ? (v.solo ? 10 : 5) : 0;
                    check(v.scores[seat] == previousScores[seat] - penalty, "Só o ataque paga o empate");
                }
            } else {
                payouts += previousPot > 0;
                check(v.postoroca == 0, "Vitória distribui a postoroca");
                const bool attackWon = v.capturedCounts[0] > 20;
                const bool sweep = v.capturedCounts[0] % 40 == 0;
                const auto winningTeam = attackWon ? quinto::Allegiance::Attack : quinto::Allegiance::Defense;
                std::vector<int> winners;
                for (int seat = 0; seat < quinto::Seats; ++seat)
                    if (v.teams[seat] == winningTeam) winners.push_back(seat);
                std::array<int, quinto::Seats> bonus{};
                for (int seat : winners) bonus[seat] = previousPot / static_cast<int>(winners.size());
                int remainder = previousPot % static_cast<int>(winners.size());
                std::array<bool, quinto::Seats> extra{};
                for (int power = 13; power >= 0 && remainder; --power) {
                    for (int card = 0; card < 40 && remainder; ++card) {
                        const int seat = owners[card];
                        if (v.teams[seat] != winningTeam || extra[seat] ||
                            quinto::effectiveSuit(card, v.trump) != v.trump ||
                            quinto::strength(card, v.trump) != power) continue;
                        ++bonus[seat];
                        extra[seat] = true;
                        --remainder;
                    }
                }
                for (int seat : winners) {
                    if (remainder == 0) break;
                    if (extra[seat]) continue;
                    ++bonus[seat];
                    --remainder;
                }
                for (int seat = 0; seat < quinto::Seats; ++seat) {
                    int delta = sweep ? -6 : v.solo ? -5 : -3;
                    if (seat == v.caller) delta = v.solo ? (sweep ? 24 : 20) : (sweep ? 9 : 5);
                    else if (v.teams[seat] == quinto::Allegiance::Attack) delta = sweep ? 9 : 4;
                    check(v.scores[seat] == previousScores[seat] + (attackWon ? delta : -delta) + bonus[seat],
                          "Transferência da partida e resto da postoroca por trunfo");
                }
            }
            const auto vote = round == 4 ? QAction::End : QAction::Continue;
            check(game.act(0, vote) && !game.act(0, vote) && game.act(2, vote) && game.act(4, vote),
                  "Votos de três assentos distintos decidem");
            const auto next = game.view(0);
            if (round == 4) check(next.phase == QPhase::Closed, "Maioria encerra a mesa");
            else check(next.phase == QPhase::Cut && next.dealer == (v.dealer + 1) % quinto::Seats,
                       "Pé gira em sentido anti-horário");
        }
    }
    check(ties && payouts && solos && calls, "Simulação cobre empates, postoroca, solo e parceria");
}

void quintoOnline() {
    using QPhase = quinto::Phase;
    using QAction = quinto::Action;
    quinto::Session host(Mode::Host, "Anfitrião");
    auto guest = std::make_unique<quinto::Session>(Mode::Client, "Convidado", "127.0.0.1");
    check(!host.failed() && !guest->failed(), "Quinto abre a porta separada e conecta convidado");
    const auto cycle = [&] {
        host.update(1.f);
        if (guest) guest->update(.01f);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };
    for (int i = 0; i < 200 && guest->names()[1].empty(); ++i) cycle();
    check(guest->names()[1] == "Convidado" && guest->state().seat == 1, "Lobby Quinto atribui assento");
    host.start();
    for (int i = 0; i < 2000 && guest->state().phase != QPhase::Result; ++i) {
        cycle();
        for (quinto::Session* player : {&host, guest.get()}) {
            const auto& v = player->state();
            if (v.phase < QPhase::Cut || v.phase > QPhase::Play || v.turn != v.seat) continue;
            const auto decision = quinto::decide(v);
            player->act(decision.action, decision.value);
        }
    }
    check(host.state().phase == QPhase::Result && guest->state().phase == QPhase::Result &&
          guest->state().scores == host.state().scores && guest->state().capturedCounts == host.state().capturedCounts,
          "Mesa online com bots sincroniza resultado");
    const auto& local = host.state();
    const auto& remote = guest->state();
    if (local.teams[0] == remote.teams[1]) {
        check(local.captured == remote.captured, "A mesma equipe consulta o mesmo monte");
    } else {
        for (int card : remote.captured)
            check(std::find(local.captured.begin(), local.captured.end(), card) == local.captured.end(),
                  "O convidado recebe apenas o monte da própria equipe");
    }
    guest.reset();
    for (int i = 0; i < 100 && host.names()[1] == "Convidado"; ++i) cycle();
    const std::array<std::string, 8> pool{"Gabriel", "Daniel", "Baixinha", "Pedro", "Almir", "Tereza", "Biró", "Dedé"};
    for (int seat = 1; seat < quinto::Seats; ++seat) {
        const auto& bot = host.names()[seat];
        check(std::find(pool.begin(), pool.end(), bot) != pool.end(), "Bots do Quinto usam a lista sorteada");
        check(std::count(host.names().begin() + 1, host.names().end(), bot) == 1,
              "Os nomes dos bots são distintos, inclusive após desconexão");
    }
    host.act(QAction::End);
    for (int i = 0; i < 10; ++i) cycle();
    check(host.state().phase == QPhase::Closed, "Voto do anfitrião e dos bots encerra a mesa");
}

}

int main(int argc, char** argv) {
    rules();
    quips();
    suecaBotDecisions();
    sixPlayerRules();
    quintoRules();
    if (argc < 2 || std::string(argv[1]) != "--rules-only") {
        check(initializeNetwork(), "Rede inicializada");
        lan(TableSize::Four);
        lan(TableSize::Six);
        quintoOnline();
        shutdownNetwork();
    }
    std::cout << "Testes da Sueca e do Quinto concluídos.\n";
}
