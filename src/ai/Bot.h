#pragma once
#include "../core/Game.h"

namespace sueca {
int botCard(const Game& game);
struct BotQuip {
    int team;
    const char* text;
};

std::vector<BotQuip> botQuips(const Game& game);
}
