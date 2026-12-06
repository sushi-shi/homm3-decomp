// BlackBoxPropsGeneralPage.h - the general page of the black box property
// sheet: the box's message.
#ifndef HOMM3_EDITOR_BLACKBOXPROPSGENERALPAGE_H
#define HOMM3_EDITOR_BLACKBOXPROPSGENERALPAGE_H

#include <string>

#include "gameversion.h"
#include "Editor/resource.h"

class TBlackBox;

class TBlackBoxPropsGeneralPage : public CPropertyPage {
public:
    TBlackBoxPropsGeneralPage(TBlackBox* pBlackBox, EGameVersion mapVersion);
    virtual ~TBlackBoxPropsGeneralPage();

    bool wasModified() const { return _m_bModified; }
    std::string getMessage() const { return std::string(_m_message); }

    enum { IDD = IDD_BLACK_BOX_PROPS_GENERAL };
    CEdit _m_messageEdit;
    CString _m_message;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    TBlackBox* _m_pBlackBox;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
};

#endif
