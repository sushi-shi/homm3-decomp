// Text in memory and filenames use UTF-8. Offsets and capacities are in bytes.
#ifndef HOMM3_PLATFORM_UTF8_H
#define HOMM3_PLATFORM_UTF8_H

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

#include "fixed_ints.h"

namespace utf8 {

// Advance one scalar value. Return -1 for an invalid sequence.
i32 next(const char*& at);
bool valid(const char* text);
void append(std::string& text, u32 character);

// Text limits count Unicode scalar values.
size_t count(std::string_view text);
size_t prefixBytes(std::string_view text, size_t characters);
void truncate(std::string& text, size_t characters);

// Cursor movement and fixed-width fields never split a character.
i32 length(const char* at);
i32 lengthBefore(const char* text, i32 position);
size_t fit(std::string_view text, size_t capacity);

// Borrowed, NUL-terminated UTF-8. Literals and owned text can be borrowed
// directly. A pointer from a C API must cross the encoding boundary first.
class Text;
template<size_t N, size_t Limit = N - 1> class Field;
class View {
public:
    constexpr View() = default;
    constexpr View(std::nullptr_t) {}
    template<size_t N>
    constexpr View(const char (&literal)[N]) : m_data(literal) {}
    template<size_t N>
    View(char (&)[N]) = delete;
    View(const Text& text [[clang::lifetimebound]]);

    static View parse(const char* bytes);
    explicit constexpr operator bool() const { return m_data.data() != nullptr; }
    constexpr bool empty() const { return m_data.empty(); }
    constexpr const char* c_str() const { return m_data.data(); }
    constexpr std::string_view bytes() const { return m_data; }
    size_t size() const { return bytes().size(); }
    size_t characters() const { return count(bytes()); }
    size_t rfind(char c) const { return bytes().rfind(c); }
    bool startsWith(View prefix) const { return bytes().substr(0, prefix.size()) == prefix.bytes(); }
    View suffix(size_t offset) const;
    u32 nextCharacter(size_t& offset) const
    {
        const char* at = c_str() + offset;
        const u32 value = next(at);
        offset = at - c_str();
        return value;
    }

private:
    std::string_view m_data;
};

// The backing string is never exposed for mutation. Size and file offsets
// count bytes. Gameplay and input limits count Unicode scalar values.
class Text {
public:
    Text() = default;
    Text(View text) : m_bytes(text.bytes()) {}
    template<size_t N, size_t Limit>
    Text(const Field<N, Limit>& field) : Text(View(field)) {}
    template<size_t N>
    Text(const char (&literal)[N]) : m_bytes(literal) {}
    template<size_t N>
    Text(char (&)[N]) = delete;

    static Text fromBytes(std::string bytes);
    static Text number(i64 value)
    {
        Text result;
        result.m_bytes = std::to_string(value);
        return result;
    }
    static Text lowerAscii(View text);
    static Text capitalizeAscii(View text);

    const char* c_str() const { return m_bytes.c_str(); }
    const std::string& bytes() const & { return m_bytes; }
    std::string bytes() && { return std::move(m_bytes); }
    size_t size() const { return m_bytes.size(); }
    size_t characters() const { return count(m_bytes); }
    bool empty() const { return m_bytes.empty(); }

    static constexpr size_t npos = std::string::npos;
    size_t find(char c, size_t at = 0) const { return m_bytes.find(c, at); }
    size_t find(View text, size_t at = 0) const { return m_bytes.find(text.bytes(), at); }
    size_t rfind(char c, size_t at = npos) const { return m_bytes.rfind(c, at); }
    bool startsWith(View prefix) const { return View(*this).startsWith(prefix); }
    size_t findLastOf(View chars) const { return m_bytes.find_last_of(chars.bytes()); }
    size_t findFirstNotOf(View chars) const { return m_bytes.find_first_not_of(chars.bytes()); }
    Text substr(size_t at, size_t length = npos) const;
    void replace(size_t at, size_t length, View text);

    size_t nextIndex(size_t at) const { return at + length(c_str() + at); }
    size_t previousIndex(size_t at) const { return at - lengthBefore(c_str(), at); }
    void insert(size_t at, View text) { m_bytes.insert(fit(m_bytes, at), text.bytes()); }
    void eraseCharacter(size_t at)
    {
        const size_t start = fit(m_bytes, at);
        m_bytes.erase(start, length(c_str() + start));
    }
    void popBack() { m_bytes.resize(previousIndex(size())); }
    void clear() { m_bytes.clear(); }
    void truncate(size_t characters) { utf8::truncate(m_bytes, characters); }
    void append(u32 character) { utf8::append(m_bytes, character); }
    // Rendering starts and ends each span at glyph offsets.
    void append(View text, size_t offset, size_t length);
    Text& operator+=(View text)
    {
        m_bytes += text.bytes();
        return *this;
    }

private:
    std::string m_bytes;
};

inline View::View(const Text& text) : m_data(text.bytes()) {}

inline i32 integer(View text, i32 fallback = 0)
{
    char* end;
    const auto value = std::strtol(text.c_str(), &end, 10);
    return end == text.c_str() ? fallback : static_cast<i32>(value);
}
inline double decimal(View text) { return std::atof(text.c_str()); }
inline bool operator==(View text, std::nullptr_t) { return !text; }
inline bool operator!=(View text, std::nullptr_t) { return bool(text); }
inline bool operator==(View left, View right) { return left.bytes() == right.bytes(); }
inline bool operator!=(View left, View right) { return !(left == right); }
inline bool operator<(View left, View right) { return left.bytes() < right.bytes(); }
inline Text operator+(View left, View right)
{
    Text result(left);
    result += right;
    return result;
}

// Fixed-width records include a terminator and zero padding.
template<size_t N>
void copy(char (&destination)[N], std::string_view text)
{
    size_t n = fit(text, N - 1);
    text.copy(destination, n);
    std::fill(destination + n, destination + N, 0);
}

// Text in fixed-width file and network records. The field includes a
// terminator, and assignments end at the last complete character that fits.
template<size_t N, size_t Limit>
class Field {
public:
    static constexpr size_t limit = Limit;
    Field() = default;
    explicit Field(View text) { *this = text; }
    Field& operator=(View text)
    {
        auto bytes = text.bytes();
        if constexpr (Limit < N - 1)
            bytes = bytes.substr(0, prefixBytes(bytes, Limit));
        copy(m_data, bytes);
        return *this;
    }
    operator View() const [[clang::lifetimebound]] { return m_data; }
    const char* c_str() const { return m_data; }
    size_t size() const { return View(*this).size(); }
    bool empty() const { return !m_data[0]; }
    void clear() { std::fill_n(m_data, N, 0); }

private:
    char m_data[N] = {};
};

// A character limit is independent of the number of bytes each letter takes.
template<size_t Limit>
using FixedText = Field<4 * Limit + 1, Limit>;

}

#endif
