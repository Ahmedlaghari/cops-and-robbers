// Each structure runs thousands of random operations next to the standard
// library version and must agree after every step. The standard library is
// used only here, as an independent answer to compare with: checking our
// structures against themselves would prove nothing.

#include "ArrayStack.h"
#include "BinaryHeap.h"
#include "DynArray.h"
#include "HashSet.h"
#include "HashTable.h"
#include "MergeSort.h"
#include "RingQueue.h"
#include "SeededRandom.h"
#include "TestFramework.h"
#include "TextBuffer.h"
#include "Tracked.h"

#include <algorithm>
#include <climits>
#include <deque>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace cr;

TEST(DynArrayMatchesVector)
{
    {
        SeededRandom random(1);
        DynArray<Tracked> ours;
        std::vector<Tracked> expected;
        for (int step = 0; step < 5000; ++step)
        {
            const int action = random.NextInt(0, 9);
            if (action < 6)
            {
                const int value = random.NextInt(-1000, 1000);
                ours.Add(value);
                expected.push_back(value);
            }
            else if (action < 8 && !expected.empty())
            {
                ours.RemoveLast();
                expected.pop_back();
            }
            else if (action == 8 && !expected.empty())
            {
                const int index = random.NextInt(0, ours.Num() - 1);
                ours.RemoveAtSwap(index);
                expected[index] = expected.back();
                expected.pop_back();
            }
            else if (action == 9 && random.NextInt(0, 20) == 0)
            {
                const int size = random.NextInt(0, 200);
                ours.Resize(size, 7);
                expected.resize(size, 7);
            }
            CHECK(ours.Num() == static_cast<int>(expected.size()));
        }
        CHECK(std::equal(ours.begin(), ours.end(), expected.begin(), expected.end()));
    }
    CHECK(Tracked::alive == 0);
}

TEST(DynArrayCopiesAndMoves)
{
    {
        DynArray<Tracked> a;
        for (int i = 0; i < 20; ++i) { a.Add(i); }

        DynArray<Tracked> copy = a;
        copy[0] = 99;
        CHECK(a[0].value == 0 && copy.Num() == 20);

        DynArray<Tracked> moved = std::move(copy);
        CHECK(moved.Num() == 20 && moved[0].value == 99 && copy.Num() == 0);

        const DynArray<Tracked>& same = a;
        a = same; // self-assignment
        CHECK(a.Num() == 20 && a[19].value == 19);

        // Adding an element of the array to itself while it grows.
        DynArray<Tracked> full;
        for (int i = 0; i < 8; ++i) { full.Add(i + 5); }
        full.Add(full[0]);
        CHECK(full[8].value == 5);
    }
    CHECK(Tracked::alive == 0);
}

TEST(RandomIsRepeatableAndMatchesReference)
{
    // Published output of SplitMix64 for this seed.
    SeededRandom random(1234567);
    CHECK(random.Next() == 6457827717110365317ull);
    CHECK(random.Next() == 3203168211198807973ull);
    CHECK(random.Next() == 9817491932198370423ull);
}

TEST(RandomRangesAreCorrectAndEven)
{
    SeededRandom random(2);
    int seen[6] = {};
    for (int i = 0; i < 60000; ++i)
    {
        const int value = random.NextInt(-2, 3);
        CHECK(value >= -2 && value <= 3);
        ++seen[value + 2];
        const double d = random.NextDouble(5.0, 6.0);
        CHECK(d >= 5.0 && d < 6.0);
    }
    for (int times : seen)
    {
        CHECK(times > 9500 && times < 10500); // about 10000 each
    }
    CHECK(random.NextInt(4, 4) == 4);
    random.NextInt(INT_MIN, INT_MAX); // the widest range must not overflow
}

TEST(MergeSortMatchesStableSort)
{
    struct Item { int key; int originalIndex; };
    const auto byKey = [](const Item& a, const Item& b) { return a.key < b.key; };

    SeededRandom random(3);
    for (int size = 0; size < 300; ++size)
    {
        DynArray<Item> ours;
        std::vector<Item> expected;
        for (int i = 0; i < size; ++i)
        {
            const Item item{random.NextInt(0, 20), i}; // few keys, so many ties
            ours.Add(item);
            expected.push_back(item);
        }
        MergeSort(ours, byKey);
        std::stable_sort(expected.begin(), expected.end(), byKey);
        bool same = true;
        for (int i = 0; i < size; ++i)
        {
            same = same && ours[i].key == expected[i].key && ours[i].originalIndex == expected[i].originalIndex;
        }
        CHECK(same);
    }
}

TEST(StackMatchesVector)
{
    {
        SeededRandom random(4);
        ArrayStack<Tracked> ours;
        std::vector<int> expected;
        for (int step = 0; step < 5000; ++step)
        {
            if (expected.empty() || random.NextInt(0, 2) > 0)
            {
                ours.Push(step);
                expected.push_back(step);
            }
            else
            {
                CHECK(ours.Top().value == expected.back());
                CHECK(ours.Pop().value == expected.back());
                expected.pop_back();
            }
            CHECK(ours.Num() == static_cast<int>(expected.size()));
        }
    }
    CHECK(Tracked::alive == 0);
}

TEST(QueueMatchesDeque)
{
    {
        SeededRandom random(5);
        RingQueue<Tracked> ours;
        std::deque<int> expected;
        for (int step = 0; step < 20000; ++step)
        {
            // Alternate between mostly filling and mostly emptying, so the
            // circle wraps around and grows many times.
            const bool filling = (step / 500) % 2 == 0;
            if (expected.empty() || random.NextInt(0, 9) < (filling ? 6 : 4))
            {
                ours.Push(step);
                expected.push_back(step);
            }
            else
            {
                CHECK(ours.Front().value == expected.front());
                CHECK(ours.Pop().value == expected.front());
                expected.pop_front();
            }
            CHECK(ours.Num() == static_cast<int>(expected.size()));
        }
    }
    CHECK(Tracked::alive == 0);
}

TEST(HeapMatchesPriorityQueue)
{
    {
        SeededRandom random(6);
        BinaryHeap<Tracked> ours;
        std::priority_queue<int, std::vector<int>, std::greater<int>> expected;
        for (int step = 0; step < 20000; ++step)
        {
            if (expected.empty() || random.NextInt(0, 9) < 5)
            {
                const int value = random.NextInt(0, 500);
                ours.Push(value);
                expected.push(value);
            }
            else
            {
                CHECK(ours.Top().value == expected.top());
                CHECK(ours.Pop().value == expected.top());
                expected.pop();
            }
            CHECK(ours.Num() == static_cast<int>(expected.size()));
        }
        while (!expected.empty())
        {
            CHECK(ours.Pop().value == expected.top());
            expected.pop();
        }
        CHECK(ours.IsEmpty());
    }
    CHECK(Tracked::alive == 0);
}

namespace
{
    // Puts everything in 3 buckets at most, to test long chains.
    struct BadHash
    {
        std::uint64_t operator()(int key) const { return static_cast<std::uint64_t>(key % 3 + 3); }
    };

    template <typename Hasher>
    void CompareWithUnorderedMap(std::uint64_t seed)
    {
        SeededRandom random(seed);
        HashTable<int, Tracked, Hasher> ours;
        std::unordered_map<int, int> expected;
        for (int step = 0; step < 20000; ++step)
        {
            const int key = random.NextInt(-150, 150);
            const int action = random.NextInt(0, 9);
            if (action < 4)
            {
                ours.Set(key, step);
                expected[key] = step;
            }
            else if (action < 5)
            {
                CHECK(ours.FindOrAdd(key).value == expected[key]);
            }
            else if (action < 8)
            {
                CHECK(ours.Remove(key) == (expected.erase(key) == 1));
            }
            else
            {
                const Tracked* found = ours.Find(key);
                const auto it = expected.find(key);
                CHECK((found != nullptr) == (it != expected.end()));
                CHECK(!found || found->value == it->second);
            }
            if (random.NextInt(0, 5000) == 0)
            {
                ours.Clear();
                expected.clear();
            }
            CHECK(ours.Num() == static_cast<int>(expected.size()));
        }
        int visited = 0;
        ours.ForEach([&](int key, const Tracked& value)
        {
            ++visited;
            CHECK(expected.count(key) == 1 && expected[key] == value.value);
        });
        CHECK(visited == ours.Num());
    }
}

TEST(HashTableMatchesUnorderedMap)
{
    CompareWithUnorderedMap<IntegerHash>(7);
    CHECK(Tracked::alive == 0);
    CompareWithUnorderedMap<BadHash>(8);
    CHECK(Tracked::alive == 0);
}

TEST(HashSetMatchesUnorderedSet)
{
    SeededRandom random(9);
    HashSet<int> ours;
    std::unordered_set<int> expected;
    for (int step = 0; step < 20000; ++step)
    {
        const int key = random.NextInt(-200, 200);
        const int action = random.NextInt(0, 9);
        if (action < 4)
        {
            CHECK(ours.Add(key) == expected.insert(key).second);
        }
        else if (action < 7)
        {
            CHECK(ours.Remove(key) == (expected.erase(key) == 1));
        }
        else
        {
            CHECK(ours.Contains(key) == (expected.count(key) == 1));
        }
        if (random.NextInt(0, 5000) == 0)
        {
            ours.Clear();
            expected.clear();
        }
        CHECK(ours.Num() == static_cast<int>(expected.size()));
    }
    int visited = 0;
    ours.ForEach([&](int key)
    {
        ++visited;
        CHECK(expected.count(key) == 1);
    });
    CHECK(visited == ours.Num());
}

TEST(TextBufferMatchesString)
{
    SeededRandom random(10);
    TextBuffer ours;
    std::string expected;
    const char* const pieces[] = {"", "a", "cops", " and ", "robbers/", "0123456789"};
    for (int step = 0; step < 3000; ++step)
    {
        const int action = random.NextInt(0, 19);
        if (action == 0)
        {
            ours.Clear();
            expected.clear();
        }
        else if (action == 1)
        {
            // Copies and moves must keep the text, and leave the old one usable.
            TextBuffer copy = ours;
            TextBuffer moved = static_cast<TextBuffer&&>(copy);
            CHECK(copy.IsEmpty() && copy == "");
            copy += "x";
            CHECK(copy == "x");
            ours = moved + "";
        }
        else
        {
            const char* piece = pieces[random.NextInt(0, 5)];
            ours += piece;
            expected += piece;
        }
        CHECK(ours.Length() == static_cast<int>(expected.size()));
        CHECK(expected == ours.CStr());
        CHECK(ours == expected.c_str());
    }
}
