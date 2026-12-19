#ifndef HOMM3_MESSAGE_RECORD_H
#define HOMM3_MESSAGE_RECORD_H

#include "va.h"

class heroWindow;

// The Windows record ends with the parent window. Dreamcast adds
// oldX and oldY after it.
struct message {
    int id;
    int codeX;
    int codeY;
    int qualifier;
    int mouseX;
    int mouseY;
    int extra;  // Dreamcast message record 0x4821, offset 24.
    heroWindow* window;

    // Dreamcast declares this overload. No implementation is known.
    message(int id, int codeX, int codeY, int qualifier,
            int mouseX, int mouseY, int extra, heroWindow* window);

    VA(0x00589190, 0x1c)
    DC_ADDRESS(0x002d58, 0x1a)
    MAC_ADDRESS(0x10e0e4, 0x28)  // RS_CLICK constructor + field stores
    DC_LOC(42, 13)  // struct.h
    message()
    {
        id = 0;
        codeX = 0;
        codeY = 0;
        qualifier = 0;
        mouseX = 0;
        mouseY = 0;
        extra = 0;
        window = NULL;
    }
};
SIZE(message, 32);

#endif
