// Plays whole games without graphics and checks the rules after every turn.

#include "ArrayStack.h"
#include "FairCity.h"
#include "Game.h"
#include "HashSet.h"
#include "ScriptedRobber.h"
#include "SeededRandom.h"
#include "TestFramework.h"
#include "TestHelpers.h"

using namespace cr;
using test::Contains;

namespace
{
    bool RoadblocksStopEveryRoute(const Game& game)
    {
        const City& city = game.GetCity();
        HashSet<int> blocked, exits, seen;
        blocked.AddAll(game.Plan().roadblocks);
        exits.AddAll(city.exits);
        seen.Add(game.Robber());
        ArrayStack<int> todo;
        todo.Push(game.Robber());
        while (!todo.IsEmpty())
        {
            const int at = todo.Pop();
            if (exits.Contains(at)) { return false; }
            for (const Road& road : city.graph.RoadsFrom(at))
            {
                if (!blocked.Contains(road.to) && seen.Add(road.to)) { todo.Push(road.to); }
            }
        }
        return true;
    }

    int RandomMove(const Game& game, SeededRandom& random)
    {
        const auto& roads = game.GetCity().graph.RoadsFrom(game.Robber());
        return roads[random.NextInt(0, roads.Num() - 1)].to;
    }
}

TEST(SealedCityNeverLetsTheRobberOut)
{
    SeededRandom random(30);
    int sealedGames = 0, escapes = 0;
    for (int seed = 0; seed < 400; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.intersections = 120;
        settings.cops = random.NextInt(2, 10);
        const int maxRoadblocks = random.NextInt(1, settings.cops);
        Game game(GenerateCity(settings), PoliceAI::MinimumCut, maxRoadblocks);
        const int style = seed % 3;
        bool sealed = false;
        while (game.GetOutcome() == Outcome::Playing)
        {
            const PolicePlan& plan = game.Plan();
            CHECK(!sealed || plan.kind == PlanKind::Sealed); // once sealed, always sealed
            sealed = plan.kind == PlanKind::Sealed;
            CHECK(plan.roadblocks.Num() <= maxRoadblocks);
            if (sealed)
            {
                CHECK(plan.roadblocks.Num() == plan.cutSize); // max-flow = min-cut
                CHECK(RoadblocksStopEveryRoute(game));
            }
            game.MoveRobber(style == 0 ? ChooseMove(game, RobberAI::Careful)
                          : style == 1 ? ChooseMove(game, RobberAI::Direct)
                          : RandomMove(game, random));
        }
        sealedGames += sealed;
        escapes += game.GetOutcome() == Outcome::Escaped;
        CHECK(!(sealed && game.GetOutcome() == Outcome::Escaped));
    }
    CHECK(sealedGames > 50 && escapes > 50); // the test covers both cases
}

// The game shows this to the player, so it must match what the police really do.
TEST(PoliceThinkingMatchesTheirPlan)
{
    SeededRandom random(32);
    int sealedAtOnce = 0, sealedSecondTry = 0, keptSeal = 0, intercepts = 0;
    for (int seed = 0; seed < 300; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.cops = random.NextInt(2, 10);
        Game game(GenerateCity(settings), PoliceAI::MinimumCut, settings.cops);
        bool sealed = false;
        while (game.GetOutcome() == Outcome::Playing)
        {
            const PolicePlan& plan = game.Plan();
            const PoliceThinking& thinking = plan.thinking;
            CHECK(thinking.lookedForCut == !sealed);
            CHECK(sealed || thinking.cut.possible == !plan.exitIsSafe);
            CHECK(thinking.likelyRoutes.Num() == (plan.kind == PlanKind::Intercept ? game.GetCity().exits.Num() : 0));
            if (!plan.roadblocks.IsEmpty())
            {
                const Assignment& last = thinking.assignments.Last();
                CHECK(last.inTime && last.places.Num() == plan.roadblocks.Num());
                for (int i = 0; i < last.places.Num(); ++i)
                {
                    CHECK(last.places[i] == plan.roadblocks[i]);
                    CHECK(plan.targetOfCop[last.copOfPlace[i]] == last.places[i]);
                    CHECK(last.cost[i][last.copOfPlace[i]] <= plan.robberTime[last.places[i]]);
                }
            }
            for (const LikelyRoute& likely : thinking.likelyRoutes)
            {
                CHECK(likely.route[0] == game.Robber());
                const bool listed = Contains(plan.roadblocks, likely.roadblock);
                CHECK(listed == (likely.roadblock != -1));
            }
            intercepts += plan.kind == PlanKind::Intercept;
            if (plan.kind == PlanKind::Sealed)
            {
                keptSeal += sealed;
                sealedAtOnce += !sealed && thinking.assignments.Num() == 1;
                sealedSecondTry += !sealed && thinking.assignments.Num() == 2;
                sealed = true;
            }
            game.MoveRobber(ChooseMove(game, seed % 2 ? RobberAI::Careful : RobberAI::Direct));
        }
    }
    CHECK(sealedAtOnce > 10 && sealedSecondTry > 0 && keptSeal > 10 && intercepts > 10); // the test covers every case
}

TEST(SafeExitMeansTheRobberEscapes)
{
    int tried = 0;
    for (int seed = 0; seed < 400; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.cops = 4;
        Game game(GenerateCity(settings), seed % 2 ? PoliceAI::MinimumCut : PoliceAI::Chase, 4);
        if (!game.Plan().exitIsSafe) { continue; }
        ++tried;
        while (game.GetOutcome() == Outcome::Playing) { game.MoveRobber(ChooseMove(game, RobberAI::Careful)); }
        CHECK(game.GetOutcome() == Outcome::Escaped);
    }
    CHECK(tried > 50);
}

TEST(CopsDriveExactlyAsLongAsTheRobber)
{
    SeededRandom random(31);
    for (int seed = 0; seed < 100; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        Game game(GenerateCity(settings), seed % 2 ? PoliceAI::MinimumCut : PoliceAI::Chase, 6);
        while (game.GetOutcome() == Outcome::Playing)
        {
            const int before = game.TimePassed();
            const DynArray<int> targets = game.Plan().targetOfCop;
            game.MoveRobber(RandomMove(game, random));
            const int turnTime = game.TimePassed() - before;
            for (int i = 0; i < game.Cops().Num(); ++i)
            {
                const Cop& cop = game.Cops()[i];
                int driven = 0;
                for (const DriveLeg& leg : game.LastDrives()[i])
                {
                    const int length = game.GetCity().graph.RoadTime(leg.from, leg.to);
                    CHECK(length > 0 && leg.startedAt >= 0 && leg.startedAt + leg.duration <= length);
                    driven += leg.duration;
                }
                const bool hasReasonToStop = cop.IsStanding() && (cop.at == targets[i] || cop.at == game.Robber());
                CHECK(driven == turnTime || (driven < turnTime && hasReasonToStop));
            }
        }
    }
}

TEST(FairCitiesAreFairAndRepeatable)
{
    for (int seed = 0; seed < 25; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        const FairCity first = GenerateFairCity(settings, settings.cops);
        const FairCity second = GenerateFairCity(settings, settings.cops);
        CHECK(first.found && CheckBalance(first.city, settings.cops) == Balance::Fair);
        CHECK(first.seed == second.seed && first.city.roads.Num() == second.city.roads.Num());
    }
}

TEST(MeetingACopOnTheRoadIsCaught)
{
    // dead end (2) --50-- bank (0) --300-- cop (1) --100-- exit (3)
    const auto makeGame = []()
    {
        City city;
        city.positions.Resize(4);
        city.graph = Graph(4);
        city.graph.AddRoad(0, 2, 50);
        city.graph.AddRoad(0, 1, 300);
        city.graph.AddRoad(1, 3, 100);
        city.exits.Add(3);
        city.copStarts.Add(1);
        return Game(std::move(city), PoliceAI::Chase, 1);
    };

    // The cop starts driving towards the bank, so two short trips later it is
    // 100 along the road. Entering that road means meeting it head-on.
    Game game = makeGame();
    game.MoveRobber(2);
    game.MoveRobber(0);
    CHECK(game.GetOutcome() == Outcome::Playing);
    CHECK(game.Cops()[0].at == 1 && game.Cops()[0].heading == 0 && game.Cops()[0].timeLeft == 200);
    game.MoveRobber(1);
    CHECK(game.GetOutcome() == Outcome::Caught);

    // Driving to a place where a cop is waiting is also caught.
    Game other = makeGame();
    other.MoveRobber(1);
    CHECK(other.GetOutcome() == Outcome::Caught);
}

// Undo keeps the state before every turn on a stack. Taking turns back must
// give exactly the old game, and playing the same moves again the same game.
TEST(UndoRestoresEveryTurn)
{
    SeededRandom random(33);
    int undone = 0;
    for (int seed = 0; seed < 60; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        settings.cops = random.NextInt(2, 8);
        const PoliceAI ai = seed % 3 == 0 ? PoliceAI::Chase : seed % 3 == 1 ? PoliceAI::MinimumCut : PoliceAI::Player;
        Game game(GenerateCity(settings), ai, settings.cops);
        ArrayStack<GameState> history;
        ArrayStack<int> moves;
        DynArray<int> orderCop, orderTarget; // police mode: one order before each turn
        while (game.GetOutcome() == Outcome::Playing)
        {
            if (ai == PoliceAI::Player)
            {
                orderCop.Add(random.NextInt(0, game.Cops().Num() - 1));
                orderTarget.Add(random.NextInt(0, game.GetCity().graph.Num() - 1));
                game.SetCopTarget(orderCop.Last(), orderTarget.Last());
            }
            history.Push(game.SaveState());
            const int move = ChooseMove(game, RobberAI::Careful);
            moves.Push(move);
            game.MoveRobber(move);
        }
        const GameState end = game.SaveState();

        // Take back every turn, newest first.
        DynArray<GameState> redo;
        while (!history.IsEmpty())
        {
            redo.Add(game.SaveState());
            game.LoadState(history.Pop());
            ++undone;
            CHECK(game.GetOutcome() == Outcome::Playing);
        }
        CHECK(game.Turn() == 0 && game.Robber() == game.GetCity().bank);

        // Playing the same moves again gives the same game, turn by turn.
        DynArray<int> order;
        while (!moves.IsEmpty())
        {
            order.Add(moves.Pop());
        }
        for (int i = order.Num() - 1; i >= 0; --i)
        {
            if (ai == PoliceAI::Player)
            {
                const int turn = order.Num() - 1 - i;
                game.SetCopTarget(orderCop[turn], orderTarget[turn]);
            }
            game.MoveRobber(order[i]);
            const GameState& expected = redo[i];
            CHECK(game.Robber() == expected.robber && game.Turn() == expected.turn && game.TimePassed() == expected.timePassed);
            for (int c = 0; c < game.Cops().Num(); ++c)
            {
                CHECK(game.Cops()[c].at == expected.cops[c].at && game.Cops()[c].heading == expected.cops[c].heading
                    && game.Cops()[c].timeLeft == expected.cops[c].timeLeft);
            }
        }
        CHECK(game.GetOutcome() == end.outcome && game.Turn() == end.turn);
    }
    CHECK(undone > 300);
}
