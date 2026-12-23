#pragma once

#include "DynArray.h"

#include <utility>

namespace cr
{
    // Keeps track of which items are connected, as groups that can be joined.
    // Each group is a tree, and its root is the group's name. Joining the
    // smaller group under the larger one and shortening paths as we walk them
    // keeps the trees almost flat, so both operations are nearly O(1).
    class UnionFind
    {
    public:
        explicit UnionFind(int itemCount)
        {
            for (int i = 0; i < itemCount; ++i)
            {
                parent.Add(i);
                size.Add(1);
            }
        }

        // The root of the item's group.
        int Find(int item)
        {
            while (parent[item] != item)
            {
                parent[item] = parent[parent[item]]; // skip a level for next time
                item = parent[item];
            }
            return item;
        }

        // Joins two groups. Returns false if they were already one group.
        bool Union(int a, int b)
        {
            a = Find(a);
            b = Find(b);
            if (a == b)
            {
                return false;
            }
            if (size[a] < size[b])
            {
                std::swap(a, b);
            }
            parent[b] = a;
            size[a] += size[b];
            return true;
        }

    private:
        DynArray<int> parent;
        DynArray<int> size;
    };
}
