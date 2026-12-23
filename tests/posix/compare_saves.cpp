// Compares two saved games byte for byte after expanding them, apart from
// the bytes the game writes from uninitialized memory (docs/porting.md):
// the 32 reserved bytes at offsets 16 to 47 and the file-name field after
// the name's terminator. The field holds the name of the game as last
// saved or loaded, NEWGAME before that, and is found as the first copy
// of one of the names: the file's own, NEWGAME and any given.
//
//     homm3_compare_saves first.GM1 second.GM1 [name...]
//
// A map point leaves the top six bits of its second byte and the top two of its fourth
// unset, so up to 16 bytes may differ in their upper six bits alone.
//
// Prints the first differing offsets and exits with 1 when they differ
// elsewhere, 2 when a file cannot be read.
#include <zlib.h>

#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace {

const std::size_t kPathField = 351;  // GAME_PATH_SIZE in savegame.h

bool expand(const char* path, std::vector<unsigned char>& bytes)
{
    gzFile file = gzopen(path, "rb");
    if (!file)
        return false;
    unsigned char buffer[65536];
    int got;
    while ((got = gzread(file, buffer, sizeof(buffer))) > 0)
        bytes.insert(bytes.end(), buffer, buffer + got);
    gzclose(file);
    // The game's saves fail zlib's CRC check at their end (docs/porting.md),
    // which gzread reports after the last bytes.
    return !bytes.empty();
}

std::string baseName(const char* path)
{
    std::string name = path;
    std::string::size_type slash = name.find_last_of('/');
    if (slash != std::string::npos)
        name.erase(0, slash + 1);
    std::string::size_type dot = name.find_last_of('.');
    if (dot != std::string::npos)
        name.erase(dot);
    return name;
}

// The range of the file-name field's tail, after the terminator.
bool nameTail(const std::vector<unsigned char>& bytes, const std::string& name, std::size_t& begin,
              std::size_t& end)
{
    std::size_t limit = bytes.size() < 65536 ? bytes.size() : 65536;
    for (std::size_t at = 48; at + name.size() < limit; ++at) {
        std::size_t i = 0;
        while (i < name.size()
               && std::tolower(bytes[at + i]) == std::tolower(static_cast<unsigned char>(name[i])))
            ++i;
        if (i < name.size())
            continue;
        std::size_t terminator = at;
        while (terminator < limit && bytes[terminator] != 0)
            ++terminator;
        begin = terminator + 1;
        end = at + kPathField;
        return true;
    }
    return false;
}

}

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s first.GM1 second.GM1 [name...]\n", argv[0]);
        return 2;
    }
    std::vector<unsigned char> first;
    std::vector<unsigned char> second;
    if (!expand(argv[1], first) || !expand(argv[2], second)) {
        std::fprintf(stderr, "cannot read %s or %s\n", argv[1], argv[2]);
        return 2;
    }
    std::vector<std::string> names = { baseName(argv[1]), "NEWGAME" };
    for (int i = 3; i < argc; ++i)
        names.push_back(argv[i]);
    // The earliest copy of any of the names.
    std::size_t tailBegin = 0;
    std::size_t tailEnd = 0;
    for (const std::string& name : names) {
        std::size_t begin;
        std::size_t end;
        if (nameTail(first, name, begin, end) && (tailEnd == 0 || end < tailEnd)) {
            tailBegin = begin;
            tailEnd = end;
        }
    }
    if (first.size() != second.size()) {
        std::printf("sizes differ: %zu and %zu\n", first.size(), second.size());
        return 1;
    }
    int reported = 0;
    std::size_t ignored = 0;
    int points = 0;
    for (std::size_t at = 0; at < first.size(); ++at) {
        if (first[at] == second[at])
            continue;
        if ((at >= 16 && at < 48) || (at >= tailBegin && at < tailEnd)) {
            ++ignored;
            continue;
        }
        if (((first[at] ^ second[at]) & 0x03) == 0 && ++points <= 16) {
            ++ignored;
            continue;
        }
        if (reported++ < 10)
            std::printf("offset %zu: %u and %u\n", at, first[at], second[at]);
    }
    if (reported)
        std::printf("%d bytes differ\n", reported);
    else
        std::printf("the same, %zu bytes apart from %zu from uninitialized memory\n", first.size(),
                    ignored);
    return reported ? 1 : 0;
}
