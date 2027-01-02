#ifndef HOMM3_TESTS_UTF8_FIELDS_H
#define HOMM3_TESTS_UTF8_FIELDS_H

#include <cstring>
#include <string>

#include "TextImport/Encoding.h"
#include "Platform/Utf8.h"

// The shipped English files use Windows-1252. Only a complete, length-prefixed
// text and its byte count can change. Leave any other mismatch for checkSame.
inline void expectUtf8Fields(std::string& expected, const std::string& saved)
{
    size_t at = 0;
    while (at < saved.size() && at < expected.size()) {
        if (expected[at] == saved[at]) {
            ++at;
            continue;
        }
        if (at + 4 > expected.size() || at + 4 > saved.size())
            return;
        u32 oldSize, newSize;
        std::memcpy(&oldSize, expected.data() + at, 4);
        std::memcpy(&newSize, saved.data() + at, 4);
        if (oldSize > expected.size() - at - 4 || newSize <= oldSize)
            return;
        const std::string old = expected.substr(at + 4, oldSize);
        if (old.find('\0') != std::string::npos || utf8::valid(old.c_str()))
            return;
        const auto text = codepage::decode(old, codepage::WESTERN);
        if (newSize != text.size() || saved.compare(at + 4, newSize, text.bytes()) != 0)
            return;
        std::memcpy(expected.data() + at, &newSize, 4);
        expected.replace(at + 4, oldSize, text.bytes());
        at += 4 + newSize;
    }
}

#endif
