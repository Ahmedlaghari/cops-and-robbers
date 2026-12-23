#include "TestFramework.h"

#include "DynArray.h"
#include "TextBuffer.h"

#include <atomic>
#include <chrono>
#include <thread>

int main()
{
    cr::DynArray<test::Case*> cases;
    for (test::Case* c = test::First(); c; c = c->next)
    {
        cases.Add(c);
    }

    struct Result
    {
        bool ok = false;
        cr::TextBuffer output;
        double seconds = 0;
    };
    cr::DynArray<Result> results;
    results.Resize(cases.Num());

    // Every thread takes the next test that nobody has started yet.
    std::atomic<int> next{0};
    const auto worker = [&]()
    {
        for (int i = next++; i < cases.Num(); i = next++)
        {
            test::Failures() = 0;
            test::Output().Clear();
            const auto start = std::chrono::steady_clock::now();
            cases[i]->run();
            results[i].seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            results[i].ok = test::Failures() == 0;
            results[i].output = test::Output();
        }
    };
    const auto start = std::chrono::steady_clock::now();
    const unsigned threads = std::thread::hardware_concurrency() > 0 ? std::thread::hardware_concurrency() : 1;
    cr::DynArray<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
    {
        pool.Add(std::thread(worker));
    }
    for (std::thread& thread : pool)
    {
        thread.join();
    }
    const double total = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

    int failed = 0;
    for (int i = 0; i < cases.Num(); ++i)
    {
        std::printf("%s[%s] %s (%.2f s)\n", results[i].output.CStr(), results[i].ok ? "pass" : "FAIL", cases[i]->name, results[i].seconds);
        failed += results[i].ok ? 0 : 1;
    }
    std::printf("%d tests, %d failed, %.1f s on %u threads\n", cases.Num(), failed, total, threads);
    return (failed > 0 || cases.IsEmpty()) ? 1 : 0;
}
