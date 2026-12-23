// Compares two saved games byte for byte after expanding them, so that a
// difference has an offset in the save (docs/formats/saves.md).
//
//     homm3_compare_saves first.GM1 second.GM1
//
// Prints the first differing offsets and exits with 1 when they differ, 2
// when a file cannot be read.
#include <zlib.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <vector>

namespace {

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

}

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s first.GM1 second.GM1\n", argv[0]);
        return 2;
    }
    std::vector<unsigned char> first;
    std::vector<unsigned char> second;
    if (!expand(argv[1], first) || !expand(argv[2], second)) {
        std::fprintf(stderr, "cannot read %s or %s\n", argv[1], argv[2]);
        return 2;
    }
    int differing = 0;
    for (std::size_t at = 0; at < std::min(first.size(), second.size()); ++at)
        if (first[at] != second[at] && differing++ < 10)
            std::printf("offset %zu: %u and %u\n", at, first[at], second[at]);
    if (differing)
        std::printf("%d bytes differ\n", differing);
    if (first.size() != second.size())
        std::printf("sizes differ: %zu and %zu\n", first.size(), second.size());
    if (differing || first.size() != second.size())
        return 1;
    std::printf("the same, %zu bytes\n", first.size());
    return 0;
}
