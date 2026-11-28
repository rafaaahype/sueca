#pragma once

#include "../core/Quinto.h"

namespace quinto {

struct Decision { Action action; int value = 0; };
Decision decide(const View& view);

}
