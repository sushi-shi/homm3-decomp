#ifndef HOMM3_EDITORRESOURCES_TEXTBLOCKS_H
#define HOMM3_EDITORRESOURCES_TEXTBLOCKS_H

#include "EditorResources/EditorTexts.h"

namespace editorresources {

struct Heading {
    const char* text;
    i32 lines;
};

// The places of the blocks, which follow each other from line 1 on.
std::vector<TextBlock> placed(const std::vector<Heading>& headings);

}

#endif
