#pragma once
#include "../core/Game.h"

namespace sueca {
enum class Difficulty { Easy, Medium, Hard };
int botCard(const Game& game, Difficulty difficulty = Difficulty::Medium);
int botCard(const Game& game, Difficulty difficulty, std::mt19937& random);
std::vector<int> sevenCaughtByAce(const Game& game);
struct BotQuip {
    int team;
    const char* text;
};

std::vector<BotQuip> botQuips(const Game& game);
}
