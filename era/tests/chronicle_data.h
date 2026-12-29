#ifndef H3ERA_TEST_CHRONICLE_DATA_H
#define H3ERA_TEST_CHRONICLE_DATA_H

// The hero IDs and portraits come from the 58 ERA 2.306 map scripts.
// Both replay drivers share the table with the native and Luau checks.
#ifdef __cplusplus
namespace ChronicleChecks {
#endif

struct Chapter {
    const char* file;
    int count;
    int hero;
    char portrait;
    int player; // The campaign's starting position, from the bonus list.
};

static const struct Chapter chapters[] = {
    { "HC1 - Warlords of the Wasteland.h3c", 8, 102, 'W', 5 },
    { "HC2 - Conquest of the Underworld.h3c", 8, 6, 'U', 0 },
    { "HC3 - Masters of the Elements.h3c", 8, 147, 'E', 1 },
    { "HC4 - Clash of the Dragons.h3c", 8, 148, 'C', 3 },
    { "HC5 - The World Tree.h3c", 5, 102, 'W', 7 },
    { "HC6 - The Fiery Moon.h3c", 5, 102, 'W', 2 },
    { "HC7 - Revolt of the Beastmasters.h3c", 8, 112, 'B', 4 },
    { "HC8 - The Sword of Frost.h3c", 8, 151, 'F', 6 }
};

// Only the short HC1 through HC8 names select a campaign in the replay.
static inline const struct Chapter* findChapter(const char* name)
{
    if (name[0] == 'H' && name[1] == 'C' && name[2] >= '1' && name[2] <= '8' && !name[3])
        return &chapters[name[2] - '1'];
    return 0;
}

#ifdef __cplusplus
} // namespace ChronicleChecks
#endif

#endif
