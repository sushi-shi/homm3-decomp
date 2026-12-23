#include <stdio.h>
#include <string.h>

#include "codepage.h"

namespace codepage {
namespace {

unsigned char byteAt(const std::string& text, unsigned i)
{
    return i < text.size() ? static_cast<unsigned char>(text[i]) : 0;
}

// The letters above 0x7f that a language writes, in its code page.
struct TAlphabet {
    int codePage;
    const char* language;
    const char* letters;
};

const TAlphabet kAlphabets[] = {
    { CENTRAL_EUROPE, "Polish",
      "\xb9\xe6\xea\xb3\xf1\xf3\x9c\x9f\xbf\xa5\xc6\xca\xa3\xd1\xd3\x8c\x8f\xaf" },
    { CENTRAL_EUROPE, "Czech",
      "\xe1\xe8\xef\xe9\xec\xed\xf2\xf3\xf8\x9a\x9d\xfa\xf9\xfd\x9e"
      "\xc1\xc8\xcf\xc9\xcc\xcd\xd2\xd3\xd8\x8a\x8d\xda\xd9\xdd\x8e" },
    { CENTRAL_EUROPE, "Hungarian",
      "\xe1\xe9\xed\xf3\xf6\xf5\xfa\xfc\xfb\xc1\xc9\xcd\xd3\xd6\xd5\xda\xdc\xdb" },
    { WESTERN, "French",
      "\xe0\xe2\xe7\xe8\xe9\xea\xeb\xee\xef\xf4\xf9\xfb\xfc\x9c"
      "\xc0\xc2\xc7\xc8\xc9\xca\xcb\xce\xcf\xd4\xd9\xdb\xdc\x8c" },
    { WESTERN, "German", "\xe4\xf6\xfc\xdf\xc4\xd6\xdc" },
    { WESTERN, "Spanish",
      "\xe1\xe9\xed\xf3\xfa\xf1\xfc\xbf\xa1\xc1\xc9\xcd\xd3\xda\xd1\xdc" },
    { WESTERN, "Italian", "\xe0\xe8\xe9\xec\xf2\xf9\xc0\xc8\xc9\xcc\xd2\xd9" }
};

const int kAlphabetCount = sizeof(kAlphabets) / sizeof(kAlphabets[0]);

// Dots, quotation marks, dashes and signs lie at the same bytes in the three
// single-byte pages and tell nothing.
bool isSign(unsigned char c)
{
    return strchr("\x82\x84\x85\x86\x87\x89\x8b\x91\x92\x93\x94\x95\x96\x97\x99\x9b"
                  "\xa0\xa4\xa6\xa7\xa9\xab\xac\xad\xae\xb0\xb1\xb5\xb6\xb7\xbb",
                  c) != NULL;
}

struct TCounts {
    int high;               // bytes above 0x7f
    int letters;            // of these, no signs
    int beside;             // letters next to another one
    int cyrillic;           // letters of Russian
    int pairs;              // of a double-byte page
    int lowTrails;          // pairs whose second byte is below 0xa1
    int broken;             // bytes above 0x7f that start no pair
    int bySame;             // pairs next to another pair
    int covered[kAlphabetCount];
    bool utf8;
};

void countBytes(const std::string& text, TCounts& counts)
{
    unsigned i;
    for (i = 0; i < text.size(); ++i) {
        unsigned char c = byteAt(text, i);
        if (c < 0x80)
            continue;
        ++counts.high;
        if (isSign(c))
            continue;
        ++counts.letters;
        unsigned char before = i ? byteAt(text, i - 1) : 0;
        unsigned char after = byteAt(text, i + 1);
        if ((before >= 0xa0 && !isSign(before)) || (after >= 0xa0 && !isSign(after)))
            ++counts.beside;
        if (c >= 0xc0 || c == 0xa8 || c == 0xb8)
            ++counts.cyrillic;
        for (int a = 0; a < kAlphabetCount; ++a)
            if (strchr(kAlphabets[a].letters, c))
                ++counts.covered[a];
    }

    bool afterPair = false;
    for (i = 0; i < text.size(); ++i) {
        unsigned char lead = byteAt(text, i);
        unsigned char trail = byteAt(text, i + 1);
        if (lead < 0x80) {
            afterPair = false;
        } else if (lead >= 0x81 && lead != 0xff && trail >= 0x40 && trail != 0x7f
                && trail != 0xff) {
            ++counts.pairs;
            if (trail < 0xa1)
                ++counts.lowTrails;
            if (afterPair || byteAt(text, i + 2) >= 0x81)
                ++counts.bySame;
            afterPair = true;
            ++i;
        } else {
            ++counts.broken;
            afterPair = false;
        }
    }

    const char* at = text.c_str();
    while (counts.utf8 && *at)
        counts.utf8 = nextCharacter(at) >= 0;
}

// Half of many, or nearly all of a few: "gr\xf6\xdfte" has two letters side by
// side as well.
bool mostly(int part, int all)
{
    return all >= 20 ? part * 2 >= all : part * 10 >= all * 9;
}

}

bool isKnown(int codePage)
{
    return codePage == CENTRAL_EUROPE || codePage == CYRILLIC || codePage == WESTERN
        || isDoubleByte(codePage);
}

bool isDoubleByte(int codePage)
{
    return codePage == SIMPLIFIED_CHINESE || codePage == TRADITIONAL_CHINESE;
}

long nextCharacter(const char*& at)
{
    unsigned char lead = static_cast<unsigned char>(*at++);
    if (lead < 0x80)
        return lead;
    int more = lead >= 0xf0 ? 3 : lead >= 0xe0 ? 2 : 1;
    if (lead < 0xc2 || lead > 0xf4)
        return -1;
    long character = lead & (0x3f >> more);
    for (int i = 0; i < more; ++i) {
        unsigned char next = static_cast<unsigned char>(*at);
        if ((next & 0xc0) != 0x80)
            return -1;
        character = character << 6 | (next & 0x3f);
        ++at;
    }
    return character;
}

// What the bytes above 0x7f look like:
//
//     Chinese     D6 D0 | CE C4        whole pairs, one beside the other. The
//                 A4 A4 | A4 E5        second byte of Big5 is often below A1,
//                                      that of a GB 2312 character never
//     Russian     CA E0 F0 F2 E0       every letter of a word
//     the others  f o r EA t           single letters. Which ones tells the
//                                      language, and so the page
int detect(const std::vector<std::string>& texts, std::string& why)
{
    TCounts counts;
    memset(&counts, 0, sizeof(counts));
    counts.utf8 = true;
    for (unsigned i = 0; i < texts.size(); ++i)
        countBytes(texts[i], counts);
    char line[200];
    why.erase();
    if (!counts.high)
        return 0;
    if (counts.utf8) {
        why = "it is valid UTF-8";
        return UTF8;
    }
    if (counts.pairs > 3 && counts.broken * 50 <= counts.pairs
            && mostly(counts.bySame, counts.pairs)) {
        bool big5 = counts.lowTrails * 10 >= counts.pairs;
        sprintf(line, "%d pairs of bytes, %d with a second one below A1", counts.pairs,
                counts.lowTrails);
        why = line;
        return big5 ? TRADITIONAL_CHINESE : SIMPLIFIED_CHINESE;
    }
    if (!counts.letters)
        return 0;
    if (counts.letters > 3 && mostly(counts.beside, counts.letters)
            && counts.cyrillic * 10 >= counts.letters * 9) {
        sprintf(line, "%d of %d letters stand beside another", counts.beside, counts.letters);
        why = line;
        return CYRILLIC;
    }
    if (counts.letters < 3) {
        why = "too few letters";
        return 0;
    }
    int best = 0;
    int a;
    for (a = 1; a < kAlphabetCount; ++a)
        if (counts.covered[a] > counts.covered[best])
            best = a;
    for (a = 0; a < kAlphabetCount; ++a)
        if (counts.covered[a] == counts.covered[best]
                && kAlphabets[a].codePage != kAlphabets[best].codePage)
            break;
    sprintf(line, "%d of %d letters are %s", counts.covered[best], counts.letters,
            kAlphabets[best].language);
    why = line;
    if (a < kAlphabetCount) {
        why += std::string(" and as many ") + kAlphabets[a].language;
        return 0;
    }
    return counts.covered[best] * 10 >= counts.letters * 9 ? kAlphabets[best].codePage : 0;
}

namespace {

bool isOneOf(unsigned char c, const char* letters)
{
    return c != 0 && strchr(letters, c) != NULL;
}

unsigned char smallLetter(int codePage, unsigned char c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xdf && (codePage == CYRILLIC || c != 0xdf)))
        return c + 0x20;
    return codePage == CENTRAL_EUROPE && c == 0xa5 ? 0xb9 : codePage == CYRILLIC && c == 0xa8 ? 0xb8 : c;
}

bool isVowel(int codePage, unsigned char c)
{
    if (c < 0x80)
        return isOneOf(c, "aeiouy");
    if (codePage == CYRILLIC)
        return isOneOf(c, "\xe0\xe5\xb8\xe8\xee\xf3\xfb\xfd\xfe\xff");
    if (codePage == CENTRAL_EUROPE)
        return isOneOf(c, "\xe1\xe2\xe3\xe4\xe9\xea\xeb\xec\xed\xee\xf3\xf4\xf5\xf6\xf9\xfa\xfb\xfc\xfd\xb9");
    return c == 0x9c || (c >= 0xe0 && !isOneOf(c, "\xe7\xf0\xf1\xf7\xfe"));
}

bool isConsonant(int codePage, unsigned char c)
{
    if (c < 'a' || (c > 'z' && c < 0x80) || isVowel(codePage, c))
        return false;
    // The two signs and the short i of Russian end a syllable.
    return codePage != CYRILLIC || !isOneOf(c, "\xe9\xfa\xfc");
}

// Spoken as the beginning of one syllable.
bool belongTogether(int codePage, unsigned char first, unsigned char second)
{
    if (codePage == CYRILLIC)
        return isOneOf(second, "\xf0\xeb") && isOneOf(first, "\xe1\xe2\xe3\xe4\xea\xef\xf2\xf4\xf5");
    return (isOneOf(second, "rl") && isOneOf(first, "bcdfgkptv"))
        || (second == 'h' && isOneOf(first, "cspt")) || (second == 'z' && isOneOf(first, "csrd"))
        || (second == 'p' && first == 's');
}

}

bool mayDivide(int codePage, const std::string& word, unsigned at)
{
    std::string letters;
    unsigned i;
    for (i = 0; i < word.size(); ++i)
        letters += static_cast<char>(smallLetter(codePage, byteAt(word, i)));
    bool afterVowel = false;
    for (i = 0; i < at && i < letters.size(); ++i)
        afterVowel = afterVowel || isVowel(codePage, byteAt(letters, i));
    unsigned vowel = at;
    while (isConsonant(codePage, byteAt(letters, vowel)))
        ++vowel;
    if (!afterVowel || vowel == at || !isVowel(codePage, byteAt(letters, vowel)))
        return false;
    // qu is a consonant of two letters.
    unsigned start = vowel - 1;
    if (byteAt(letters, vowel) == 'u' && byteAt(letters, start) == 'q')
        return at == start;
    while (start > 0
           && belongTogether(codePage, byteAt(letters, start - 1), byteAt(letters, start)))
        --start;
    // German sch and dsch.
    if (start > 0 && letters.compare(start - 1, 3, "sch") == 0)
        start -= start > 1 && letters[start - 2] == 'd' ? 2 : 1;
    return at == start;
}

}
