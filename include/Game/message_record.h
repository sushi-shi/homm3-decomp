#ifndef HOMM3_MESSAGE_RECORD_H
#define HOMM3_MESSAGE_RECORD_H

#include "va.h"

class heroWindow;

// The Windows record ends with the parent window.
struct message {
    int id;
    int codeX;
    int codeY;
    int qualifier;
    int mouseX;
    int mouseY;
    int extra;
    heroWindow* window;

    // No implementation is known.
    message(int id, int codeX, int codeY, int qualifier,
            int mouseX, int mouseY, int extra, heroWindow* window);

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
