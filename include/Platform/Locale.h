#ifndef HOMM3_PLATFORM_LOCALE_H
#define HOMM3_PLATFORM_LOCALE_H

#include <string>

namespace platform {

// The language requested first by the system, as an ISO 639 code.
std::string preferredLanguage();

}

#endif
