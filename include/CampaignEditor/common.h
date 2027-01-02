// What the campaign editor's sources share. They spell the library's names
// without std:: and use the sized integer names, so nearly every one needs
// the whole block.
#ifndef HOMM3_CAMPAIGN_EDITOR_COMMON_H
#define HOMM3_CAMPAIGN_EDITOR_COMMON_H

#include <memory>
#include <string>
#include "Platform/Utf8Stream.h"
#include <vector>

using namespace std;

#include "fixed_ints.h"
#include "exceptions.h"

typedef u8 ubyte;
typedef u16 uword;

#endif
