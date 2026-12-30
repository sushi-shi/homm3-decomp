#ifndef HOMM3_MESSAGE_RECORD_H
#define HOMM3_MESSAGE_RECORD_H

#include "fixed_ints.h"

class heroWindow;

// The Windows record ends with the parent window.
struct message {
    i32 id;
    i32 codeX;
    i32 codeY;
    i32 qualifier;
    i32 mouseX;
    i32 mouseY;
    i32 extra;
    heroWindow* window;

    // No implementation is known.
    message(i32 id, i32 codeX, i32 codeY, i32 qualifier,
            i32 mouseX, i32 mouseY, i32 extra, heroWindow* window);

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

#endif
