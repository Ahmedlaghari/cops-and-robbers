#include "RobberSearch.h"

#include <chrono>

namespace cr
{
    namespace
    {
        struct State
        {
            int robber;
            DynArray<Cop> cops;
            int turn;
        };

        class Search
        {
        public:
            Search(const Game& game, const SearchSettings& settings) : game(game), city(game.GetCity()), settings(settings)
            {
                // The police's current orders, for the "keep the orders" plan.
                keepTargets = game.GetPoliceAI() == PoliceAI::Player ? game.Orders() : game.Plan().targetOfCop;
                maxRoadblocks = game.GetPoliceAI() == PoliceAI::Player ? game.Cops().Num() : game.MaxRoadblocks();
                started = std::chrono::steady_clock::now();
            }

            SearchResult Run()
            {
                SearchResult result;
                const State root{game.Robber(), game.Cops(), game.Turn()};
                const int first = settings.timeLimitMs > 0 ? 1 : settings.depth;
                for (int depth = first; depth <= settings.depth; ++depth)
                {
                    positions = cutoffs = 0;
                    int move = -1;
                    const int value = RobberValue(root, game.Plan(), depth, -2 * Won, 2 * Won, 0, &move);
                    if (outOfTime)
                    {
                        break; // keep the last search that finished
                    }
                    result = {move, value, depth, positions, cutoffs};
                    preferred = move;
                    if (value >= Sure || value <= -Sure)
                    {
                        break; // looking further cannot change a sure result
                    }
                }
                return result;
            }

        private:
            Situation SituationOf(const State& state) const
            {
                return {city.graph, city.exits, state.robber, state.cops, maxRoadblocks};
            }

            // The robber to move, against a plan it can see.
            int RobberValue(const State& state, const PolicePlan& plan, int depth, int alpha, int beta, int ply, int* bestMove)
            {
                ++positions;
                if (TimeIsUp())
                {
                    return 0;
                }
                // Try the most promising moves first: alpha-beta skips more then.
                DynArray<int> moves;
                for (const Road& road : city.graph.RoadsFrom(state.robber))
                {
                    moves.Add(road.to);
                }
                const auto promise = [&](int to)
                {
                    return (to == preferred && ply == 0 ? 1 << 28 : 0) + plan.copTime[to] - plan.robberTime[to];
                };
                for (int i = 1; i < moves.Num(); ++i)
                {
                    for (int j = i; j > 0 && promise(moves[j]) > promise(moves[j - 1]); --j)
                    {
                        std::swap(moves[j], moves[j - 1]);
                    }
                }

                int best = -2 * Won;
                for (const int to : moves)
                {
                    State next{to, state.cops, state.turn + 1};
                    const bool caught = PlayTurn(city.graph, state.robber, to, next.cops, plan.routeOfCop, nullptr);
                    int value;
                    if (caught)
                    {
                        value = -Won + ply; // later is less bad
                    }
                    else if (IsExit(to))
                    {
                        value = Won - ply;  // sooner is better
                    }
                    else if (IsSurrounded(city, to, next.cops) || next.turn >= Game::MaxTurns)
                    {
                        value = -Won + ply;
                    }
                    else
                    {
                        value = PoliceValue(next, depth - 1, alpha, beta, ply + 1);
                    }
                    if (outOfTime)
                    {
                        return 0;
                    }
                    if (value > best)
                    {
                        best = value;
                        if (bestMove)
                        {
                            *bestMove = to;
                        }
                    }
                    if (settings.alphaBeta)
                    {
                        alpha = value > alpha ? value : alpha;
                        if (alpha >= beta)
                        {
                            ++cutoffs; // the police would never let it get here
                            break;
                        }
                    }
                }
                return best;
            }

            // The police choose a plan for the next turn.
            int PoliceValue(const State& state, int depth, int alpha, int beta, int ply)
            {
                ++positions;
                const Situation situation = SituationOf(state);
                const PolicePlan cut = PlanMinimumCut(situation, nullptr);
                if (depth == 0)
                {
                    return Score(cut);
                }
                int best = 2 * Won;
                for (int option = 0; option < 3; ++option)
                {
                    PolicePlan other;
                    if (option == 1)
                    {
                        DynArray<int> targets = keepTargets;
                        for (int i = 0; i < targets.Num(); ++i)
                        {
                            targets[i] = state.cops[i].IsStanding() && state.cops[i].at == targets[i] ? -1 : targets[i];
                        }
                        other = PlanFromOrders(situation, city.positions, targets);
                    }
                    else if (option == 2)
                    {
                        other = PlanChase(situation);
                    }
                    const int value = RobberValue(state, option == 0 ? cut : other, depth, alpha, beta, ply, nullptr);
                    if (outOfTime)
                    {
                        return 0;
                    }
                    best = value < best ? value : best;
                    if (settings.alphaBeta)
                    {
                        beta = value < beta ? value : beta;
                        if (alpha >= beta)
                        {
                            ++cutoffs;
                            break;
                        }
                    }
                }
                return best;
            }

            // How good a position is for the robber, when we stop looking.
            int Score(const PolicePlan& plan) const
            {
                int lead = -Unreachable;
                for (const int exit : city.exits)
                {
                    const int exitLead = plan.copTime[exit] - plan.robberTime[exit];
                    lead = exitLead > lead ? exitLead : lead;
                }
                if (plan.exitIsSafe)
                {
                    return Sure + lead;
                }
                if (plan.kind == PlanKind::Sealed)
                {
                    return -Sure;
                }
                return lead;
            }

            bool IsExit(int intersection) const
            {
                for (const int exit : city.exits)
                {
                    if (exit == intersection)
                    {
                        return true;
                    }
                }
                return false;
            }

            bool TimeIsUp()
            {
                // The first search always finishes, so there is always a move.
                if (settings.timeLimitMs > 0 && preferred != -1 && (positions & 15) == 0)
                {
                    const auto spent = std::chrono::steady_clock::now() - started;
                    outOfTime = outOfTime || spent > std::chrono::milliseconds(settings.timeLimitMs);
                }
                return outOfTime;
            }

            const Game& game;
            const City& city;
            const SearchSettings settings;
            DynArray<int> keepTargets;
            int maxRoadblocks = 0;
            int preferred = -1; // the best first move of the last search
            long long positions = 0;
            long long cutoffs = 0;
            bool outOfTime = false;
            std::chrono::steady_clock::time_point started;
        };
    }

    SearchResult SearchRobberMove(const Game& game, const SearchSettings& settings)
    {
        CR_ASSERT(game.GetOutcome() == Outcome::Playing && settings.depth >= 1);
        return Search(game, settings).Run();
    }
}
