// common.h - what the campaign editor's sources share beyond the precompiled
// MFC header, read by each of them right behind stdafx.h. An inferred choice:
// the original name (and whether it was one header) is unknown. The sources'
// own headers spell the library's names without std:: and use the sized
// integer names, so nearly every source needs the whole block; it is compiled
// in each source's own stream, outside the precompiled header (see stdafx.h).
#ifndef HOMM3_CAMPAIGN_EDITOR_COMMON_H
#define HOMM3_CAMPAIGN_EDITOR_COMMON_H

#include <memory>
#include <string>
#include <vector>

using namespace std;

#include "exceptions.h"

typedef unsigned char ubyte;
typedef unsigned short uword;

#endif  /* HOMM3_CAMPAIGN_EDITOR_COMMON_H */
