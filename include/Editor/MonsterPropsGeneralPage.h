// The general page of the monster property sheet: the creature's name, a
// random or a custom quantity, the disposition, the flee and growth flags
// and the message. The sheet reads the edited values through the getters.
#ifndef HOMM3_EDITOR_MONSTERPROPSGENERALPAGE_H
#define HOMM3_EDITOR_MONSTERPROPSGENERALPAGE_H

#include <string>

#include "gameversion.h"
#include "va.h"
#include "Editor/resource.h"

class TMonster;

class TMonsterPropsGeneralPage : public CPropertyPage {
public:
    TMonsterPropsGeneralPage(TMonster* pMonster, EGameVersion mapVersion);
    virtual ~TMonsterPropsGeneralPage();

    bool wasModified() const { return _m_bModified; }
    unsigned int getQuantity() const { return _m_quantity; }
    int getDisposition() const { return _m_disposition; }
    bool getBNeverFlees() const { return _m_bNeverFlees != FALSE; }
    bool getBNeverGrows() const { return _m_bNeverGrows != FALSE; }
    std::string getMessage() const { return std::string(_m_message); }

    enum { IDD = IDD_MONSTER_PROPS_GENERAL };
    CSpinButtonCtrl _m_quantitySpin;
    CEdit _m_quantityEdit;
    CEdit _m_messageEdit;
    CString _m_typeName;
    int _m_disposition;
    CString _m_message;
    // 0 for a random quantity, 1 for a custom one.
    int _m_quantityChoice;
    BOOL _m_bNeverFlees;
    BOOL _m_bNeverGrows;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnKillFocusQuantityEdit();
    afx_msg void OnRandomQtyRadio();
    afx_msg void OnCustomQtyRadio();
    DECLARE_MESSAGE_MAP()

private:
    TMonster* _m_pMonster;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    unsigned int _m_quantity;
};

#endif
