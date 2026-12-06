// combatwindowchatedit.h - combatwindow.cpp's private chat-edit subclass.
#ifndef HOMM3_COMBATWINDOWCHATEDIT_H
#define HOMM3_COMBATWINDOWCHATEDIT_H

#include <string>

#include "remote.h"

class CCombatChatEdit : public CGameChatEdit {
public:
    CCombatChatEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text,
                    char* fontName, font::TColor color,
                    font::EJustify justification, char* backgroundIcon,
                    int backgroundFrame, int textWidgetId, int textWidgetStyle, int readType,
                    int insetX, int insetY);
    virtual int OnKeyPress(message* msg);
    virtual void UpdateScreen();
    virtual int OnEscape(message msg);
    virtual void SendChat(const char* sChat, int toWho);
};

// The chat editor calls this before sending local-game input so combat-only
// cheat words can be consumed in place.
void CheckCombatCheatCode(std::string& chatString);

#endif
