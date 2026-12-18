// combatwindowchatedit.h - combatwindow.cpp's private chat-edit subclass.
#ifndef HOMM3_COMBATWINDOWCHATEDIT_H
#define HOMM3_COMBATWINDOWCHATEDIT_H

#include <string>

#include "remote.h"

// Retail 0x4721d0 allocates 0x74 bytes and installs vtable 0x63d4bc.
// CGameChatEdit owns the +0x70 byte and the two inherited chat-control slots.
class CCombatChatEdit : public CGameChatEdit {
public:
    CCombatChatEdit(
        int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight,
        int textStringSize, char* textString, char* textFontName,
        int colorIndex, font::EJustify justification,
        char* backgroundIconName, int backgroundFrame,
        int textWidgetId, int textWidgetStyle, int iReadType,
        int textInsetX, int textInsetY);
    virtual int OnKeyPress(message& msg);              // slot 15
    virtual void UpdateScreen();                       // slot 19
    virtual int OnEscape(message msg);                 // slot 21
    virtual void SendChat(const char* sChat, int toWho); // slot 24
};
SIZE(CCombatChatEdit, 0x74);

// combatwindow.cpp:42, dc 0x69638. The chat editor calls this before sending
// local-game input so combat-only cheat words can be consumed in place.
void CheckCombatCheatCode(std::string& chatString);

#endif  /* HOMM3_COMBATWINDOWCHATEDIT_H */
