#pragma once

#include "CoreApi.h"
#include "Game.h"

namespace cr
{
    // Computer-controlled robbers, for testing the police.
    enum class RobberAI
    {
        Direct, // always takes the fastest road to the nearest exit, ignoring the police
        Careful, // looks at where the police can be, and keeps its options open
        Minimax  // looks 3 moves ahead with minimax and alpha-beta, see RobberSearch.h
    };

    // The intersection this robber moves to next.
    CR_API int ChooseMove(const Game& game, RobberAI ai);
}
