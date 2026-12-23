#include "Game.h"

#include "RingQueue.h"

namespace cr
{
    namespace
    {
        // Drives one cop along its route for "time". It stops at the end of
        // the route, or where the robber is about to arrive.
        void DriveCop(const Graph& graph, Cop& cop, const DynArray<int>& route, int time, int robberTarget, DynArray<DriveLeg>* drives)
        {
            if (drives)
            {
                drives->Clear();
            }
            // If the route starts with the intersection it just left, turn round.
            if (!cop.IsStanding() && route[0] == cop.at)
            {
                const int back = graph.RoadTime(cop.at, cop.heading) - cop.timeLeft;
                std::swap(cop.at, cop.heading);
                cop.timeLeft = back;
            }

            int next = 1; // the entry of the route after the one we are at or driving to
            for (;;)
            {
                if (cop.IsStanding())
                {
                    if (next == route.Num() || cop.at == robberTarget || time == 0)
                    {
                        return;
                    }
                    cop.heading = route[next++];
                    cop.timeLeft = graph.RoadTime(cop.at, cop.heading);
                }
                const int length = graph.RoadTime(cop.at, cop.heading);
                const int driven = time < cop.timeLeft ? time : cop.timeLeft;
                if (drives)
                {
                    drives->Add({cop.at, cop.heading, length - cop.timeLeft, driven});
                }
                cop.timeLeft -= driven;
                time -= driven;
                if (cop.timeLeft > 0)
                {
                    return;
                }
                cop.at = cop.heading;
                cop.heading = -1;
            }
        }
    }

    bool PlayTurn(const Graph& graph, int from, int to, DynArray<Cop>& cops,
                  const DynArray<DynArray<int>>& routes, DynArray<DynArray<DriveLeg>>* drives)
    {
        const int time = graph.RoadTime(from, to);
        // A cop already on this road, in either direction, meets the robber.
        bool caught = false;
        for (const Cop& cop : cops)
        {
            caught = caught || (!cop.IsStanding()
                && ((cop.at == from && cop.heading == to) || (cop.at == to && cop.heading == from)));
        }
        for (int i = 0; i < cops.Num(); ++i)
        {
            DriveCop(graph, cops[i], routes[i], time, to, drives ? &(*drives)[i] : nullptr);
            caught = caught || (cops[i].IsStanding() && cops[i].at == to);
        }
        return caught;
    }

    // BFS from the robber that does not pass through a standing cop.
    bool IsSurrounded(const City& city, int robber, const DynArray<Cop>& cops)
    {
        DynArray<bool> closed;
        closed.Resize(city.graph.Num(), false);
        for (const Cop& cop : cops)
        {
            if (cop.IsStanding())
            {
                closed[cop.at] = true;
            }
        }
        closed[robber] = true;
        RingQueue<int> queue;
        queue.Push(robber);
        while (!queue.IsEmpty())
        {
            const int at = queue.Pop();
            for (const int exit : city.exits)
            {
                if (exit == at)
                {
                    return false;
                }
            }
            for (const Road& road : city.graph.RoadsFrom(at))
            {
                if (!closed[road.to])
                {
                    closed[road.to] = true;
                    queue.Push(road.to);
                }
            }
        }
        return true;
    }

    Game::Game(City inCity, PoliceAI ai, int maxRoadblocks)
        : city(std::move(inCity)), ai(ai), maxRoadblocks(maxRoadblocks), robber(city.bank), previousRobber(city.bank)
    {
        for (const int start : city.copStarts)
        {
            Cop cop;
            cop.at = start;
            cops.Add(cop);
        }
        lastDrives.Resize(cops.Num());
        orders.Resize(cops.Num(), -1);
        MakePlan();
    }

    void Game::MakePlan()
    {
        const Situation situation{city.graph, city.exits, robber, cops, maxRoadblocks};
        if (ai == PoliceAI::Player)
        {
            // A cop that has arrived waits there for new orders.
            for (int i = 0; i < cops.Num(); ++i)
            {
                orders[i] = cops[i].IsStanding() && cops[i].at == orders[i] ? -1 : orders[i];
            }
            plan = PlanFromOrders(situation, city.positions, orders);
            return;
        }
        plan = ai == PoliceAI::MinimumCut
            ? PlanMinimumCut(situation, turn > 0 ? &plan : nullptr)
            : PlanChase(situation);
    }

    AStarResult Game::SetCopTarget(int cop, int target)
    {
        CR_ASSERT(ai == PoliceAI::Player && outcome == Outcome::Playing);
        CR_ASSERT(cop >= 0 && cop < cops.Num() && target >= -1 && target < city.graph.Num());
        orders[cop] = target;
        const Cop& it = cops[cop];
        const int goal = target != -1 ? target : it.IsStanding() ? it.at : it.heading;
        DynArray<StartPoint> starts;
        AddStarts(city.graph, it, starts);
        AStarResult found = AStar(city.graph, city.positions).Find(starts, goal);
        plan.targetOfCop[cop] = goal;
        plan.routeOfCop[cop] = found.route;
        return found;
    }

    GameState Game::SaveState() const
    {
        return {robber, previousRobber, cops, plan, outcome, turn, timePassed, lastDrives, orders};
    }

    void Game::LoadState(const GameState& state)
    {
        CR_ASSERT(state.cops.Num() == cops.Num() && state.robber >= 0 && state.robber < city.graph.Num());
        robber = state.robber;
        previousRobber = state.previousRobber;
        cops = state.cops;
        plan = state.plan;
        outcome = state.outcome;
        turn = state.turn;
        timePassed = state.timePassed;
        lastDrives = state.lastDrives;
        orders = state.orders;
    }

    bool Game::CanMoveTo(int intersection) const
    {
        return outcome == Outcome::Playing && intersection >= 0 && intersection < city.graph.Num()
            && city.graph.RoadTime(robber, intersection) != -1;
    }

    void Game::MoveRobber(int target)
    {
        CR_ASSERT(CanMoveTo(target));
        const int time = city.graph.RoadTime(robber, target);
        const bool caught = PlayTurn(city.graph, robber, target, cops, plan.routeOfCop, &lastDrives);

        previousRobber = robber;
        robber = target;
        timePassed += time;
        ++turn;

        bool atExit = false;
        for (const int exit : city.exits)
        {
            atExit = atExit || exit == robber;
        }
        if (caught)
        {
            outcome = Outcome::Caught;
        }
        else if (atExit)
        {
            outcome = Outcome::Escaped;
        }
        else if (IsSurrounded(city, robber, cops))
        {
            outcome = Outcome::Surrounded;
        }
        else if (turn >= MaxTurns)
        {
            outcome = Outcome::OutOfTime;
        }
        else
        {
            MakePlan();
        }
    }
}
