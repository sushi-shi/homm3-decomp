#include "platform.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hdoptions.h"

THDOptions gHDOptions;

THDOptions::THDOptions()
    : resolutionX(800), resolutionY(600), hiRezCore(false)
{
}

// Return the value after "<key> =" with the trailing comment and blanks
// removed, or NULL when the line names another key or has no value.
static char* OptionValue(char* line, const char* key)
{
    char* p = line;
    while (*p == ' ' || *p == '\t')
        ++p;
    if (*p != '<')
        return NULL;
    ++p;
    size_t keyLength = strlen(key);
    if (strnicmp(p, key, keyLength) != 0 || p[keyLength] != '>')
        return NULL;
    p += keyLength + 1;
    while (*p == ' ' || *p == '\t')
        ++p;
    if (*p != '=')
        return NULL;
    ++p;
    char* comment = strchr(p, '{');
    if (comment)
        *comment = '\0';
    while (*p == ' ' || *p == '\t')
        ++p;
    char* end = p + strlen(p);
    while (end > p && isspace(static_cast<unsigned char>(end[-1])))
        --end;
    *end = '\0';
    return *p ? p : NULL;
}

// Two numbers with anything else between them: "1920x1080", "1920, 1080".
static bool ReadPair(const char* value, int& first, int& second)
{
    char* end;
    long a = strtol(value, &end, 10);
    if (end == value)
        return false;
    while (*end && !isdigit(static_cast<unsigned char>(*end)) && *end != '-')
        ++end;
    const char* rest = end;
    long b = strtol(rest, &end, 10);
    if (end == rest)
        return false;
    first = static_cast<int>(a);
    second = static_cast<int>(b);
    return true;
}

void THDOptions::Load()
{
    char path[MAX_PATH + 64];
    DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        return;
    char* name = strrchr(path, '\\');
    name = name ? name + 1 : path;
    strcpy(name, "_HD3_Data\\Settings\\sod.ini");

    FILE* file = fopen(path, "r");
    if (!file)
        return;
    char line[512];
    while (fgets(line, sizeof(line), file)) {
        char* value;
        if ((value = OptionValue(line, "Graphics.Resolution")) != NULL) {
            int x;
            int y;
            if (ReadPair(value, x, y)) {
                resolutionX = x;
                resolutionY = y;
            }
        } else if ((value = OptionValue(line, "UI.HiRezCore")) != NULL) {
            hiRezCore = atoi(value) != 0;
        }
    }
    fclose(file);
}
