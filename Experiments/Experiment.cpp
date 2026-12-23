// Plays many games with scripted robbers and measures how the police do.
// The games run on all processor cores at once; the timings run alone, so
// they are not slowed down by the rest.
// Writes three files into the folder given as the first argument:
//   games.csv    one line per game
//   summary.csv  how often the robber was stopped, per setup
//   timing.csv   how long generation and one police turn take as cities grow

#include "FairCity.h"
#include "Game.h"
#include "ScriptedRobber.h"
#include "TextBuffer.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

using namespace cr;

namespace
{
    const char* Name(PoliceAI ai) { return ai == PoliceAI::MinimumCut ? "min-cut" : "chase"; }
    const char* Name(RobberAI ai) { return ai == RobberAI::Direct ? "direct" : ai == RobberAI::Careful ? "careful" : "minimax"; }
    const char* Name(Outcome outcome)
    {
        switch (outcome)
        {
        case Outcome::Escaped: return "escaped";
        case Outcome::Caught: return "caught";
        case Outcome::Surrounded: return "surrounded";
        case Outcome::OutOfTime: return "out of time";
        default: return "playing";
        }
    }

    std::FILE* OpenFile(const TextBuffer& path)
    {
        std::FILE* file = nullptr;
#ifdef _MSC_VER
        if (fopen_s(&file, path.CStr(), "w") != 0) { file = nullptr; }
#else
        file = std::fopen(path.CStr(), "w");
#endif
        if (!file)
        {
            std::printf("cannot write %s\n", path.CStr());
            std::exit(1);
        }
        return file;
    }

    double Milliseconds(std::chrono::steady_clock::time_point since)
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count();
    }

    struct Setup
    {
        bool fairOnly;
        int cops;
        RobberAI robber;
        PoliceAI police;
        int cities;
    };

    struct GameResult
    {
        bool played = false; // false if no fair city was found
        std::uint64_t seed = 0;
        Outcome outcome = Outcome::Playing;
        int turns = 0;
        int time = 0;
    };

    GameResult PlayOne(const Setup& setup, int index)
    {
        // Both police AIs play exactly the same cities.
        CitySettings settings;
        settings.seed = static_cast<std::uint64_t>(index + 1);
        settings.cops = setup.cops;
        FairCity fair;
        if (setup.fairOnly)
        {
            fair = GenerateFairCity(settings, setup.cops);
            if (!fair.found) { return {}; }
        }
        else
        {
            fair.city = GenerateCity(settings);
            fair.seed = settings.seed;
        }
        Game game(std::move(fair.city), setup.police, setup.cops);
        while (game.GetOutcome() == Outcome::Playing) { game.MoveRobber(ChooseMove(game, setup.robber)); }
        return {true, fair.seed, game.GetOutcome(), game.Turn(), game.TimePassed()};
    }

    void PlayGames(const TextBuffer& folder, int citiesPerSetup)
    {
        DynArray<Setup> setups;
        for (const bool fairOnly : {false, true})
        for (const int cops : {2, 4, 6, 8, 10})
        for (const RobberAI robber : {RobberAI::Direct, RobberAI::Careful, RobberAI::Minimax})
        for (const PoliceAI police : {PoliceAI::Chase, PoliceAI::MinimumCut})
        {
            // The minimax robber thinks for about 20 ms a move, so it plays
            // only fair cities, and a third as many.
            if (robber == RobberAI::Minimax && !fairOnly)
            {
                continue;
            }
            setups.Add({fairOnly, cops, robber, police, robber == RobberAI::Minimax ? citiesPerSetup / 3 : citiesPerSetup});
        }

        // Every game is independent, so they are shared out over all processor
        // cores. Each thread takes the next game nobody has started. The files
        // are written afterwards, in the same order as before.
        struct Task
        {
            int setup, city;
        };
        DynArray<Task> tasks;
        DynArray<DynArray<GameResult>> results;
        results.Resize(setups.Num());
        for (int s = 0; s < setups.Num(); ++s)
        {
            results[s].Resize(setups[s].cities);
            for (int i = 0; i < setups[s].cities; ++i)
            {
                tasks.Add({s, i});
            }
        }
        std::atomic<int> next{0}, finished{0};
        const auto worker = [&]()
        {
            for (int t = next++; t < tasks.Num(); t = next++)
            {
                results[tasks[t].setup][tasks[t].city] = PlayOne(setups[tasks[t].setup], tasks[t].city);
                const int done = ++finished;
                if (done % 500 == 0)
                {
                    std::printf("  %d of %d games played\n", done, tasks.Num());
                }
            }
        };
        const unsigned threads = std::thread::hardware_concurrency() > 0 ? std::thread::hardware_concurrency() : 1;
        std::printf("Playing %d games on %u threads...\n", tasks.Num(), threads);
        DynArray<std::thread> pool;
        for (unsigned i = 0; i < threads; ++i)
        {
            pool.Add(std::thread(worker));
        }
        for (std::thread& thread : pool)
        {
            thread.join();
        }

        std::FILE* games = OpenFile(folder + "/games.csv");
        std::FILE* summary = OpenFile(folder + "/summary.csv");
        std::fprintf(games, "cities,cops,robber,police,seed,outcome,turns,time\n");
        std::fprintf(summary, "cities,cops,robber,police,games,escaped,caught,surrounded,out of time,stopped percent,average turns\n");
        std::printf("%-5s %4s %-8s %-8s %8s %7s\n", "city", "cops", "robber", "police", "stopped", "turns");
        for (int s = 0; s < setups.Num(); ++s)
        {
            const Setup& setup = setups[s];
            const char* cities = setup.fairOnly ? "fair" : "any";
            int count[5] = {};
            int turns = 0, played = 0;
            for (const GameResult& game : results[s])
            {
                if (!game.played) { continue; }
                ++count[static_cast<int>(game.outcome)];
                turns += game.turns;
                ++played;
                std::fprintf(games, "%s,%d,%s,%s,%llu,%s,%d,%d\n", cities, setup.cops, Name(setup.robber), Name(setup.police),
                    static_cast<unsigned long long>(game.seed), Name(game.outcome), game.turns, game.time);
            }
            if (played == 0)
            {
                std::printf("%-5s %4d: no fair city found\n", cities, setup.cops);
                continue;
            }
            const double stopped = 100.0 * (played - count[static_cast<int>(Outcome::Escaped)]) / played;
            std::fprintf(summary, "%s,%d,%s,%s,%d,%d,%d,%d,%d,%.1f,%.1f\n", cities, setup.cops, Name(setup.robber), Name(setup.police),
                played, count[1], count[2], count[3], count[4], stopped, static_cast<double>(turns) / played);
            std::printf("%-5s %4d %-8s %-8s %7.1f%% %7.1f  (%d games, %d out of time)\n", cities, setup.cops,
                Name(setup.robber), Name(setup.police), stopped, static_cast<double>(turns) / played, played, count[4]);
        }
        std::fclose(games);
        std::fclose(summary);
    }

    void MeasureTime(const TextBuffer& folder)
    {
        std::FILE* timing = OpenFile(folder + "/timing.csv");
        std::fprintf(timing, "intersections,roads,generate ms,police turn ms,dijkstra ms\n");
        std::printf("\n%13s %7s %12s %15s %12s\n", "intersections", "roads", "generate ms", "police turn ms", "dijkstra ms");
        for (const int size : {100, 200, 500, 1000, 2000, 3000, 5000})
        {
            constexpr int Repeats = 10;
            double generate = 0, turn = 0, dijkstra = 0;
            long long intersections = 0, roads = 0;
            for (int i = 0; i < Repeats; ++i)
            {
                CitySettings settings;
                settings.seed = static_cast<std::uint64_t>(i + 1);
                settings.intersections = size;
                settings.cops = 10;
                auto start = std::chrono::steady_clock::now();
                const City city = GenerateCity(settings);
                generate += Milliseconds(start);
                intersections += city.positions.Num();
                roads += city.roads.Num();

                DynArray<Cop> cops;
                for (const int at : city.copStarts) { Cop cop; cop.at = at; cops.Add(cop); }
                start = std::chrono::steady_clock::now();
                const PolicePlan plan = PlanMinimumCut({city.graph, city.exits, city.bank, cops, 10}, nullptr);
                turn += Milliseconds(start);

                DynArray<StartPoint> from;
                from.Add({city.bank, 0});
                start = std::chrono::steady_clock::now();
                const ShortestPaths paths = Dijkstra(city.graph, from);
                dijkstra += Milliseconds(start);
                if (plan.robberTime[city.exits[0]] != paths.time[city.exits[0]]) { std::printf("times differ!\n"); }
            }
            std::fprintf(timing, "%lld,%lld,%.3f,%.3f,%.3f\n", intersections / Repeats, roads / Repeats, generate / Repeats, turn / Repeats, dijkstra / Repeats);
            std::printf("%13lld %7lld %12.2f %15.2f %12.3f\n", intersections / Repeats, roads / Repeats, generate / Repeats, turn / Repeats, dijkstra / Repeats);
        }
        std::fclose(timing);
    }
}

int main(int argumentCount, char** arguments)
{
    const TextBuffer folder(argumentCount > 1 ? arguments[1] : ".");
    PlayGames(folder, argumentCount > 2 ? std::atoi(arguments[2]) : 300);
    MeasureTime(folder);
    return 0;
}
