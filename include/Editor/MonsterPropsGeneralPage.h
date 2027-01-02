// The general page of the monster property sheet: the creature's name, a
// random or a custom quantity, the disposition, the flee and growth flags
// and the message. The sheet reads the edited values through the getters.
#ifndef HOMM3_EDITOR_MONSTERPROPSGENERALPAGE_H
#define HOMM3_EDITOR_MONSTERPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TMonster;

class TMonsterPropsGeneralPage : public dialogs::Page {
public:
    TMonsterPropsGeneralPage(TMonster* pMonster, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    u32 getQuantity() const { return _m_quantity; }
    i32 getDisposition() const { return _m_disposition; }
    bool getBNeverFlees() const { return _m_bNeverFlees != 0; }
    bool getBNeverGrows() const { return _m_bNeverGrows != 0; }
    utf8::Text getMessage() const { return _m_message; }

    enum { IDD = IDD_MONSTER_PROPS_GENERAL };
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_QUANTITY_SPIN);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_QUANTITY_EDIT);
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    utf8::Text _m_typeName;
    i32 _m_disposition;
    utf8::Text _m_message;
    // 0 for a random quantity, 1 for a custom one.
    i32 _m_quantityChoice;
    i32 _m_bNeverFlees;
    i32 _m_bNeverGrows;

    void onInit() override;
    void onOK() override;

protected:
    void OnKillFocusQuantityEdit();
    void OnRandomQtyRadio();
    void OnCustomQtyRadio();

private:
    TMonster* _m_pMonster;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    u32 _m_quantity;
};

#endif
