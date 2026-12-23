#pragma once

#include "AStar.h"
#include "City.h"
#include "CoreApi.h"
#include "Police.h"

namespace cr
{
    enum class PoliceAI
    {
        MinimumCut,
        Chase,
        Player // someone gives the orders with SetCopTarget
    };

    enum class Outcome
    {
        Playing,
        Escaped,    // the robber reached an exit
        Caught,     // the robber met a cop
        Surrounded, // a cop is standing on every way out
        OutOfTime   // too many turns: the police win
    };

    // Part of a cop's drive during one turn, for drawing it.
    struct DriveLeg
    {
        int from, to;
        int startedAt; // how far along the road it was, in time units
        int duration;
    };

    // What happens in one turn, where the robber drives from "from" to "to" and
    // every cop follows its route for as long as that takes. Moves the cops and
    // returns true if the robber meets one. Game uses it, and so does the
    // robber's search, so both follow exactly the same rules.
    CR_API bool PlayTurn(const Graph& graph, int from, int to, DynArray<Cop>& cops,
                         const DynArray<DynArray<int>>& routes, DynArray<DynArray<DriveLeg>>* drives);

    // True if a standing cop blocks every way from the robber to an exit (BFS).
    CR_API bool IsSurrounded(const City& city, int robber, const DynArray<Cop>& cops);

    // Everything that changes during a game. Saving one before each turn and
    // keeping them on a stack is how a turn is taken back.
    struct GameState
    {
        int robber = 0;
        int previousRobber = 0;
        DynArray<Cop> cops;
        PolicePlan plan;
        Outcome outcome = Outcome::Playing;
        int turn = 0;
        int timePassed = 0;
        DynArray<DynArray<DriveLeg>> lastDrives;
        DynArray<int> orders;
    };

    // The rules of the game, without any graphics.
    //
    // Each turn the police make a plan, which the player can see. The robber
    // then drives to a neighbouring intersection, and every cop drives for
    // exactly as long as that takes. The robber is caught if it meets a cop on
    // the road, or if a cop is already there when it arrives.
    class Game
    {
    public:
        static constexpr int MaxTurns = 200;

        CR_API Game(City city, PoliceAI ai, int maxRoadblocks);

        const City& GetCity() const { return city; }
        int Robber() const { return robber; }
        int PreviousRobber() const { return previousRobber; }
        const DynArray<Cop>& Cops() const { return cops; }
        const PolicePlan& Plan() const { return plan; }
        int MaxRoadblocks() const { return maxRoadblocks; }
        Outcome GetOutcome() const { return outcome; }
        int Turn() const { return turn; }
        int TimePassed() const { return timePassed; }

        // What each cop drove in the last turn.
        const DynArray<DynArray<DriveLeg>>& LastDrives() const { return lastDrives; }

        CR_API bool CanMoveTo(int intersection) const;

        PoliceAI GetPoliceAI() const { return ai; }
        // For PoliceAI::Player: sends a cop to a junction, or -1 to stop it
        // there. The order stays until it is changed. Returns the A* search.
        CR_API AStarResult SetCopTarget(int cop, int target);
        const DynArray<int>& Orders() const { return orders; }

        // Plays one turn. The move must be allowed.
        CR_API void MoveRobber(int intersection);

        // For undo. A state can only be loaded into the game it came from.
        CR_API GameState SaveState() const;
        CR_API void LoadState(const GameState& state);

    private:
        void MakePlan();

        City city;
        PoliceAI ai;
        int maxRoadblocks;
        int robber;
        int previousRobber;
        DynArray<Cop> cops;
        PolicePlan plan;
        Outcome outcome = Outcome::Playing;
        int turn = 0;
        int timePassed = 0;
        DynArray<DynArray<DriveLeg>> lastDrives;
        DynArray<int> orders; // for PoliceAI::Player
    };
}
