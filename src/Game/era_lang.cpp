// The texts and numbers for places of a map that mods keep in JSON files (Trans.pas).
#include "platform.h"
#include "includes.h"
#include "adventureobjecttype.h"
#include "text.h"
#include "era.h"
#include "era_choices.h"
#include "era_lang.h"
#include "era_sites.h"

namespace Era {
std::string placeKey(int type, int subtype)
{
    std::string key = "RMG.objectGeneration." + numberText(type);
    if (subtype != CatalogSubtypeAny)
        key += "." + numberText(subtype);
    return key;
}

namespace {
const char* find(int type, int subtype, const char* what)
{
    if (!installed())
        return NULL;
    return findModText(placeKey(type, subtype) + "." + what);
}
}

const char* placeText(int type, int subtype, const char* what, const char* otherwise)
{
    const char* text = find(type, subtype, what);
    return text ? text : otherwise;
}

bool placeNumber(int type, int subtype, const char* what, int& value)
{
    return parseModNumber(find(type, subtype, what), value);
}

const char* placeName(int type, int subtype)
{
    if (type == PYRAMID)
        if (const char* text = landmarkName(subtype))
            return text;
    return placeText(type, subtype, "name", gQuickViewText[type]);
}
}
