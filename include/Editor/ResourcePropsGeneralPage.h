// The general page of the resource property sheet: the resource's type
// name, a random or a custom quantity and its pickup message. The quantity
// radio's data is 0 for random and 1 for custom.
#ifndef HOMM3_EDITOR_RESOURCEPROPSGENERALPAGE_H
#define HOMM3_EDITOR_RESOURCEPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameResource;

class TResourcePropsGeneralPage : public dialogs::Page {
public:
    TResourcePropsGeneralPage(TGameResource* pResource, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    u32 getQuantity() const { return _m_quantity; }
    utf8::Text getMessage() const { return _m_message; }

    enum { IDD = IDD_RESOURCE_PROPS_GENERAL };
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_QUANTITY_SPIN);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_QUANTITY_EDIT);
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    utf8::Text _m_message;
    i32 _m_quantityChoice;
    utf8::Text _m_typeName;

    void onInit() override;
    void onOK() override;

protected:
    void OnKillFocusQuantityEdit();
    void OnRandomQtyRadio();
    void OnCustomQtyRadio();

private:
    TGameResource* _m_pResource;
    EGameVersion _m_mapVersion;
    u32 _m_quantity;
    bool _m_bModified;
};

#endif
