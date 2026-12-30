#include <stdio.h>
#include <string.h>

#include "hdini.h"

enum {
    // The place of an item that is not there: a key the file does not have,
    // or the item before the first one.
    NO_ITEM = -1,
    // ValueCount of a key the file does not have.
    NO_KEY = -1
};

static bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

// Keys are plain ASCII; other bytes compare as they are.
static char FoldCase(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

static bool SameKey(const std::string& name, const char* key)
{
    const char* a = name.c_str();
    for (;; ++a, ++key) {
        if (FoldCase(*a) != FoldCase(*key))
            return false;
        if (*a == '\0')
            return true;
    }
}

// Free text runs up to the next quote, digit, '<' or '-' followed by a
// digit. Inside a { } comment, or after // up to the end of the line,
// those characters are text too. A comment still open at the end of the
// file is reported so that the writer can close it.
static u32 TextRun(const char* text, u32 size,
                   u32 start, bool& openBrace)
{
    bool brace = false;
    bool line = false;
    u32 i = start;
    for (; i < size; ++i) {
        const char c = text[i];
        if (c == '\n') {
            line = false;
        } else if (c == '"' || c == '<' || IsDigit(c)) {
            if (!brace && !line)
                break;
        } else if (c == '-') {
            if (i + 1 < size && IsDigit(text[i + 1]) && !brace && !line)
                break;
        } else if (c == '/' && i + 1 < size && text[i + 1] == '/') {
            line = true;
            ++i;
        } else if (c == '{') {
            brace = true;
        } else if (c == '}') {
            brace = false;
        }
    }
    openBrace = i >= size && brace;
    return i - start;
}

// "0x" and upper-case hexadecimal digits, or decimal digits that a '-'
// just before them makes negative. "0x" without a digit is the number 0
// (remembered as hexadecimal) followed by the text "x...". Returns the
// length read.
static u32 ReadNumber(const char* text, u32 size,
                      u32 start, i32& value, bool& hex)
{
    // 0x
    const u32 prefixLength = 2;
    u32 number = 0;
    u32 i;
    if (start + 1 < size && text[start] == '0' && text[start + 1] == 'x') {
        static const char digits[] = "0123456789ABCDEF";
        hex = true;
        for (i = start + prefixLength; i < size; ++i) {
            const char* digit = text[i] ? strchr(digits, text[i]) : NULL;
            if (!digit)
                break;
            number = number * 16 + static_cast<u32>(digit - digits);
        }
        if (i == start + prefixLength) {
            value = 0;
            return 1;
        }
        value = static_cast<i32>(number);
        return i - start;
    }
    const bool negative = start > 0 && text[start - 1] == '-';
    hex = false;
    for (i = start; i < size && IsDigit(text[i]); ++i)
        number = number * 10 + static_cast<u32>(text[i] - '0');
    value = static_cast<i32>(negative ? 0 - number : number);
    return i - start;
}

THDIni::TItem::TItem()
    : kind(TItem::kindKey), number(0), hex(false), count(0), hasTail(false)
{
}

THDIni::THDIni()
{
}

bool THDIni::Load(const char* path)
{
    FILE* file = fopen(path, "rb");
    if (!file)
        return false;
    std::string text;
    char buffer[4096];
    size_t read;
    while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
        text.append(buffer, read);
    fclose(file);
    Parse(text.data(), static_cast<u32>(text.size()));
    return true;
}

// The text ends at its first zero byte.
void THDIni::Parse(const char* text, u32 size)
{
    m_items.clear();
    u32 length = 0;
    while (length < size && text[length] != '\0')
        ++length;

    i32 key = NO_ITEM;
    // The item the next free text belongs to.
    i32 last = NO_ITEM;
    u32 p = 0;
    while (p < length) {
        const char c = text[p];
        if (c == '<') {
            u32 end = p + 1;
            while (end < length && text[end] != '>')
                ++end;
            key = AddKey(std::string(text + p + 1, end - p - 1).c_str());
            ClearValues(key);
            last = key;
            p = end + 1;
        } else if (c == '"') {
            u32 end = p + 1;
            while (end < length && text[end] != '"')
                ++end;
            if (key < 0) {
                key = AddKey("");
                ClearValues(key);
            }
            TItem value;
            value.kind = TItem::kindString;
            value.text.assign(text + p + 1, end - p - 1);
            last = AddValue(key, value);
            p = end + 1;
        } else if (IsDigit(c)) {
            TItem value;
            value.kind = TItem::kindInt;
            const u32 n = ReadNumber(text, length, p,
                                     value.number, value.hex);
            if (key < 0) {
                key = AddKey("");
                ClearValues(key);
            }
            last = AddValue(key, value);
            p += n;
        } else if (c == '-' && p + 1 < length && IsDigit(text[p + 1])) {
            // The sign of the number that follows.
            ++p;
        } else {
            bool openBrace;
            const u32 n = TextRun(text, length, p, openBrace);
            if (last < 0)
                last = key = AddKey("");
            TItem& owner = m_items[last];
            owner.hasTail = true;
            owner.tail.assign(text + p, n);
            if (openBrace)
                owner.tail += '}';
            p += n;
        }
    }
}

bool THDIni::Save(const char* path) const
{
    FILE* file = fopen(path, "wb");
    if (!file)
        return false;
    const std::string text = Text();
    const bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
    return fclose(file) == 0 && written;
}

// An item without free text of its own gets a separator: " = " after a
// key with values, ", " between the values of a key and a line break
// after the last one. Nothing follows the file's last item.
std::string THDIni::Text() const
{
    std::string text;
    const i32 count = static_cast<i32>(m_items.size());
    i32 key = NO_ITEM;
    for (i32 i = 0; i < count; ++i) {
        const TItem& item = m_items[i];
        if (item.kind == TItem::kindKey) {
            key = i;
            if (!item.text.empty()) {
                text += '<';
                text += item.text;
                text += '>';
                if (!item.hasTail) {
                    if (item.count)
                        text += " = ";
                    else if (i + 1 < count)
                        text += "\r\n";
                }
            }
        } else {
            if (item.kind == TItem::kindInt) {
                char number[16];
                sprintf(number, item.hex ? "0x%X" : "%d", item.number);
                text += number;
            } else {
                text += '"';
                text += item.text;
                text += '"';
            }
            if (!item.hasTail) {
                if (key >= 0 && i - key < m_items[key].count)
                    text += ", ";
                else if (i + 1 < count)
                    text += "\r\n";
            }
        }
        if (item.hasTail)
            text += item.tail;
    }
    return text;
}

void THDIni::Clear()
{
    m_items.clear();
}

bool THDIni::HasKey(const char* key) const
{
    return Find(key) >= 0;
}

i32 THDIni::ValueCount(const char* key) const
{
    const i32 found = Find(key);
    return found < 0 ? i32(NO_KEY) : m_items[found].count;
}

i32 THDIni::GetInt(const char* key, i32 index, i32 defaultValue) const
{
    const TItem* value = Value(key, index);
    return value && value->kind == TItem::kindInt ? value->number : defaultValue;
}

const char* THDIni::GetString(const char* key, i32 index,
                              const char* defaultValue) const
{
    const TItem* value = Value(key, index);
    return value && value->kind == TItem::kindString ? value->text.c_str() : defaultValue;
}

void THDIni::SetInt(const char* key, i32 index, i32 value)
{
    const i32 found = Find(key);
    if (found < 0 || index >= m_items[found].count) {
        TItem item;
        item.kind = TItem::kindInt;
        item.number = value;
        AppendValue(AddKey(key), item);
    } else if (index >= 0 && m_items[found + 1 + index].kind == TItem::kindInt) {
        m_items[found + 1 + index].number = value;
    }
}

void THDIni::SetString(const char* key, i32 index, const char* value)
{
    const i32 found = Find(key);
    if (found < 0 || index >= m_items[found].count) {
        TItem item;
        item.kind = TItem::kindString;
        item.text = value;
        AppendValue(AddKey(key), item);
    } else if (index >= 0 && m_items[found + 1 + index].kind == TItem::kindString) {
        m_items[found + 1 + index].text = value;
    }
}

i32 THDIni::Find(const char* key) const
{
    const i32 count = static_cast<i32>(m_items.size());
    for (i32 i = 0; i < count; ++i) {
        if (m_items[i].kind == TItem::kindKey && SameKey(m_items[i].text, key))
            return i;
    }
    return NO_ITEM;
}

// A new key goes to the end, the nameless one to the front.
i32 THDIni::AddKey(const char* key)
{
    const i32 found = Find(key);
    if (found >= 0)
        return found;
    TItem item;
    item.kind = TItem::kindKey;
    item.text = key;
    if (*key == '\0') {
        m_items.insert(m_items.begin(), item);
        return 0;
    }
    m_items.push_back(item);
    return static_cast<i32>(m_items.size()) - 1;
}

// A key met again drops its values. The free text after the last of
// them stays with the key.
void THDIni::ClearValues(i32 key)
{
    TItem& item = m_items[key];
    if (item.count == 0)
        return;
    const TItem& lastValue = m_items[key + item.count];
    item.hasTail = lastValue.hasTail;
    item.tail = lastValue.tail;
    m_items.erase(m_items.begin() + key + 1,
                  m_items.begin() + key + 1 + item.count);
    item.count = 0;
}

i32 THDIni::AddValue(i32 key, const TItem& value)
{
    const i32 position = key + m_items[key].count + 1;
    m_items.insert(m_items.begin() + position, value);
    ++m_items[key].count;
    return position;
}

// A value set from the game takes over the free text of the item before
// it, so "<Music Volume>" and its line break become
// "<Music Volume> = 5" and the line break.
i32 THDIni::AppendValue(i32 key, const TItem& value)
{
    const i32 position = AddValue(key, value);
    TItem& before = m_items[position - 1];
    TItem& added = m_items[position];
    added.hasTail = before.hasTail;
    added.tail.swap(before.tail);
    before.hasTail = false;
    before.tail.erase();
    return position;
}

const THDIni::TItem* THDIni::Value(const char* key, i32 index) const
{
    const i32 found = Find(key);
    if (found < 0 || index < 0 || index >= m_items[found].count)
        return NULL;
    return &m_items[found + 1 + index];
}
