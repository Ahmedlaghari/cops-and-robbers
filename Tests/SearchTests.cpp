// A*, police orders and the minimax robber.

#include "AStar.h"
#include "FairCity.h"
#include "Game.h"
#include "RobberSearch.h"
#include "ScriptedRobber.h"
#include "SeededRandom.h"
#include "TestFramework.h"

#include <cmath>

using namespace cr;

TEST(AStarMatchesDijkstraAndLooksAtLess)
{
    SeededRandom random(40);
    long long aStar = 0, plain = 0;
    int rounds = 0;
    for (int seed = 0; seed < 60; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.intersections = random.NextInt(30, 300);
        const City city = GenerateCity(settings);
        const AStar search(city.graph, city.positions);
        for (int round = 0; round < 20; ++round, ++rounds)
        {
            DynArray<StartPoint> starts;
            for (int i = random.NextInt(1, 3); i > 0; --i)
            {
                starts.Add({random.NextInt(0, city.graph.Num() - 1), random.NextInt(0, 300)});
            }
            const int goal = random.NextInt(0, city.graph.Num() - 1);
            const ShortestPaths expected = Dijkstra(city.graph, starts);
            const AStarResult found = search.Find(starts, goal);
            const AStarResult blind = search.Find(starts, goal, false);
            CHECK(found.time == expected.time[goal] && blind.time == expected.time[goal]);

            // The route must be real and take exactly that long.
            int start = -1;
            for (const StartPoint& s : starts)
            {
                start = s.intersection == found.route[0] && (start == -1 || s.time < start) ? s.time : start;
            }
            int time = start;
            for (int i = 1; i < found.route.Num(); ++i)
            {
                const int road = city.graph.RoadTime(found.route[i - 1], found.route[i]);
                CHECK(road > 0);
                time += road;
            }
            CHECK(found.route.Last() == goal && time == found.time);
            aStar += found.expanded;
            plain += blind.expanded;
        }
    }
    test::Print("    A* looked at %.1f junctions on average, Dijkstra at %.1f\n", double(aStar) / rounds, double(plain) / rounds);
    CHECK(aStar * 2 < plain); // the guess must really help
}

TEST(PoliceFollowTheirOrders)
{
    SeededRandom random(41);
    for (int seed = 0; seed < 40; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.cops = random.NextInt(2, 8);
        Game game(GenerateCity(settings), PoliceAI::Player, settings.cops);
        CHECK(game.Plan().kind == PlanKind::Orders);
        while (game.GetOutcome() == Outcome::Playing)
        {
            // Give some cops new orders, and leave the rest.
            for (int i = 0; i < game.Cops().Num(); ++i)
            {
                if (random.NextInt(0, 2) == 0)
                {
                    const int target = random.NextInt(-1, game.GetCity().graph.Num() - 1);
                    const AStarResult found = game.SetCopTarget(i, target);
                    CHECK(game.Orders()[i] == target);
                    CHECK(game.Plan().routeOfCop[i].Last() == game.Plan().targetOfCop[i]);
                    CHECK(found.time != Unreachable);
                }
            }
            const DynArray<int> targets = game.Plan().targetOfCop;
            const DynArray<DynArray<int>> routes = game.Plan().routeOfCop;
            game.MoveRobber(ChooseMove(game, RobberAI::Careful));
            for (int i = 0; i < game.Cops().Num(); ++i)
            {
                const Cop& cop = game.Cops()[i];
                // Every cop is still on its route.
                bool onRoute = false;
                for (const int place : routes[i])
                {
                    onRoute = onRoute || place == cop.at || place == cop.heading;
                }
                CHECK(onRoute);
                // An order that has been carried out is cleared.
                CHECK(game.GetOutcome() != Outcome::Playing || !(cop.IsStanding() && cop.at == targets[i]) || game.Orders()[i] == -1);
            }
        }
    }
}

namespace
{
    Game MakeGame(int seed, int cops, PoliceAI ai, int intersections)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.cops = cops;
        settings.intersections = intersections;
        FairCity fair = GenerateFairCity(settings, cops);
        return Game(std::move(fair.city), ai, cops);
    }
}

TEST(AlphaBetaGivesTheSameAnswerAsMinimax)
{
    long long withPruning = 0, without = 0;
    int compared = 0;
    for (int seed = 1; seed <= 30; ++seed)
    {
        Game game = MakeGame(seed, 3 + seed % 4, seed % 3 == 0 ? PoliceAI::Chase : PoliceAI::MinimumCut, 70);
        for (int turn = 0; turn < 3 && game.GetOutcome() == Outcome::Playing; ++turn)
        {
            SearchSettings fast, slow;
            fast.depth = slow.depth = 2;
            slow.alphaBeta = false;
            const SearchResult a = SearchRobberMove(game, fast);
            const SearchResult b = SearchRobberMove(game, slow);
            CHECK(a.value == b.value && a.move == b.move);
            CHECK(a.positions <= b.positions && b.cutoffs == 0);
            CHECK(game.CanMoveTo(a.move));
            withPruning += a.positions;
            without += b.positions;
            ++compared;
            game.MoveRobber(a.move);
        }
    }
    test::Print("    alpha-beta looked at %lld positions, plain minimax at %lld\n", withPruning, without);
    CHECK(compared > 50 && withPruning * 4 < without * 3);
}

TEST(MinimaxRobberTakesASafeExit)
{
    // If an exit is in the robber's safe area, it can always escape, and the
    // search must find a way that keeps it sure.
    int tried = 0;
    for (int seed = 0; seed < 300 && tried < 25; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.cops = 4;
        settings.intersections = 90;
        Game game(GenerateCity(settings), PoliceAI::MinimumCut, 4);
        if (!game.Plan().exitIsSafe)
        {
            continue;
        }
        ++tried;
        SearchSettings settingsSearch;
        settingsSearch.depth = 2;
        CHECK(SearchRobberMove(game, settingsSearch).value >= Sure);
        while (game.GetOutcome() == Outcome::Playing)
        {
            game.MoveRobber(SearchRobberMove(game, settingsSearch).move);
        }
        CHECK(game.GetOutcome() == Outcome::Escaped);
    }
    CHECK(tried == 25);
}

TEST(SearchStopsInTime)
{
    Game game = MakeGame(5, 6, PoliceAI::Player, 200);
    SearchSettings settings;
    settings.depth = 12;
    settings.timeLimitMs = 150;
    const SearchResult result = SearchRobberMove(game, settings);
    CHECK(game.CanMoveTo(result.move) && result.depth >= 1 && result.depth < 12);
}
