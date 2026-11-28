#include "App.h"

#include <algorithm>

namespace sueca {
namespace {


constexpr Color Panel{20,37,34,255};
constexpr Color Ivory{251,239,218,255};
constexpr Color Muted{171,194,179,255};
constexpr Color Gold{234,183,105,255};
constexpr Color Felt{25,84,66,255};
constexpr Color Ink{11,23,22,255};
constexpr Color AttackColor{111,213,243,255};
constexpr Color DefenseColor{255,166,138,255};

Color teamColor(quinto::Allegiance team) {
    if (team == quinto::Allegiance::Attack) return AttackColor;
    if (team == quinto::Allegiance::Defense) return DefenseColor;
    return Muted;
}
constexpr std::array<const char*, 4> Suits{"Paus", "Ouros", "Copas", "Espadas"};
constexpr std::array<Vector2, 5> TrickPositions{{{526,440},{650,391},{615,279},{443,279},{408,391}}};
constexpr std::array<Vector2, 5> SeatPositions{{{430,550},{771,389},{689,181},{297,181},{87,389}}};

bool has(const std::vector<int>& cards, int value) {
    return std::find(cards.begin(), cards.end(), value) != cards.end();
}

std::string callName(int card) {
    return card == quinto::Espadia ? "Espadia" : std::string("Rei de ") + Suits[suit(card)];
}

std::string prompt(const quinto::View& v) {
    switch (v.phase) {
        case quinto::Phase::Cut: return "Corte o baralho";
        case quinto::Phase::Solo: return "Quer bater e jogar sozinho?";
        case quinto::Phase::Bid: return "Quer definir o trunfo?";
        case quinto::Phase::Trump: return "Escolha o naipe de trunfo";
        case quinto::Phase::Call: return "Chame a carta do seu parceiro";
        case quinto::Phase::Play: return v.solo && v.completed == 0 && v.trick.empty() ?
            "Abra a primeira vaza com trunfo" : "Escolha uma carta";
        default: return {};
    }
}

}

void App::beginQuinto(Mode mode) {
    quintoSession = std::make_unique<quinto::Session>(mode, name, ip);
    prepareInvite(mode);
    screen = Screen::QuintoTable;
    focus = 0;
    cut = 20;
    showCaptured = false;
    std::fill(std::begin(handLift), std::end(handLift), 0.f);
}

void App::quintoMenu() {
    const bool online = screen == Screen::QuintoOnline;
    DrawRectangleGradientH(0, 0, 1280, 800, Ink, Felt);
    DrawEllipse(968, 400, 267, 292, Panel);
    DrawEllipseLines(968, 400, 251, 276, Gold);
    face(quinto::Basto, {792,270,160,233}, -22);
    face(30, {990,270,160,233}, 22);
    face(quinto::Espadia, {888,306,160,233});
    text("Quinto", 78, 81, 100, Ivory, true);
    text(online ? "Mesa online por IPv4" : "Cinco jogadores • 50 pontos por jogador", 82, 205, 23, Muted);
    if (!online) {
        field({82,305,494,52}, "Nome do jogador", name, 1);
        if (button({82,395,494,55}, "Jogar com 4 bots", true)) beginQuinto(Mode::Offline);
        if (button({82,466,494,55}, "Jogar online", false, networkReady)) {
            screen = Screen::QuintoOnline;
            focus = 0;
        }
        if (button({82,553,230,46}, "Voltar à Sueca")) leave();
    } else {
        if (button({82,287,494,54}, "Criar mesa online", true)) beginQuinto(Mode::Host);
        field({82,405,494,52}, "IPv4 do anfitrião", ip, 2);
        if (button({82,471,494,54}, "Entrar na mesa", false, !ip.empty())) beginQuinto(Mode::Client);
        text("Porta TCP automática · " + std::to_string(quinto::Port), 82, 542, 17, Muted);
        if (button({82,602,150,45}, "Voltar")) {
            screen = Screen::QuintoMenu;
            focus = 0;
        }
    }
}

void App::quintoControls(const quinto::View& v) {
    auto& session = *quintoSession;
    if (v.phase == quinto::Phase::Result) {
        if (v.votes[v.seat]) {
            text("Aguardando os demais votos", 363, 486, 20, Muted);
            return;
        }
        if (button({309,472,215,47}, "Continuar", true)) session.act(quinto::Action::Continue);
        if (button({538,472,215,47}, "Encerrar mesa")) session.act(quinto::Action::End);
        return;
    }
    if (v.phase == quinto::Phase::Closed || v.phase == quinto::Phase::Trick) return;
    if (v.turn != v.seat) {
        text("Vez de " + session.names()[v.turn], 348, 516, 20, Ivory, false, 390);
        return;
    }
    text(prompt(v), 348, 490, 22, Gold);
    if (v.phase == quinto::Phase::Cut) {
        if (button({348,523,50,43}, "-", false, cut > 1)) --cut;
        if (button({409,523,210,43}, "Cortar em " + std::to_string(cut), true)) session.act(quinto::Action::Cut, cut);
        if (button({630,523,50,43}, "+", false, cut < 39)) ++cut;
    } else if (v.phase == quinto::Phase::Solo || v.phase == quinto::Phase::Bid) {
        const bool solo = v.phase == quinto::Phase::Solo;
        const bool forced = !solo && v.seat == v.dealer;
        if (button({348,523,184,43}, solo ? "Bater" : "Escolher trunfo", true, solo || !v.legal.empty()))
            session.act(solo ? quinto::Action::Beat : quinto::Action::Choose);
        if (!forced || v.legal.empty()) {
            if (button({546,523,174,43}, forced ? "Redistribuir" : "Passar")) session.act(quinto::Action::Pass);
        }
    } else if (v.phase == quinto::Phase::Trump || v.phase == quinto::Phase::Call) {
        const bool trump = v.phase == quinto::Phase::Trump;
        for (std::size_t i = 0; i < v.legal.size(); ++i) {
            const int value = v.legal[i];
            if (button({211 + 160.0f * i,523,151,43}, trump ? Suits[value] : callName(value), true))
                session.act(trump ? quinto::Action::Trump : quinto::Action::Call, value);
        }
    }
}

void App::quintoTable() {
    auto& session = *quintoSession;
    // The view stays stable for this frame even if an immediate local action publishes a new one.
    const auto v = session.state();
    const auto names = session.names();
    DrawRectangleGradientH(0, 0, 1280, 800, Ink, Panel);
    text("Quinto", 48, 33, 51, Ivory, true);
    if (button({1091,42,139,43}, "Sair da mesa")) {
        leave();
        return;
    }
    if (session.failed() || v.phase == quinto::Phase::Lobby) {
        if (hosting && !session.failed()) {
            invitePanel(331, 150, 568, quinto::Port);
        } else {
            text(session.status(), 331, 172, 22, Muted, false, 568);
        }
        for (int seat = 0; seat < quinto::Seats; ++seat) {
            const int y = 302 + seat * 56;
            DrawRectangle(331, y, 568, 43, Panel);
            text(names[seat].empty() ? "Lugar disponível" : names[seat], 352, y + 10, 19, Ivory, false, 522);
        }
        if (button({331,594,568,53}, "Iniciar mesa", true, session.canStart())) session.start();
        text("Lugares livres são preenchidos por bots.", 331, 667, 18, Muted);
        return;
    }

    DrawEllipse(525, 367, 451, 261, Felt);
    DrawEllipseLines(525, 367, 449, 259, Gold);
    text("Partida " + std::to_string(v.round) + "   •   Vazas " + std::to_string(v.completed) + "/8",
         49, 98, 20, Muted);
    DrawRectangle(1000, 114, 230, 583, Panel);
    text("Placar", 1021, 134, 31, Ivory, true);
    for (int seat = 0; seat < quinto::Seats; ++seat) {
        const float y = 183 + seat * 41.0f;
        if (seat == v.seat) DrawRectangle(1009, static_cast<int>(y - 4), 211, 35, Felt);
        const auto team = v.teams[seat];
        if (team != quinto::Allegiance::Unknown) DrawCircle(1024, static_cast<int>(y + 9), 5, teamColor(team));
        text(names[seat], 1036, y, 17, Ivory, false, 108);
        text(std::to_string(v.scores[seat]), 1151, y, 17, Gold, false, 65);
    }
    text("Postoroca  " + std::to_string(v.postoroca), 1021, 401, 19, Gold);
    if (v.trump >= 0) text(std::string("Trunfo  ") + Suits[v.trump], 1021, 445, 18, Ivory);
    if (v.caller >= 0) text(std::string(v.solo ? "Bateu  " : "Escolheu  ") + names[v.caller],
                            1021, 477, 17, Muted, false, 190);
    if (v.called >= 0) text("Chamada  " + callName(v.called), 1021, 507, 16, Muted, false, 190);
    if (v.teams[v.seat] != quinto::Allegiance::Unknown) {
        DrawCircle(1024, 560, 5, AttackColor);
        text("Ataque", 1035, 550, 16, Ivory);
        DrawCircle(1126, 560, 5, DefenseColor);
        text("Defesa", 1137, 550, 16, Ivory);
    }
    if (button({1016,611,197,47}, showCaptured ? "Fechar monte" : "Ver meu monte", false,
               v.phase >= quinto::Phase::Play)) showCaptured = !showCaptured;

    if (v.phase == quinto::Phase::Result || v.phase == quinto::Phase::Closed) {
        const auto best = *std::max_element(v.scores.begin(), v.scores.end());
        std::string leaders;
        for (int seat = 0; seat < quinto::Seats; ++seat) {
            if (v.scores[seat] != best) continue;
            if (!leaders.empty()) leaders += ", ";
            leaders += names[seat];
        }
        const std::string result = v.capturedCounts[0] == v.capturedCounts[1] ? "Empate na partida" :
            v.capturedCounts[0] > v.capturedCounts[1] ? "Ataque venceu a partida" : "Defesa venceu a partida";
        text(v.phase == quinto::Phase::Closed ? "Mesa encerrada" : result, 306, 287, 42, Ivory, true, 480);
        text("Ataque " + std::to_string(v.capturedCounts[0]) + "  •  Defesa " +
             std::to_string(v.capturedCounts[1]) + " cartas", 309, 347, 22, Gold);
        if (v.phase == quinto::Phase::Closed)
            text("Maior saldo  " + leaders + " (" + std::to_string(best) + ")", 309, 390, 22, Ivory, false, 480);
    } else {
        for (int relative = 0; relative < quinto::Seats; ++relative) {
            const int seat = (v.seat + relative) % quinto::Seats;
            const auto pos = SeatPositions[relative];
            const bool active = v.phase == quinto::Phase::Trick ? v.winner == seat : v.turn == seat;
            const auto team = v.teams[seat];
            std::string label = names[seat];
            if (seat == v.dealer) label += " • Pé";
            else if (seat == (v.dealer + 1) % quinto::Seats) label += " • Mão";
            const float y = pos.y + (relative == 0 ? 39 : 0);
            const bool hasTeam = team != quinto::Allegiance::Unknown;
            const Rectangle nameplate{pos.x,y,191,34};
            DrawRectangleRounded(nameplate, .28f, 8, hasTeam ? teamColor(team) : active ? Gold : Panel);
            if (active && hasTeam)
                DrawRectangleRoundedLines({pos.x - 3,y - 3,197,40}, .28f, 8, Ivory);
            text(label, pos.x + 10, y + 7, 16, active || hasTeam ? Ink : Ivory, false, 168);
            if (relative != 0)
                for (int i = 0; i < v.counts[seat]; ++i) back({pos.x + 9 + i * 12.0f,y + 42,29,42});
        }
        for (auto play : v.trick) {
            const auto pos = TrickPositions[(play.seat - v.seat + quinto::Seats) % quinto::Seats];
            face(play.card, {pos.x - 33,pos.y - 40,65,94});
        }
    }

    if (showCaptured) {
        DrawRectangle(167, 224, 716, 307, Ink);
        text("Meu monte  •  " + std::to_string(v.captured.size()) + " cartas", 188, 237, 23, Gold);
        for (std::size_t i = 0; i < v.captured.size(); ++i)
            face(v.captured[i], {190 + (i % 10) * 68.f,271 + (i / 10) * 59.f,46,66});
        if (button({744,233,119,36}, "Fechar")) showCaptured = false;
        return;
    }

    quintoControls(v);
    const float start = 525 - static_cast<float>(v.hand.size()) * 49;
    for (std::size_t i = 0; i < v.hand.size(); ++i) {
        const int card = v.hand[i];
        const bool legal = v.phase == quinto::Phase::Play && v.turn == v.seat && has(v.legal, card);
        const Rectangle area{start + i * 98.f,632,87,126};
        const bool hover = legal && CheckCollisionPointRec(mouse, area);
        auto& lift = handLift[card];
        const float target = hover ? 12.f : 0.f;
        lift += (target - lift) * std::min(1.f, elapsed * 15.f);
        face(card, {area.x,area.y - lift,area.width,area.height},
             0, v.phase == quinto::Phase::Play && v.turn == v.seat && !legal ? Fade(WHITE, .5f) : WHITE);
        if (hover && clicked) session.act(quinto::Action::Play, card);
    }
}

}
