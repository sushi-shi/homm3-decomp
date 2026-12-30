#ifndef HOMM3_HDINI_H
#define HOMM3_HDINI_H

#include <string>
#include <vector>

#include "fixed_ints.h"

// The index of the value of a key that holds just one.
enum { ONLY_VALUE = 0 };

// A text file of the HD data folder (_HD3_Data): the player's settings
// Settings\sod.ini, the shipped defaults Settings\#default#sod.ini, the
// language files Lang\#en.ini..., Pack.ini and the Files.ini lists of the
// resource folders. All of them share one grammar. A file is a flat run
// of items, read byte by byte:
//
//     <Graphics.Resolution> = 1x1   {any comment}
//     key                   | int | int | free text after the int
//
//     <name>      a key: anything up to the next '>', spaces included;
//                 keys are looked up without regard to case
//     "text"      a string value, up to the next '"' (no escapes, it may
//                 span lines)
//     123  -5     a decimal integer; a '-' right before it negates it
//     0x1F        an integer remembered as hexadecimal; the digits are
//                 0-9 and A-F only, so 0x1f is 1 followed by the text "f"
//     { ... }     a comment, it may span lines
//     // ...      a comment to the end of the line
//     the rest    free text: "=", ",", "x", words, spaces, line breaks
//
// Every value belongs to the last key read; values before the first key
// belong to a nameless key kept at the front (Files.ini is a bare list
// of quoted names). Free text is kept with the item before it, so the
// file is written back with its comments, spacing and order. A key met a
// second time keeps its first place and takes the new values.
class THDIni {
public:
    THDIni();

    // Read a whole file. A file that cannot be opened leaves the contents
    // as they were and returns false.
    bool Load(const char* path);
    void Parse(const char* text, u32 size);
    // Write the whole file, replacing it.
    bool Save(const char* path) const;
    std::string Text() const;
    void Clear();

    bool HasKey(const char* key) const;
    // Number of values after the key, or -1 when the key is missing.
    i32 ValueCount(const char* key) const;
    // Value number index of the key. The default comes back when the key
    // is missing, has fewer values or holds the other kind of value there.
    i32 GetInt(const char* key, i32 index, i32 defaultValue) const;
    const char* GetString(const char* key, i32 index,
                          const char* defaultValue) const;
    // Replace value number index when it exists and is of the same kind;
    // a value of the other kind is left alone. A missing key, or an index
    // past the values, appends one value after the key's last one (the
    // key itself goes to the end of the file when it is new).
    void SetInt(const char* key, i32 index, i32 value);
    void SetString(const char* key, i32 index, const char* value);

private:
    struct TItem {
        enum TKind { kindKey, kindInt, kindString };

        TItem();

        TKind kind;
        // Keys: the name. Strings: the text between the quotes.
        std::string text;
        i32 number;
        // Integers written back as 0x%X.
        bool hex;
        // Keys: how many values follow.
        i32 count;
        // The free text after the item, written back after it.
        bool hasTail;
        std::string tail;
    };

    i32 Find(const char* key) const;
    i32 AddKey(const char* key);
    void ClearValues(i32 key);
    i32 AddValue(i32 key, const TItem& value);
    i32 AppendValue(i32 key, const TItem& value);
    const TItem* Value(const char* key, i32 index) const;

    std::vector<TItem> m_items;
};

#endif
