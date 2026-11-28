#include "../src/ai/Bot.h"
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

    const std::array<std::string, 15> allowed{
        "Giovanna", "Almir", "Luis", "Luis Felipe", "Tereza", "Biró", "Gabriel",
        "Rafael", "Daniel", "Henrique", "Baixinha", "Rosinha", "Kevilly", "Pedro", "Vilma"
    };
    Session offline(Mode::Offline, "Jogador", "", TableSize::Six);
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
    for (int steps = 0; steps < 2000 && host.state().phase != Phase::Result; ++steps) {
        cycle();
        const auto& v = host.state();
        if (v.phase != Phase::Cut && v.phase != Phase::Trump && v.phase != Phase::Play) continue;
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
}

}

int main(int argc, char** argv) {
    rules();
    quips();
    sixPlayerRules();
    if (argc < 2 || std::string(argv[1]) != "--rules-only") {
        check(initializeNetwork(), "Rede inicializada");
        lan(TableSize::Four);
        lan(TableSize::Six);
        shutdownNetwork();
    }
    std::cout << "Testes da Sueca concluídos.\n";
}
