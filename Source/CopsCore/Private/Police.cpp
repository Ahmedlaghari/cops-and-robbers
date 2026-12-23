#include "Police.h"

#include "AStar.h"
#include "Hungarian.h"

namespace cr
{
    // A cop on a road can continue, or turn round and drive back.
    void AddStarts(const Graph& graph, const Cop& cop, DynArray<StartPoint>& starts)
    {
        if (cop.IsStanding())
        {
            starts.Add({cop.at, 0});
        }
        else
        {
            starts.Add({cop.heading, cop.timeLeft});
            starts.Add({cop.at, graph.RoadTime(cop.at, cop.heading) - cop.timeLeft});
        }
    }

    namespace
    {
        // A plan being built, with the routes of each separate cop.
        struct Planner
        {
            const Situation& situation;
            PolicePlan plan;
            Assignment lastTry;
            ShortestPaths robberPaths;
            DynArray<ShortestPaths> copPaths;

            explicit Planner(const Situation& situation) : situation(situation)
            {
                DynArray<StartPoint> robberStart;
                robberStart.Add({situation.robber, 0});
                robberPaths = Dijkstra(situation.graph, robberStart);
                plan.robberTime = robberPaths.time;

                DynArray<StartPoint> allCops;
                for (const Cop& cop : situation.cops)
                {
                    AddStarts(situation.graph, cop, allCops);
                    DynArray<StartPoint> thisCop;
                    AddStarts(situation.graph, cop, thisCop);
                    copPaths.Add(Dijkstra(situation.graph, thisCop));
                }
                plan.copTime = Dijkstra(situation.graph, allCops).time;

                // Cops without a better job drive at the robber.
                plan.targetOfCop.Resize(situation.cops.Num(), situation.robber);
            }

            // Shares out the places so that the total driving time is as small
            // as possible and, if there is any way to do it, every cop arrives
            // no later than the robber. Returns false, and gives no orders, if
            // some place cannot be reached in time.
            bool SendCopsTo(const DynArray<int>& places)
            {
                lastTry = Assignment();
                lastTry.places = places;
                if (places.Num() > situation.cops.Num())
                {
                    return false;
                }
                DynArray<DynArray<int>>& cost = lastTry.cost;
                for (const int place : places)
                {
                    DynArray<int> row;
                    for (const ShortestPaths& paths : copPaths)
                    {
                        row.Add(paths.time[place] <= plan.robberTime[place] ? paths.time[place] : NotAllowed);
                    }
                    cost.Add(std::move(row));
                }
                lastTry.copOfPlace = AssignRowsToColumns(cost);
                for (int i = 0; i < places.Num(); ++i)
                {
                    if (cost[i][lastTry.copOfPlace[i]] == NotAllowed)
                    {
                        return false;
                    }
                }
                lastTry.inTime = true;
                for (int i = 0; i < places.Num(); ++i)
                {
                    plan.targetOfCop[lastTry.copOfPlace[i]] = places[i];
                }
                plan.roadblocks = places;
                return true;
            }

            // The same, and remembers it as part of the thinking.
            bool TryToSeal(const DynArray<int>& places)
            {
                const bool sent = SendCopsTo(places);
                plan.thinking.assignments.Add(lastTry);
                return sent;
            }

            // Looks at the robber's fastest route to each exit, nearest exit
            // first, and sends a cop to the first place on it where a cop can
            // be in time. Skips a route if no free cop can make it.
            void Intercept()
            {
                DynArray<int> places;
                Assignment best;
                DynArray<bool> used;
                used.Resize(situation.exits.Num(), false);
                for (int round = 0; round < situation.exits.Num(); ++round)
                {
                    int nearest = -1;
                    for (int i = 0; i < situation.exits.Num(); ++i)
                    {
                        if (!used[i] && (nearest == -1
                            || plan.robberTime[situation.exits[i]] < plan.robberTime[situation.exits[nearest]]))
                        {
                            nearest = i;
                        }
                    }
                    used[nearest] = true;

                    LikelyRoute likely;
                    likely.route = robberPaths.RouteTo(situation.exits[nearest]);
                    for (const int place : likely.route)
                    {
                        if (place == situation.robber || plan.IsSafeForRobber(place))
                        {
                            continue;
                        }
                        bool alreadyChosen = false;
                        for (const int other : places)
                        {
                            alreadyChosen = alreadyChosen || other == place;
                        }
                        if (alreadyChosen)
                        {
                            likely.roadblock = place;
                            break; // this route is covered too
                        }
                        places.Add(place);
                        if (places.Num() > situation.maxRoadblocks || !SendCopsTo(places))
                        {
                            places.RemoveLast();
                            continue; // try a place further along the route
                        }
                        likely.roadblock = place;
                        best = lastTry;
                        break;
                    }
                    plan.thinking.likelyRoutes.Add(std::move(likely));
                }
                if (!places.IsEmpty())
                {
                    plan.thinking.assignments.Add(std::move(best));
                }
            }

            PolicePlan Finish()
            {
                for (int i = 0; i < situation.cops.Num(); ++i)
                {
                    plan.routeOfCop.Add(copPaths[i].RouteTo(plan.targetOfCop[i]));
                }
                return std::move(plan);
            }
        };
    }

    PolicePlan PlanMinimumCut(const Situation& situation, const PolicePlan* previous)
    {
        Planner planner(situation);
        PolicePlan& plan = planner.plan;

        if (previous && previous->kind == PlanKind::Sealed)
        {
            const bool inTime = planner.TryToSeal(previous->roadblocks);
            CR_ASSERT(inTime);
            plan.kind = PlanKind::Sealed;
            plan.cutSize = previous->cutSize;
            return planner.Finish();
        }

        // Only intersections where a cop can be first are worth blocking.
        // Without this rule the smallest cut would nearly always be the few
        // intersections right next to the robber, which no cop can reach.
        DynArray<bool> canBlock;
        for (int i = 0; i < situation.graph.Num(); ++i)
        {
            canBlock.Add(!plan.IsSafeForRobber(i));
        }
        plan.thinking.lookedForCut = true;
        plan.thinking.cut = FindMinimumCut(situation.graph, situation.robber, situation.exits, canBlock);
        const MinimumCut& cut = plan.thinking.cut;
        plan.exitIsSafe = !cut.possible;
        plan.cutSize = cut.possible ? cut.flow : 0;

        // "A cop can be first" at each place does not mean there are enough
        // cops to hold all of them, so the assignment can still fail.
        if (cut.possible && cut.flow <= situation.maxRoadblocks
            && (planner.TryToSeal(cut.nearRobber) || planner.TryToSeal(cut.nearExits)))
        {
            plan.kind = PlanKind::Sealed;
        }
        else
        {
            plan.kind = PlanKind::Intercept;
            planner.Intercept();
        }
        return planner.Finish();
    }

    namespace
    {
        // Robber and police times, without any routes yet.
        PolicePlan PlanWithTimes(const Situation& situation)
        {
            PolicePlan plan;
            DynArray<StartPoint> robber, cops;
            robber.Add({situation.robber, 0});
            plan.robberTime = Dijkstra(situation.graph, robber).time;
            for (const Cop& cop : situation.cops)
            {
                AddStarts(situation.graph, cop, cops);
            }
            plan.copTime = Dijkstra(situation.graph, cops).time;
            for (const int exit : situation.exits)
            {
                plan.exitIsSafe = plan.exitIsSafe || plan.IsSafeForRobber(exit);
            }
            return plan;
        }
    }

    PolicePlan PlanChase(const Situation& situation)
    {
        Planner planner(situation);
        for (const int exit : situation.exits)
        {
            planner.plan.exitIsSafe = planner.plan.exitIsSafe || planner.plan.IsSafeForRobber(exit);
        }
        return planner.Finish();
    }

    PolicePlan PlanFromOrders(const Situation& situation, const DynArray<Point>& positions, const DynArray<int>& targets)
    {
        CR_ASSERT(targets.Num() == situation.cops.Num());
        PolicePlan plan = PlanWithTimes(situation);
        plan.kind = PlanKind::Orders;
        const AStar search(situation.graph, positions);
        for (int i = 0; i < situation.cops.Num(); ++i)
        {
            const Cop& cop = situation.cops[i];
            const int target = targets[i] != -1 ? targets[i] : cop.IsStanding() ? cop.at : cop.heading;
            DynArray<StartPoint> starts;
            AddStarts(situation.graph, cop, starts);
            plan.targetOfCop.Add(target);
            plan.routeOfCop.Add(search.Find(starts, target).route);
        }
        return plan;
    }
}
