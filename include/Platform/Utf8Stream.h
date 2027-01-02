// File and clipboard exports use UTF-8. These are text streams only.
#ifndef HOMM3_PLATFORM_UTF8STREAM_H
#define HOMM3_PLATFORM_UTF8STREAM_H

#include <istream>
#include <ostream>

#include "Platform/Utf8.h"

namespace utf8 {

inline std::ostream& operator<<(std::ostream& stream, View text)
{
    return stream << text.bytes();
}

inline std::istream& getline(std::istream& stream, Text& text)
{
    std::string bytes;
    std::getline(stream, bytes);
    text = Text::fromBytes(std::move(bytes));
    return stream;
}

}

#endif
