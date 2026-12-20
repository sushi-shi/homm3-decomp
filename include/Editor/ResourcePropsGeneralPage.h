// The general page of the resource property sheet: the resource's type
// name, a random or a custom quantity and its pickup message. The quantity
// radio's data is 0 for random and 1 for custom.
#ifndef HOMM3_EDITOR_RESOURCEPROPSGENERALPAGE_H
#define HOMM3_EDITOR_RESOURCEPROPSGENERALPAGE_H

#include <string>

#include "gameversion.h"
#include "va.h"
#include "Editor/resource.h"

class TGameResource;

class TResourcePropsGeneralPage : public CPropertyPage {
public:
    TResourcePropsGeneralPage(TGameResource* pResource, EGameVersion mapVersion);
    virtual ~TResourcePropsGeneralPage();

    bool wasModified() const { return _m_bModified; }
    unsigned int getQuantity() const { return _m_quantity; }
    std::string getMessage() const { return std::string(_m_message); }

    enum { IDD = IDD_RESOURCE_PROPS_GENERAL };
    CSpinButtonCtrl _m_quantitySpin;
    CEdit _m_quantityEdit;
    CEdit _m_messageEdit;
    CString _m_message;
    int _m_quantityChoice;
    CString _m_typeName;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnKillFocusQuantityEdit();
    afx_msg void OnRandomQtyRadio();
    afx_msg void OnCustomQtyRadio();
    DECLARE_MESSAGE_MAP()

private:
    TGameResource* _m_pResource;
    EGameVersion _m_mapVersion;
    unsigned int _m_quantity;
    bool _m_bModified;
};

#endif
