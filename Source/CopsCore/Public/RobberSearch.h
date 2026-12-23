#pragma once

#include "CoreApi.h"
#include "Game.h"

namespace cr
{
    struct SearchSettings
    {
        int depth = 3;        // how many robber moves to look ahead
        int timeLimitMs = 0;  // if more than 0: look 1, 2, 3... moves ahead until time runs out
        bool alphaBeta = true; // false gives plain minimax, which the tests compare with
    };

    struct SearchResult
    {
        int move = -1;
        int value = 0;            // see the scores below
        int depth = 0;            // the deepest search that finished
        long long positions = 0;  // game positions looked at
        long long cutoffs = 0;    // times alpha-beta skipped the rest of a position
    };

    // Scores, from the robber's side. Between -Sure and Sure, the score is the
    // robber's best lead over the police at any exit, in time units.
    constexpr int Won = 1000000;  // reached an exit
    constexpr int Sure = 500000;  // an exit is safe, so the robber can always escape
                                  // (minus that much: the police can seal the city)

    // Minimax with alpha-beta pruning. The robber picks the move with the
    // best score, assuming the police then pick whatever is worst for it.
    //
    // The police could send every cop anywhere, which is far too many choices
    // to try. So in the search they choose between three whole plans: keep
    // the current orders, our minimum-cut plan, or chase. The first move is
    // always against the plan the police really have, which the robber can see.
    CR_API SearchResult SearchRobberMove(const Game& game, const SearchSettings& settings);
}
