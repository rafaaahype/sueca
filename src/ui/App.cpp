#include "App.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace sueca {
namespace {

constexpr int Width = 1280;
constexpr int Height = 800;
constexpr int ChatFontSize = 19;
constexpr Color Ink{11,23,22,255};
constexpr Color Panel{20,37,34,255};
constexpr Color Line{63,86,76,255};
constexpr Color Ivory{251,239,218,255};
constexpr Color Muted{171,194,179,255};
constexpr Color Gold{234,183,105,255};
constexpr Color DarkGold{126,91,52,255};
constexpr Color Felt{25,84,66,255};
constexpr Color Error{249,157,145,255};
constexpr std::array<const char*,4> Suits{"Paus", "Ouros", "Copas", "Espadas"};
constexpr std::array<Vector2,4> FourSeats{{{602,688},{939,388},{602,143},{197,388}}};
constexpr std::array<Vector2,4> FourCenter{{{602,468},{686,378},{602,284},{518,378}}};

constexpr std::array<Vector2,6> SixSeats{{
    {602,688},{902,484},{902,260},{602,143},{302,260},{333,484}
}};
constexpr std::array<Vector2,6> SixCenter{{
    {602,484},{696,431},{696,322},{602,269},{508,322},{508,431}
}};

Vector2 seatPosition(Rules rules, int relative) {
    return rules.size == TableSize::Six ? SixSeats[relative] : FourSeats[relative];
}

Vector2 trickPosition(Rules rules, int relative) {
    return rules.size == TableSize::Six ? SixCenter[relative] : FourCenter[relative];
}

const char* teamLabel(Rules rules) {
    return rules.size == TableSize::Six ? "Trio" : "Dupla";
}

float interpolate(float a, float b, float amount) { return a + (b - a) * amount; }

void fill(Rectangle area, Color color, float roundness = .18f) {
    DrawRectangleRounded(area, roundness, 12, color);
}

void edge(Rectangle area, Color color, float roundness = .18f) {
    DrawRectangleRoundedLines(area, roundness, 12, color);
}

void felt(int x, int y, float w, float h) {
    DrawEllipse(x, y + 12, w + 8, h + 6, Fade(BLACK, .36f));
    DrawEllipse(x, y, w, h, Color{57,39,29,255});
    DrawEllipse(x, y - 2, w - 5, h - 5, DarkGold);
    DrawEllipse(x, y, w - 10, h - 10, Color{89,60,38,255});
    DrawEllipse(x, y, w - 18, h - 18, Color{15,52,43,255});
    for (int i = 0; i < 30; ++i) {
        Color green = ColorLerp(Color{17,62,50,255}, Felt, i / 29.0f);
        DrawEllipse(x, y, w - 24 - i * 4.3f, h - 24 - i * 3.0f, green);
    }
    DrawEllipseLines(x, y, w - 31, h - 31, Fade(Gold, .35f));
}

std::string clipped(std::string label, Font font, float size, float limit) {
    if (limit <= 0 || MeasureTextEx(font, label.c_str(), size, .3f).x <= limit) return label;
    do {
        std::size_t start = label.size() - 1;
        while (start > 0 && (static_cast<unsigned char>(label[start]) & 0xc0) == 0x80) --start;
        label.resize(start);
    } while (!label.empty() && MeasureTextEx(font, (label + "…").c_str(), size, .3f).x > limit);
    return label + "…";
}

std::vector<std::string> wrapChat(const std::string& message, Font font, float width, float firstWidth) {
    std::vector<std::string> rows;
    std::size_t start = 0;
    while (start < message.size()) {
        const float available = rows.empty() ? firstWidth : width;
        std::size_t end = start;
        std::size_t space = std::string::npos;
        while (end < message.size()) {
            int bytes = 0;
            GetCodepointNext(message.c_str() + end, &bytes);
            const auto next = end + std::max(1, bytes);
            const auto line = message.substr(start, next - start);
            if (end > start && MeasureTextEx(font, line.c_str(), ChatFontSize, .3f).x > available) break;
            if (message[end] == ' ') space = end;
            end = next;
        }
        if (end < message.size() && space != std::string::npos && space > start) end = space;
        rows.push_back(message.substr(start, end - start));
        start = message.find_first_not_of(' ', end);
    }
    return rows;
}

Font loadFont(const char* path, int pixelSize = 64) {
    std::vector<int> codepoints;
    for (int cp = 32; cp <= 126; ++cp) codepoints.push_back(cp);
    for (int cp = 160; cp <= 255; ++cp) codepoints.push_back(cp);
    for (int cp : {0x2022, 0x2026}) codepoints.push_back(cp);
    Font font = LoadFontEx(path, pixelSize, codepoints.data(), static_cast<int>(codepoints.size()));
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}

}

App::App() {
    networkReady = initializeNetwork();
    canvas = LoadRenderTexture(Width, Height);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    const auto assets = std::filesystem::path(GetApplicationDirectory()) / "assets";
    regular = loadFont((assets / "fonts/NotoSans-Regular.ttf").string().c_str());
    chatFont = loadFont((assets / "fonts/NotoSans-Regular.ttf").string().c_str(), ChatFontSize);
    display = loadFont((assets / "fonts/NotoSerif-Bold.ttf").string().c_str());
    for (int card = 0; card < 40; ++card) {
        const std::string filename = std::string(1, "23456QJK7A"[rank(card)]) + "CDHS"[suit(card)] + ".png";
        cards[card] = LoadTexture((assets / "cards" / filename).string().c_str());
        SetTextureFilter(cards[card], TEXTURE_FILTER_BILINEAR);
    }
}

App::~App() {
    session.reset();
    quintoSession.reset();
    discovery.close();
    if (networkReady) shutdownNetwork();
    for (auto texture : cards) if (texture.id) UnloadTexture(texture);
    if (regular.texture.id != GetFontDefault().texture.id) UnloadFont(regular);
    if (chatFont.texture.id != GetFontDefault().texture.id) UnloadFont(chatFont);
    if (display.texture.id != GetFontDefault().texture.id) UnloadFont(display);
    UnloadRenderTexture(canvas);
}

void App::text(const std::string& value, float x, float y, float size, Color color,
               bool serif, float width) const {
    const Font font = serif ? display : regular;
    const std::string label = clipped(value, font, size, width);
    DrawTextEx(font, label.c_str(), {x,y}, size, .3f, color);
}

bool App::button(Rectangle area, const std::string& label, bool primary, bool enabled) {
    const bool hover = enabled && CheckCollisionPointRec(mouse, area);
    const Color base = primary ? Gold : Panel;
    fill(area, enabled ? (hover ? ColorLerp(base, WHITE, .13f) : base) : Ink);
    edge(area, primary && enabled ? Gold : Line);
    const float labelWidth = MeasureTextEx(regular, label.c_str(), 19, .3f).x;
    text(label, area.x + std::max(10.0f, (area.width - labelWidth) / 2),
         area.y + (area.height - 19) / 2, 19, !enabled ? Muted : primary ? Ink : Ivory,
         false, area.width - 20);
    return hover && clicked;
}

void App::field(Rectangle area, const char* label, std::string& value, int id) {
    text(label, area.x, area.y - 26, 16, Muted);
    fill(area, Ink);
    edge(area, focus == id ? Gold : Line);
    if (clicked && CheckCollisionPointRec(mouse, area)) focus = id;
    if (focus == id) {
        if (id == 2 && IsKeyPressed(KEY_V) &&
            (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
             IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER))) {
            const char* clipboard = GetClipboardText();
            const std::string address = clipboard ? clipboard : "";
            if (!address.empty() && address.size() <= 15 &&
                address.find_first_not_of("0123456789.") == std::string::npos) {
                value = address;
            }
        }
        for (int code = GetCharPressed(); code > 0; code = GetCharPressed()) {
            if (id == 1 && ((code >= 32 && code <= 126) || (code >= 160 && code <= 255)) && value.size() < 32) {
                int bytes = 0;
                const char* encoded = CodepointToUTF8(code, &bytes);
                value.append(encoded, bytes);
            } else if (id == 2 && ((code >= '0' && code <= '9') || code == '.') && value.size() < 15) {
                value.push_back(static_cast<char>(code));
            }
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !value.empty()) {
            std::size_t start = value.size() - 1;
            while (start > 0 && (static_cast<unsigned char>(value[start]) & 0xc0) == 0x80) --start;
            value.resize(start);
        }
    }
    const std::string placeholder = id == 1 ? "Jogador" : "Ex.: 192.168.1.20";
    text(value.empty() ? placeholder : value, area.x + 16, area.y + 14, 20,
         value.empty() ? Muted : Ivory, false, area.width - 32);
}

void App::face(int card, Rectangle area, float rotation, Color tint) const {
    const Texture2D texture = cards[card];
    if (!texture.id) {
        fill(area, Ivory);
        text(std::string(1, "23456QJK7A"[rank(card)]) + "CDHS"[suit(card)], area.x + 6,
             area.y + 5, 18, Ink);
        return;
    }
    const Vector2 origin{area.width / 2, area.height / 2};
    area.x += origin.x;
    area.y += origin.y;
    DrawTexturePro(texture, {0,0,static_cast<float>(texture.width),static_cast<float>(texture.height)},
                   area, origin, rotation, tint);
}

void App::back(Rectangle area, float rotation) const {
    const Vector2 origin{area.width / 2, area.height / 2};
    area.x += origin.x;
    area.y += origin.y;
    DrawRectanglePro(area, origin, rotation, Ivory);
    Rectangle inside{area.x, area.y, area.width - 4, area.height - 4};
    DrawRectanglePro(inside, {inside.width / 2, inside.height / 2}, rotation, Color{109,48,44,255});
    DrawPoly({area.x, area.y}, 4, std::min(area.width, area.height) * .24f, rotation, Gold);
    DrawPoly({area.x, area.y}, 4, std::min(area.width, area.height) * .15f, rotation, Color{109,48,44,255});
}

void App::beginSession(Mode mode, const std::string& address) {
    session = std::make_unique<Session>(mode, name, address, tableSize);
    discovery.close();
    managingGuests = false;
    prepareInvite(mode);
    chatDraft.clear();
    chatFocused = false;
    chatScroll = 0;
    previousScores = {};
    notices.clear();
    noticeTime = 0;
    screen = Screen::Table;
    focus = 0;
    cut = 19;
    showCaptured = false;
    animatedCards.fill(-1);
    trickProgress.fill(0);
    std::fill(std::begin(handLift), std::end(handLift), 0.0f);
}

void App::prepareInvite(Mode mode) {
    configuringBots = false;
    hosting = mode == Mode::Host;
    inviteAddresses = hosting ? localIpv4Addresses() : std::vector<std::string>{};
    inviteAddress = 0;
    inviteCopied = false;
}

void App::invitePanel(float x, float y, float width, unsigned short port) {
    fill({x, y, width, 132}, Ink, .08f);
    const std::string portLabel = "Porta TCP " + std::to_string(port);
    text("Compartilhe com quem vai entrar", x + 14, y + 10, 18, Gold);
    text(portLabel, x + width - 154, y + 10, 18, Ivory);

    if (inviteAddresses.empty()) {
        text("Nenhum IPv4 de rede encontrado", x + 14, y + 45, 19, Muted);
    } else {
        const auto& address = inviteAddresses[inviteAddress];
        text("IPv4  " + address, x + 14, y + 45, 22, Ivory);
        if (inviteAddresses.size() > 1 &&
            button({x + width - 290, y + 36, 150, 36}, "Próximo IP")) {
            inviteAddress = (inviteAddress + 1) % inviteAddresses.size();
            inviteCopied = false;
        }
        if (button({x + width - 132, y + 36, 118, 36}, inviteCopied ? "Copiado" : "Copiar IP")) {
            SetClipboardText(inviteAddresses[inviteAddress].c_str());
            inviteCopied = true;
        }
    }
    text("Na mesma rede ou VPN, use o IPv4 da rede compartilhada.",
         x + 14, y + 82, 16, Muted, false, width - 28);
    text("Internet: use o IPv4 público e encaminhe a porta TCP.",
         x + 14, y + 104, 16, Muted, false, width - 28);
}

void App::leave() {
    session.reset();
    quintoSession.reset();
    discovery.close();
    screen = Screen::Menu;
    focus = 0;
}

void App::chooseSize(float y) {
    text("Lugares na mesa", 78, y - 25, 16, Muted);
    if (button({78,y,249,44}, "4 jogadores", tableSize == TableSize::Four)) tableSize = TableSize::Four;
    if (button({340,y,249,44}, "6 jogadores", tableSize == TableSize::Six)) tableSize = TableSize::Six;
}

void App::menu() {
    const bool lan = screen == Screen::Lan;
    DrawRectangleGradientH(0, 0, Width, Height, Ink, Color{14,48,39,255});
    if (!lan) {
        felt(1005, 403, 282, 312);
        DrawLineEx({1005,184},{1005,621}, 1, Fade(Gold,.4f));
        DrawLineEx({786,403},{1224,403}, 1, Fade(Gold,.4f));
        DrawCircleLines(1005, 403, 173, Fade(Gold, .38f));
        face(39, {847,286,172,250}, -18);
        face(28, {1001,275,172,250}, 16);
        face(6, {927,322,172,250}, -4);
    }
    DrawRectangle(73, 75, 45, 3, Gold);
    text(lan ? "Jogo em rede" : "Sueca", 72, 94, lan ? 57 : 110, Ivory, true);
    text(lan ? "Conecte-se pela rede local, Radmin ou ZeroTier." :
         "Sueca regional para quatro ou seis jogadores", 78, lan ? 179 : 224, 22, Muted);

    if (!lan) {
        field({78,306,511,53}, "Nome do jogador", name, 1);
        chooseSize(409);
        if (button({78,480,511,57}, "Jogar com bots", true)) beginSession(Mode::Offline);
        if (button({78,553,511,57}, "Jogar com pessoas", false, networkReady)) {
            screen = Screen::Lan;
            discovery.start(false);
            lanPage = 0;
            focus = 0;
        }
        if (button({78,635,511,56}, "Quinto · 5 jogadores")) {
            screen = Screen::QuintoMenu;
            focus = 0;
        }
    } else {
        chooseSize(257);
        if (button({78,319,511,55}, "Criar mesa LAN", true)) {
            beginSession(Mode::Host);
            return;
        }
        field({78,454,511,53}, "IPv4 do anfitrião", ip, 2);
        if (button({78,523,511,55}, "Entrar pelo IP", false, !ip.empty())) {
            beginSession(Mode::Client, ip);
            return;
        }
        if (button({78,598,150,45}, "Voltar")) { leave(); return; }
        text("Porta TCP automática · " + std::to_string(Port), 78, 667, 16, Muted);
        lanTables();
    }
}

void App::lanTables() {
    constexpr std::size_t PageSize = 6;
    const auto& tables = discovery.tables();
    fill({645,224,557,470}, Panel, .06f);
    text("Mesas na rede local", 668, 246, 31, Ivory, true);
    if (tables.empty()) {
        text("Nenhuma mesa encontrada.", 668, 308, 19, Muted);
        return;
    }
    const auto lastPage = (tables.size() - 1) / PageSize;
    lanPage = std::min(lanPage, lastPage);
    const auto first = lanPage * PageSize;
    for (std::size_t i = first; i < std::min(first + PageSize, tables.size()); ++i) {
        const auto& entry = tables[i];
        const float y = 296 + 55.f * (i - first);
        fill({666,y,515,50}, Ink);
        text(entry.host, 678, y + 3, 18, Ivory, false, 322);
        const auto details = std::to_string(entry.seats) + " lugares · " +
            std::to_string(entry.vacancies) + (entry.vacancies == 1 ? " vaga · " : " vagas · ") +
            (entry.playing ? "Em jogo" : "Lobby");
        text(details, 678, y + 26, 15, Muted);
        if (button({1009,y + 6,160,38}, entry.playing ? "Reservar lugar" : "Entrar",
                   true, entry.vacancies > 0)) {
            beginSession(Mode::Client, entry.ip);
            return;
        }
    }
    if (lastPage > 0) {
        if (button({666,639,130,38}, "Anterior", false, lanPage > 0)) --lanPage;
        if (button({1051,639,130,38}, "Próxima", false, lanPage < lastPage)) ++lanPage;
    }
}

void App::botDifficultyButtons(int seat, float y) {
    constexpr std::array<const char*, 3> levels{"Fácil", "Médio", "Difícil"};
    for (std::size_t i = 0; i < levels.size(); ++i) {
        const auto level = static_cast<Difficulty>(i);
        if (button({647 + 86.f * i,y,81,36}, levels[i], session->botDifficulty(seat) == level))
            session->setBotDifficulty(seat, level);
    }
}

void App::lobby() {
    const View& v = session->state();
    const bool offline = !hosting && session->canStart();
    fill({330,92,620,636}, Panel, .06f);
    edge({330,92,620,636}, Line, .06f);
    const bool connectionStatus = session->failed() || (!offline && !hosting && !session->status().empty());
    text(offline ? "Configurar bots" : connectionStatus ? "Mesa LAN" :
         "Mesa LAN · " + std::to_string(v.rules.seats()) + " lugares",
         372, 131, 46, Ivory, true);
    if (hosting && !session->failed()) {
        invitePanel(372, 210, 536, Port);
    } else {
        text(offline ? "Escolha a dificuldade de cada bot." : session->status(),
             372, 210, 18, session->failed() ? Error : Muted, false, 536);
    }
    if (connectionStatus) {
        if (button({372,620,536,48}, "Voltar às mesas")) {
            session.reset();
            discovery.start(false);
            screen = Screen::Lan;
            focus = 0;
        }
        return;
    }
    for (int i = 0; i < v.rules.seats(); ++i) {
        const float y = (offline ? 267.f : 360.f) + i * 42;
        fill({372,y,536,36}, Ink);
        text(std::string(teamLabel(v.rules)) + " " + std::to_string(teamOf(i) + 1), 390, y + 8, 16, Gold);
        const bool bot = session->configurableBot(i);
        const auto label = bot ? session->botName(i) : v.names[i].empty() ? "Lugar disponível" : v.names[i];
        const bool guest = session->canKick(i);
        text(label, 490, y + 7, 18, v.names[i].empty() ? Muted : Ivory, false, bot || guest ? 148 : 370);
        if (bot) botDifficultyButtons(i, y);
        if (guest && button({787,y,121,36}, "Expulsar")) session->kick(i);
    }
    if (button({372,620,255,48}, "Iniciar mesa", true, session->canStart())) session->start();
    if (button({643,620,265,48}, "Voltar ao menu")) { leave(); return; }
    if (hosting) text("Lugares livres são preenchidos por bots ao iniciar.", 372, 688, 16, Muted);
}

void App::manageGuests() {
    fill({330,166,620,450}, Panel, .06f);
    edge({330,166,620,450}, Gold, .06f);
    text("Jogadores e reservas", 365, 194, 34, Ivory, true);
    float y = 253;
    for (int seat = 1; seat < session->state().rules.seats(); ++seat) {
        if (!session->canKick(seat)) continue;
        text(session->guestName(seat), 365, y + 8, 19, Ivory, false, 390);
        if (button({778,y,136,38}, "Expulsar")) session->kick(seat);
        y += 48;
    }
    if (y == 253) text("Nenhum convidado conectado.", 365, y, 19, Muted);
    if (button({365,550,549,42}, "Voltar ao jogo")) managingGuests = false;
}

void App::botSettings() {
    fill({330,166,620,450}, Panel, .06f);
    edge({330,166,620,450}, Gold, .06f);
    text("Dificuldade dos bots", 372, 198, 35, Ivory, true);
    float y = 272;
    for (int seat = 1; seat < session->state().rules.seats(); ++seat) {
        if (!session->configurableBot(seat)) continue;
        fill({372,y,536,36}, Ink);
        text(session->botName(seat), 390, y + 7, 18, Ivory, false, 242);
        botDifficultyButtons(seat, y);
        y += 44;
    }
    if (button({372,535,536,46}, "Voltar à votação", true)) configuringBots = false;
}

void App::opponents() {
    const auto& v = session->state();
    for (int relative = 1; relative < v.rules.seats(); ++relative) {
        const int seat = (v.seat + relative) % v.rules.seats();
        const Vector2 anchor = seatPosition(v.rules, relative);
        const bool horizontal = relative == 2 || v.rules.size == TableSize::Six;
        const bool active = v.turn == seat && v.phase != Phase::Trick && v.phase != Phase::Result;
        const int count = v.counts[seat];
        for (int i = 0; i < count; ++i) {
            const float shift = (i - (count - 1) / 2.0f) * 13;
            if (horizontal) back({anchor.x - 19 + shift, anchor.y + 41, 38,55});
            else back({anchor.x - 19, anchor.y - 22 + shift,38,55}, 90);
        }
        const float x = anchor.x - 88;
        const float y = horizontal ? anchor.y : anchor.y - 104;
        fill({x,y,176,36}, active ? Gold : Panel);
        edge({x,y,176,36}, active ? Gold : Line);
        text(v.names[seat], x + 12, y + 8, 17, active ? Ink : Ivory, false, 122);
        const Color teamColor = teamOf(seat) == teamOf(v.seat) ? Color{106,207,160,255} : Error;
        DrawCircle(static_cast<int>(x + 156), static_cast<int>(y + 18), 5, teamColor);
    }
}

void App::trick() {
    const auto& v = session->state();
    const int seats = v.rules.seats();
    const auto relative = [&](int seat) { return (seat - v.seat + seats) % seats; };
    std::array<int, MaxSeats> onTable;
    onTable.fill(-1);
    for (Play play : v.trick) onTable[relative(play.seat)] = play.card;
    for (int i = 0; i < seats; ++i) {
        const int card = onTable[i];
        if (animatedCards[i] != card) {
            animatedCards[i] = card;
            trickProgress[i] = 0;
        }
        if (card < 0) continue;
        trickProgress[i] = std::min(1.0f, trickProgress[i] + elapsed * 4.6f);
        const float progress = 1 - std::pow(1 - trickProgress[i], 3);
        const Vector2 from = seatPosition(v.rules, i);
        const Vector2 to = trickPosition(v.rules, i);
        const float x = interpolate(from.x, to.x, progress);
        const float y = interpolate(from.y, to.y, progress);
        const Rectangle area{x-33,y-48,66,96};
        if ((v.phase == Phase::Trick || v.phase == Phase::Result) && v.winner >= 0 &&
            relative(v.winner) == i) {
            fill({area.x-4,area.y-4,area.width+8,area.height+8}, Gold, .12f);
        }
        face(card, area);
    }
}

void App::hand() {
    const auto& v = session->state();
    if (v.hand.empty()) return;
    constexpr float Spacing = 60;
    const float first = seatPosition(v.rules, 0).x - (v.hand.size() - 1) * Spacing / 2 - 44;
    int hovered = -1;
    for (int i = static_cast<int>(v.hand.size()) - 1; i >= 0; --i) {
        if (CheckCollisionPointRec(mouse, {first + i * Spacing, 629 - handLift[v.hand[i]], 88, 140})) {
            hovered = i;
            break;
        }
    }
    for (int i = 0; i < static_cast<int>(v.hand.size()); ++i) {
        const int card = v.hand[i];
        const bool legal = std::find(v.legalCards.begin(), v.legalCards.end(), card) != v.legalCards.end();
        handLift[card] = interpolate(handLift[card], hovered == i && !showCaptured ? 15.f : 0.f,
                                  std::min(1.f, elapsed * 18));
        Rectangle area{first + i * Spacing, 642 - handLift[card], 88, 128};
        fill({area.x + 2, area.y + 5, 88, 129}, Fade(BLACK, .36f), .12f);
        if (hovered == i && legal && !showCaptured) {
            fill({area.x - 3,area.y - 3,94,134}, Gold, .12f);
        }
        const bool dim = v.turn == v.seat && v.phase == Phase::Play && !legal;
        face(card, area, 0, dim ? Color{172,175,168,255} : WHITE);
    }
    if (hovered >= 0 && clicked && !showCaptured && v.phase == Phase::Play && v.turn == v.seat) {
        session->submit(Action::Play, v.hand[hovered]);
    }
}

void App::scoreboard() {
    const auto& v = session->state();
    fill({1038,147,217,516}, Panel, .08f);
    edge({1038,147,217,516}, Line, .08f);
    text("Placar", 1057, 165, 30, Ivory, true);
    text("Partida " + std::to_string(v.round) + "  •  Vazas " +
         std::to_string(v.completed) + "/" + std::to_string(v.rules.handSize()), 1057, 211, 15, Muted);
    const int localTeam = teamOf(v.seat);
    for (int i = 0; i < 2; ++i) {
        const int team = (localTeam + i) % 2;
        const auto& s = v.scores[team];
        const float y = 254.0f + i * 162;
        fill({1054,y,185,146}, Ink);
        text(i == 0 ? (v.rules.size == TableSize::Six ? "Seu trio" : "Sua dupla") : "Adversários", 1066, y + 11, 16, Gold);
        text(std::to_string(v.points[team]), 1066, y + 34, 33, Ivory, true);
        text("pontos", 1134, y + 45, 14, Muted);
        text("Toco " + std::to_string(s.toco) + "  Rela " + std::to_string(s.rela),
             1066, y + 82, 15, Muted);
        text("Limpa " + std::to_string(s.limpa) + "  •  " + std::to_string(s.total()) + " fichas",
             1066, y + 109, 15, Muted);
    }
    text("Contadores de toco", 1057, 584, 15, Muted);
    text(std::to_string(v.scores[localTeam].counters) + "/4   ×   " +
         std::to_string(v.scores[1-localTeam].counters) + "/4", 1057, 610, 22, Ivory, true);
}

void App::phaseControls() {
    const auto& v = session->state();
    if (v.phase != Phase::Cut && v.phase != Phase::Trump) return;
    fill({353,300,498,188}, Panel, .1f);
    edge({353,300,498,188}, Line, .1f);
    text(v.phase == Phase::Cut ? "Corte do baralho" : "Escolha do trunfo", 380, 320, 32, Ivory, true);
    if (v.turn != v.seat) {
        text("Aguardando " + v.names[v.turn], 380, 385, 21, Muted, false, 440);
    } else if (v.phase == Phase::Cut) {
        text("Cortar após " + std::to_string(cut) + " cartas", 380, 375, 18, Muted);
        if (button({380,416,55,45}, "-", false, cut > 1)) --cut;
        if (button({444,416,55,45}, "+", false, cut < v.rules.deckSize() - 1)) ++cut;
        if (button({521,416,301,45}, "Cortar", true)) session->submit(Action::Cut, cut);
    } else {
        for (int i = 0; i < 4; ++i) {
            if (button({375.0f + i * 116,410,110,53}, Suits[i], true)) {
                session->submit(Action::Trump, i);
                break;
            }
        }
    }
}

void App::captured() {
    const auto& v = session->state();
    const auto& pile = v.captured;
    const bool six = v.rules.size == TableSize::Six;
    fill({310,152,581,508}, Panel, .06f);
    edge({310,152,581,508}, Gold, .06f);
    text(six ? "Monte do seu trio" : "Monte da sua dupla", 336, 176, 28, Ivory, true);
    if (button({748,170,117,40}, "Fechar")) showCaptured = false;
    if (pile.empty()) text("Sua equipe ainda não ganhou uma vaza.", 337, 255, 18, Muted);
    for (std::size_t i = 0; i < pile.size(); ++i) {
        face(pile[i], {336.0f + (i % 10) * 52, 236.0f + (i / 10) * 99, 49,71});
    }
}

void App::result() {
    if (configuringBots) {
        botSettings();
        return;
    }
    const auto& v = session->state();
    const bool closed = v.phase == Phase::Closed;
    const int team = teamOf(v.seat);
    const int ours = closed ? v.scores[team].total() : v.points[team];
    const int theirs = closed ? v.scores[1-team].total() : v.points[1-team];
    fill({328,261,548,294}, Panel, .09f);
    edge({328,261,548,294}, Gold, .09f);
    text(closed ? "Fim da mesa" : "Fim da partida", 359, 293, 35, Ivory, true);
    text(ours == theirs ? "Empate" : ours > theirs ? "Sua equipe venceu" : "Os adversários venceram",
         360, 355, 23, Gold);
    text(std::to_string(ours) + " a " + std::to_string(theirs) + (closed ? " fichas" : " pontos"),
         360, 396, 21, Muted);
    if (closed) {
        if (button({360,469,484,51}, "Voltar ao menu", true)) leave();
    } else {
        const int vote = v.votes[v.seat];
        if (button({360,449,238,49}, "Continuar", vote != -1)) session->submit(Action::Continue);
        if (button({610,449,234,49}, "Votar para encerrar", vote == -1)) session->submit(Action::End);
        if (vote != 0) {
            const auto ending = std::count(v.votes.begin(), v.votes.end(), -1);
            const auto continuing = std::count(v.votes.begin(), v.votes.end(), 1);
            text(std::to_string(continuing) + " para continuar  •  " +
                 std::to_string(ending) + "/" + std::to_string(v.rules.closingVotes()) + " para encerrar", 360, 509, 15, Muted);
        }
        bool hasBots = false;
        for (int seat = 1; seat < v.rules.seats(); ++seat) hasBots |= session->configurableBot(seat);
        if (hasBots && button({360,556,484,44}, "Ajustar dificuldade dos bots")) configuringBots = true;
    }
}

void App::table() {
    const auto& v = session->state();
    felt(602, 385, 431, 286);
    DrawCircleLines(602, 378, 118, Fade(Gold, .33f));
    DrawCircleLines(602, 378, 120, Fade(Gold, .16f));
    text("Sueca", 28, 21, 36, Ivory, true);
    text("Embaralha: " + v.names[v.dealer], 29, 72, 15, Muted, false, 300);
    text(v.trump < 0 ? "Toco: " + v.names[(v.dealer + 1) % v.rules.seats()] :
         std::string("Trunfo: ") + Suits[v.trump], 335, 33, 21, Gold, false, 290);
    if (v.trump >= 0) face(v.trump * 10 + 9, {293,24,28,41});
    if (button({1111,27,144,44}, "Sair da mesa")) { leave(); return; }
    if (hosting && v.phase != Phase::Closed &&
        button({935,27,166,44}, "Gerenciar mesa")) managingGuests = !managingGuests;
    if (managingGuests && v.phase != Phase::Closed) {
        manageGuests();
        return;
    }
    managingGuests = false;
    scoreboard();
    opponents();
    trick();
    if (v.phase == Phase::Play || v.phase == Phase::Trick) {
        std::string notice;
        if (v.phase == Phase::Trick) {
            notice = v.names[v.winner] + " ganhou a vaza";
            if (v.relaTeam >= 0) notice += "  •  Rela";
        } else if (v.turn == v.seat) {
            notice = v.trick.empty() ? "Sua vez de puxar" :
                std::string("Sua vez  •  Naipe puxado: ") + Suits[suit(v.trick.front().card)];
        } else notice = "Vez de " + v.names[v.turn];
        if (!session->status().empty()) notice = session->status();
        fill({319,571,566,44}, Panel);
        text(notice, 337, 582, 18, v.turn == v.seat ? Gold : Ivory, false, 529);
    }
    if (!showCaptured && button({1038,678,217,44}, "Ver meu monte")) showCaptured = true;
    text(v.names[v.seat], 1056, 736, 17, Ivory, false, 180);
    // The hand sends clicks to the authoritative rules engine.
    if (!showCaptured) hand();
    if (!showCaptured) phaseControls();
    if (!showCaptured && (v.phase == Phase::Result || v.phase == Phase::Closed)) result();
    if (showCaptured) captured();
    if (session) {
        chatPanel();
        eventBanner();
    }
}

void App::chatPanel() {
    constexpr Rectangle panel{8,540,268,252};
    constexpr Rectangle input{8,748,268,44};
    constexpr float left = 19;
    constexpr float lineWidth = 242;
    constexpr Color senderColor{130,198,225,255};
    const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (clicked) chatFocused = CheckCollisionPointRec(mouse, input);
    const bool submit = chatFocused && enter;
    if (enter) chatFocused = true;
    if (chatFocused) {
        for (int code = GetCharPressed(); code > 0; code = GetCharPressed()) {
            if ((code < 32 || code > 126) && (code < 160 || code > 255)) continue;
            int bytes = 0;
            const char* encoded = CodepointToUTF8(code, &bytes);
            if (chatDraft.size() + bytes <= ChatMessageLimit) chatDraft.append(encoded, bytes);
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !chatDraft.empty()) {
            std::size_t start = chatDraft.size() - 1;
            while (start > 0 && (static_cast<unsigned char>(chatDraft[start]) & 0xc0) == 0x80) --start;
            chatDraft.resize(start);
        }
        if (IsKeyPressed(KEY_ESCAPE)) chatFocused = false;
        if (submit && session->sendChat(chatDraft)) {
            chatDraft.clear();
            chatScroll = 0;
        }
    }

    const auto chatText = [&](const std::string& value, float x, float y, Color color) {
        DrawTextEx(chatFont, value.c_str(), {std::round(x), std::round(y)}, ChatFontSize, .3f, color);
    };
    fill(panel, Fade(Ink, .90f), .08f);
    chatText("Chat", left, 550, Muted);
    if (CheckCollisionPointRec(mouse, panel)) {
        chatScroll = std::max(0, chatScroll + 2 * static_cast<int>(GetMouseWheelMove()));
    }

    struct Row {
        std::string sender;
        std::string line;
        float indent;
    };
    std::vector<Row> rows;
    for (const auto& entry : session->chat()) {
        std::string prefix = clipped(entry.sender, chatFont, ChatFontSize, 128) + ": ";
        const float indent = MeasureTextEx(chatFont, prefix.c_str(), ChatFontSize, .3f).x;
        auto wrapped = wrapChat(entry.text, chatFont, lineWidth, lineWidth - indent);
        rows.push_back({std::move(prefix), std::move(wrapped.front()), indent});
        for (std::size_t i = 1; i < wrapped.size(); ++i) {
            rows.push_back({{}, std::move(wrapped[i]), 0});
        }
    }
    constexpr int visible = 8;
    const int count = static_cast<int>(rows.size());
    const int maxScroll = std::max(0, count - visible);
    chatScroll = std::min(chatScroll, maxScroll);
    const int end = count - chatScroll;
    const int first = std::max(0, end - visible);
    for (int i = first; i < end; ++i) {
        const auto& row = rows[i];
        const float y = 575 + (i - first) * 21;
        chatText(row.sender, left, y, senderColor);
        chatText(row.line, left + row.indent, y, Ivory);
    }
    if (maxScroll > 0) {
        const float height = std::max(12.f, 168.f * visible / count);
        const float progress = 1.f - static_cast<float>(chatScroll) / maxScroll;
        fill({268, 575 + (168 - height) * progress, 3, height}, Fade(Gold, .76f), .8f);
    }

    fill(input, chatFocused ? Panel : Ink, .13f);
    edge(input, chatFocused ? Gold : Line, .13f);
    std::size_t start = 0;
    while (MeasureTextEx(chatFont, chatDraft.c_str() + start, ChatFontSize, .3f).x > lineWidth) {
        int bytes = 0;
        GetCodepointNext(chatDraft.c_str() + start, &bytes);
        start += std::max(1, bytes);
    }
    chatText(chatDraft.empty() ? "Enter para conversar" : chatDraft.substr(start), left, 760,
         chatDraft.empty() ? Muted : Ivory);
}

void App::eventBanner() {
    const auto& v = session->state();
    for (int team = 0; team < 2; ++team) {
        const auto& now = v.scores[team];
        const auto& before = previousScores[team];
        if (now.rela > before.rela) notices.push_back({"RELA!", team});
        if (now.limpa > before.limpa) notices.push_back({"LIMPA!", team});
        if (now.toco > before.toco) notices.push_back({"QUARTO TOCO!", team});
    }
    previousScores = v.scores;
    if (notices.empty()) return;

    constexpr float Duration = 2.25f;
    noticeTime += elapsed;
    if (noticeTime >= Duration) {
        notices.pop_front();
        noticeTime = 0;
        return;
    }
    const auto& notice = notices.front();
    const bool ours = teamOf(v.seat) == notice.team;
    const Color accent = ours ? Gold : Error;
    const float enter = std::min(1.f, noticeTime / .27f);
    const float alpha = std::min(enter, (Duration - noticeTime) / .37f);
    const float y = 68 - 27 * (1 - enter) * (1 - enter);
    const Rectangle banner{387, y, 430, 71};
    fill(banner, Fade(Panel, alpha), .23f);
    edge(banner, Fade(accent, alpha), .23f);

    const auto centerText = [&](const char* label, float row, float size, Color color, bool serif) {
        const float width = MeasureTextEx(serif ? display : regular, label, size, .3f).x;
        text(label, 602 - width / 2, y + row, size, Fade(color, alpha), serif);
    };
    centerText(notice.title, 4, 31, accent, true);
    centerText(ours ? "Sua equipe ganhou uma ficha" : "Os adversários ganharam uma ficha",
               43, 16, Ivory, false);
}

void App::frame() {
    elapsed = GetFrameTime();
    const float scale = std::min(GetScreenWidth() / static_cast<float>(Width),
                                 GetScreenHeight() / static_cast<float>(Height));
    if (scale <= 0) return;
    const float x = (GetScreenWidth() - Width * scale) / 2;
    const float y = (GetScreenHeight() - Height * scale) / 2;
    const Vector2 screenMouse = GetMousePosition();
    mouse = {(screenMouse.x - x) / scale, (screenMouse.y - y) / scale};
    clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (screen == Screen::Lan) discovery.update(elapsed);
    if (session) {
        session->update(elapsed);
        if (session->state().phase != Phase::Result) configuringBots = false;
    }
    if (quintoSession) quintoSession->update(elapsed);

    BeginTextureMode(canvas);
    ClearBackground(Ink);
    if (screen == Screen::QuintoMenu || screen == Screen::QuintoOnline) quintoMenu();
    else if (screen == Screen::QuintoTable) quintoTable();
    else if (screen != Screen::Table) menu();
    else if (session->failed() || session->state().phase == Phase::Lobby) lobby();
    else table();
    EndTextureMode();

    BeginDrawing();
    ClearBackground(Ink);
    DrawTexturePro(canvas.texture, {0,0,Width,-Height}, {x,y,Width*scale,Height*scale},
                   {0,0}, 0, WHITE);
    EndDrawing();
}

}
