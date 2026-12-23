#pragma once

#include "BitMix.h"
#include "DynArray.h"

#include <cstdint>
#include <type_traits>
#include <utility>

namespace cr
{
    // Default hash, for whole-number keys. For other keys, pass your own
    // struct with the same operator() as the Hasher of HashTable.
    struct IntegerHash
    {
        template <typename Key>
        std::uint64_t operator()(const Key& key) const
        {
            static_assert(std::is_integral_v<Key>, "this key type needs its own Hasher");
            return MixBits(static_cast<std::uint64_t>(key));
        }
    };

    // Maps keys to values, using chaining: each bucket is a linked list of
    // the entries whose hash landed there. When there are more entries than
    // buckets, the number of buckets doubles, so chains stay short.
    //
    //   Find, Set, FindOrAdd, Remove   O(1) average, O(n) worst case
    //
    // Pointers and references to values stay valid until that key is removed.
    template <typename Key, typename Value, typename Hasher = IntegerHash>
    class HashTable
    {
    public:
        HashTable() = default;
        HashTable(const HashTable&) = delete;
        HashTable& operator=(const HashTable&) = delete;
        ~HashTable() { Clear(); }

        int Num() const { return count; }
        bool IsEmpty() const { return count == 0; }
        bool Contains(const Key& key) const { return FindEntry(key) != nullptr; }

        // Returns nullptr if the key is not in the table.
        Value* Find(const Key& key)
        {
            Entry* entry = FindEntry(key);
            return entry ? &entry->value : nullptr;
        }
        const Value* Find(const Key& key) const
        {
            const Entry* entry = FindEntry(key);
            return entry ? &entry->value : nullptr;
        }

        // Returns the value for the key, adding Value() first if it is missing.
        Value& FindOrAdd(const Key& key)
        {
            if (Entry* entry = FindEntry(key))
            {
                return entry->value;
            }
            if (count == buckets.Num())
            {
                Rehash(count == 0 ? 8 : count * 2);
            }
            Entry*& head = buckets[BucketOf(key)];
            head = new Entry{key, Value(), head};
            ++count;
            return head->value;
        }

        // Adds the key, or replaces its value if it is already there.
        void Set(const Key& key, Value value)
        {
            FindOrAdd(key) = std::move(value);
        }

        // Returns false if the key was not in the table.
        bool Remove(const Key& key)
        {
            if (count == 0)
            {
                return false;
            }
            // "link" is whatever points at the entry: the bucket itself, or
            // the previous entry's "next". Changing it unlinks the entry.
            Entry** link = &buckets[BucketOf(key)];
            while (*link && !((*link)->key == key))
            {
                link = &(*link)->next;
            }
            if (!*link)
            {
                return false;
            }
            Entry* removed = *link;
            *link = removed->next;
            delete removed;
            --count;
            return true;
        }

        void Clear()
        {
            for (Entry*& head : buckets)
            {
                while (head)
                {
                    Entry* next = head->next;
                    delete head;
                    head = next;
                }
            }
            count = 0;
        }

        // Calls visit(key, value) for every entry, in no useful order.
        template <typename Visitor>
        void ForEach(Visitor visit) const
        {
            for (const Entry* head : buckets)
            {
                for (const Entry* entry = head; entry; entry = entry->next)
                {
                    visit(entry->key, entry->value);
                }
            }
        }

    private:
        struct Entry
        {
            Key key;
            Value value;
            Entry* next;
        };

        int BucketOf(const Key& key) const
        {
            return static_cast<int>(Hasher()(key) % static_cast<std::uint64_t>(buckets.Num()));
        }

        Entry* FindEntry(const Key& key) const
        {
            if (count == 0)
            {
                return nullptr;
            }
            Entry* entry = buckets[BucketOf(key)];
            while (entry && !(entry->key == key))
            {
                entry = entry->next;
            }
            return entry;
        }

        // Relinks every entry into a larger set of buckets. The entries
        // themselves do not move in memory.
        void Rehash(int newBucketCount)
        {
            DynArray<Entry*> oldBuckets = std::move(buckets);
            buckets = DynArray<Entry*>();
            buckets.Resize(newBucketCount, nullptr);
            for (Entry* entry : oldBuckets)
            {
                while (entry)
                {
                    Entry* next = entry->next;
                    Entry*& head = buckets[BucketOf(entry->key)];
                    entry->next = head;
                    head = entry;
                    entry = next;
                }
            }
        }

        DynArray<Entry*> buckets;
        int count = 0;
    };
}
