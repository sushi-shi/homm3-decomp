#ifndef HOMM3_PLATFORM_CLIPBOARD_H
#define HOMM3_PLATFORM_CLIPBOARD_H

#include <string>

#include "PlatformTypes.h"

// The text the player copied, here or in another program, in UTF-8.
namespace platform {

// Empty when there is none.
std::string PLATFORM_CALL clipboardText();
void PLATFORM_CALL setClipboardText(const std::string& text);

}

#endif
