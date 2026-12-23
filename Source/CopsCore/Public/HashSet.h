#pragma once

#include "HashTable.h"

namespace cr
{
    // A set of keys with no values: "is this key in the set?".
    //
    // Built on HashTable (chaining), so every key lands in a bucket chosen by
    // its hash and each bucket is a short linked list.
    //
    //   Add, Contains, Remove   O(1) average, O(n) worst case
    //
    // Used where the standard library's std::set / std::unordered_set would be.
    template <typename Key, typename Hasher = IntegerHash>
    class HashSet
    {
    public:
        HashSet() = default;
        HashSet(const HashSet&) = delete;
        HashSet& operator=(const HashSet&) = delete;

        int Num() const { return table.Num(); }
        bool IsEmpty() const { return table.IsEmpty(); }
        bool Contains(const Key& key) const { return table.Contains(key); }

        // Returns true if the key was new, false if it was already there.
        bool Add(const Key& key)
        {
            const int before = table.Num();
            table.FindOrAdd(key);
            return table.Num() != before;
        }

        // Adds every key of a container that works with "for (key : keys)".
        template <typename Keys>
        void AddAll(const Keys& keys)
        {
            for (const Key& key : keys)
            {
                Add(key);
            }
        }

        // Returns false if the key was not in the set.
        bool Remove(const Key& key) { return table.Remove(key); }

        void Clear() { table.Clear(); }

        // Calls visit(key) for every key, in no useful order.
        template <typename Visitor>
        void ForEach(Visitor visit) const
        {
            table.ForEach([&](const Key& key, const bool&) { visit(key); });
        }

    private:
        HashTable<Key, bool, Hasher> table;
    };
}
