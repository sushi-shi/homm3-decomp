#ifndef HOMM3_MESSAGE_RECORD_H
#define HOMM3_MESSAGE_RECORD_H

class heroWindow;

// Id, codeX, codeY, qualifier, mouseX, mouseY, extra, window, oldX@32,
// oldY@36 (40 B). The frames in widget::send_message/enable are 0x20 B.
class message {
public:
    int id;
    int codeX;
    int codeY;
    int qualifier;
    int mouseX;
    int mouseY;
    int extra;
    heroWindow* window;

    message(int id, int codeX, int codeY, int qualifier,
            int mouseX, int mouseY, int extra, heroWindow* window);

    // RS_CLICK constructs this 32-byte local before setting codeY and
    // passing it to OnWidgetDeselect.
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
