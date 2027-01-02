#ifndef HOMM3_PLATFORM_LOCALE_H
#define HOMM3_PLATFORM_LOCALE_H

#include "Platform/Utf8.h"

namespace platform {

// The language requested first by the system, as an ISO 639 code.
utf8::Text preferredLanguage();

}

#endif
