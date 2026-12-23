#pragma once

#include "DynArray.h"

#include <utility>

namespace cr
{
    // Text that grows as you add to it, used where std::string would be.
    //
    // The characters sit in a DynArray<char> with a '\0' always kept at the
    // end, so CStr() can be handed straight to printf or fopen.
    //
    //   Append   O(length of what is added), amortised
    //   CStr     O(1)
    class TextBuffer
    {
    public:
        TextBuffer() { chars.Add('\0'); }
        TextBuffer(const char* text) : TextBuffer() { Append(text); }

        // Moving leaves the other buffer empty but still usable.
        TextBuffer(const TextBuffer&) = default;
        TextBuffer& operator=(const TextBuffer&) = default;
        TextBuffer(TextBuffer&& other) : chars(std::move(other.chars)) { other.Clear(); }
        TextBuffer& operator=(TextBuffer&& other)
        {
            if (this != &other)
            {
                chars = std::move(other.chars);
                other.Clear();
            }
            return *this;
        }

        int Length() const { return chars.Num() - 1; }
        bool IsEmpty() const { return Length() == 0; }
        const char* CStr() const { return chars.begin(); }

        void Append(const char* text)
        {
            chars.RemoveLast(); // the old '\0'
            for (; *text != '\0'; ++text)
            {
                chars.Add(*text);
            }
            chars.Add('\0');
        }

        void Append(const TextBuffer& other) { Append(other.CStr()); }

        TextBuffer& operator+=(const char* text)
        {
            Append(text);
            return *this;
        }

        // Removes the text but keeps the memory for reuse.
        void Clear()
        {
            chars.Clear();
            chars.Add('\0');
        }

        bool operator==(const char* text) const
        {
            int i = 0;
            for (; i < Length() && text[i] != '\0'; ++i)
            {
                if (chars[i] != text[i])
                {
                    return false;
                }
            }
            return i == Length() && text[i] == '\0';
        }

    private:
        DynArray<char> chars;
    };

    inline TextBuffer operator+(const TextBuffer& a, const char* b)
    {
        TextBuffer result = a;
        result.Append(b);
        return result;
    }
}
