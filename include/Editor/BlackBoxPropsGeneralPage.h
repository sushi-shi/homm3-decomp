// The general page of the black box property sheet: the box's message.
#ifndef HOMM3_EDITOR_BLACKBOXPROPSGENERALPAGE_H
#define HOMM3_EDITOR_BLACKBOXPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TBlackBox;

class TBlackBoxPropsGeneralPage : public dialogs::Page {
public:
    TBlackBoxPropsGeneralPage(TBlackBox* pBlackBox, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    utf8::Text getMessage() const { return _m_message; }

    enum { IDD = IDD_BLACK_BOX_PROPS_GENERAL };
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    utf8::Text _m_message;

    void onInit() override;
    void onOK() override;

private:
    TBlackBox* _m_pBlackBox;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
};

#endif
