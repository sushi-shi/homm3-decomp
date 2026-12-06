// This is deliberately NOT in remote.h.
#ifndef HOMM3_REMOTEDLG_H
#define HOMM3_REMOTEDLG_H

#include "playercount.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "dialogbox.h"
#include "hero.h"
#include "netmsg.h"
#include "remote.h"
#include "town.h"

class CSprite;

// CNetMsgHandlerPause is defined in remote.h beside its base class.

// The three remaining entries are overrides at their inherited slots: slot 3
// handle_message, slot 5 DrawWindow, slot 12 CalcDimensions. Declared only,
// no local definition - the widget::Close idiom.
class CAnimatedDlg : public CTextDialog {
public:
    CAnimatedDlg();
    virtual ~CAnimatedDlg();
    virtual bool Setup(const char* cText, font* pFont,
                                const char* sSprite, int seq);
    virtual void CalcDimensions(const char* cText, font* currentFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);
    virtual int handle_message(message& msg);
    virtual void DrawWindow(bool update, int iLowID,
                            int iHighIDtrue);
    void TickAnimation();
    void DrawSprite();

protected:
    unsigned long m_lastTick;
    int m_spriteX;
    int m_spriteY;
    int m_spriteFrame;
    int m_seq;
    const char* m_sSprite;
    bool m_palUpdated;
    CSprite* m_pSprite;

    void CalcSpriteDimensions(CSprite* pSprite, int& maxWidth,
                              int& maxHeight, int& minY);
};

// --- CAnimatedDlg ---

// CLevelPickWaitDlg - the modal that waits on the other players' level-up
// picks.
class CLevelPickWaitDlg : public CAnimatedDlg {
public:
    int m_fromWho;
    CNetMsgHandlerPause m_netMsgHandler;
    // Public: advManager::DoCombat re-runs the local CheckLevel when the
    // remote player dropped mid-pick.
    bool m_playerDropped;
    CLevelPickWaitDlg();
    void WaitForLevels(int fromWho);
    virtual int handle_message(message& msg);

protected:
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg);
    void OnHeroLevelUpdate(CNetMsg* pNetMsg);
};

// The remote-combat wait dialog shares CAnimatedDlg's 0x78-byte prefix.
class CWaitForRemoteBattleDlg : public CAnimatedDlg {
public:
    int m_playerPos;
    CCombatInitMsg* m_pCombatInitMsg;
    CWaitForRemoteBattleDlg();
    void Wait(int playerPos);
    virtual int handle_message(message& msg);

protected:
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg);

public:
    // Public tail: advManager::DoCombat reads the received flag and
    // hands the payload message straight to ReceiveHeroTownData.
    CCombatInitMsg m_combatInitMsg;
    CNetMsgHandlerPause m_netMsgHandler;
    bool m_combatInitMsgReceived;
};
// CCombatInitMsg gives the containing dialog eight-byte alignment.

// CSaveScreen - the off-screen backing store the transfer dialog parks the
// framebuffer in.
class CSaveScreen : public Bitmap16Bit {
public:
    CSaveScreen(int w, int h);
    void Save(int x, int y);
    void Restore(bool updateScreen);
    bool IsSaved();

protected:
    bool screenSaved;
    int m_x;
    int m_y;
};

// CGameTransferSmack - the Smacker-backed progress animation the transfer
// dialog owns by value.
//   m_x           0   m_started     12 (byte)   m_saveScreen  16
//   m_y           4   m_sending     13 (byte)
//   m_lastFrame   8   m_drawText    14 (byte)
// The destructor closes the Smacker handle through the 0x198xxx video free
// function and then deletes m_saveScreen through CSaveScreen's slot 0. Its
// guard-and-clear half is CGameTransferSmack::Stop byte for byte.
class CGameTransferSmack {
public:
    CGameTransferSmack();
    ~CGameTransferSmack();
    void Setup(int x, int y, bool sending, bool drawText);
    void Start();
    void SetPercentage(float pct);
    void Stop();
    void SaveScreen();
    void RestoreScreen();

protected:
    int m_x;
    int m_y;
    int m_lastFrame;
    bool m_started;
    bool m_sending;
    bool m_drawText;
    CSaveScreen* m_saveScreen;
    void DrawCurrentFrame();
};

// CGameTransferDlg - the save-game transfer progress dialog.

class CGameTransferDlg : public CTextDialog {
public:
    CGameTransferSmack smack;
    CGameTransferDlg(bool sending);
    virtual void CalcDimensions(const char* cText, font* pFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);

protected:
    bool m_sending;
};

#endif
