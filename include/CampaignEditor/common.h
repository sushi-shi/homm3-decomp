// What the campaign editor's sources share beyond the precompiled MFC
// header, read by each of them right behind stdafx.h. The sources' own
// headers spell the library's names without std:: and use the sized
// integer names, so nearly every source needs the whole block.
#ifndef HOMM3_CAMPAIGN_EDITOR_COMMON_H
#define HOMM3_CAMPAIGN_EDITOR_COMMON_H

#include <memory>
#include <string>
#include <vector>

using namespace std;

#include "fixed_ints.h"
#include "exceptions.h"

typedef u8 ubyte;
typedef u16 uword;

#endif
