#pragma once

#include "CoreApi.h"
#include "Dijkstra.h"
#include "Geometry.h"
#include "MinimumCut.h"

namespace cr
{
    // A cop is either standing at an intersection, or driving along a road.
    struct Cop
    {
        int at = 0;          // where it stands, or the intersection it just left
        int heading = -1;    // where it is driving to, or -1 when standing
        int timeLeft = 0;    // until it arrives at "heading"

        bool IsStanding() const { return heading == -1; }
    };

    // Everything the police know when they make a plan.
    struct Situation
    {
        const Graph& graph;
        const DynArray<int>& exits;
        int robber;
        const DynArray<Cop>& cops;
        int maxRoadblocks; // how many intersections they may block at once
    };

    enum class PlanKind
    {
        Chase,     // every cop drives at the robber
        Orders,    // a player chose where each cop goes
        Intercept, // not enough cops to seal the city: wait on the likely routes
        Sealed     // the roadblocks stop every route, and all are reached in time
    };

    // One run of the Hungarian algorithm.
    struct Assignment
    {
        DynArray<int> places;         // the rows
        DynArray<DynArray<int>> cost; // [place][cop]: driving time, or NotAllowed if the robber is first
        DynArray<int> copOfPlace;
        bool inTime = false;          // false if it had to use a pair that is not allowed
    };

    // A fastest route to an exit that the police looked at.
    struct LikelyRoute
    {
        DynArray<int> route;
        int roadblock = -1; // where they will wait, or -1 if no free cop can be in time
    };

    // How the police came to a plan. Only for showing it to the player.
    struct PoliceThinking
    {
        bool lookedForCut = false; // false for the simple chase, and once the city is sealed
        MinimumCut cut;
        DynArray<Assignment> assignments; // every try. The last one is used if it is in time
        DynArray<LikelyRoute> likelyRoutes; // if the city could not be sealed
    };

    struct PolicePlan
    {
        PlanKind kind = PlanKind::Chase;
        bool exitIsSafe = false;    // the robber can reach an exit before any cop can stop it
        int cutSize = 0;            // fewest roadblocks needed, if exitIsSafe is false

        DynArray<int> roadblocks;        // intersections the police want to hold
        DynArray<int> targetOfCop;       // where each cop is going
        DynArray<DynArray<int>> routeOfCop; // how it gets there; the first entry is the next intersection

        DynArray<int> robberTime;   // when the robber can be at each intersection
        DynArray<int> copTime;      // when the first cop can be there
        bool IsSafeForRobber(int intersection) const { return robberTime[intersection] < copTime[intersection]; }

        PoliceThinking thinking;
    };

    // Our police AI: minimum cut, then the Hungarian algorithm to share out
    // the roadblocks, with a fallback when that is not possible.
    //
    // Pass the previous plan. Once the city is sealed the police keep that
    // plan, and then the robber can never escape: every roadblock is reached
    // in time now, and neither side's later moves can change that.
    CR_API PolicePlan PlanMinimumCut(const Situation& situation, const PolicePlan* previous);

    // The simple police AI we compare with: everyone drives at the robber.
    CR_API PolicePlan PlanChase(const Situation& situation);

    // A player's orders: each cop drives to its target by the fastest route,
    // which A* finds. A target of -1 means the cop stays where it is, or, if it
    // is on a road, finishes that road.
    CR_API PolicePlan PlanFromOrders(const Situation& situation, const DynArray<Point>& positions, const DynArray<int>& targets);

    // Where a cop can start a route: where it stands, or both ends of the road
    // it is on, with the time to get there.
    CR_API void AddStarts(const Graph& graph, const Cop& cop, DynArray<StartPoint>& starts);
}
