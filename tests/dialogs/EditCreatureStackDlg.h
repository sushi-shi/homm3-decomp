// The map editor's creature stack dialog (include/Editor/EditCreatureStackDlg.h),
// written against the dialog library: the model for the others. Eight
// creatures stand in for the game's.
#ifndef HOMM3_TESTS_EDITCREATURESTACKDLG_H
#define HOMM3_TESTS_EDITCREATURESTACKDLG_H

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

#include <bitset>

enum TCreatureType {
    eCreatureArcher,
    eCreatureGriffin,
    eCreatureAngel,
    eCreatureCentaur,
    eCreatureDwarf,
    eCreatureUnused,
    eCreatureElf,
    eCreaturePeasant,
    kNumCreatureTypes
};

struct TCreatureTypeTraits {
    const char* m_name;
    i32 townType;
    i32 level;
};

extern const TCreatureTypeTraits akCreatureTypeTraits[kNumCreatureTypes];

class TCreatureStack {
public:
    enum { s_kMaxQuantity = 9999 };

    TCreatureStack(TCreatureType creatureType, u32 quantity) : _m_creatureType(creatureType), _m_quantity(quantity) {}

    TCreatureType getCreatureType() const { return _m_creatureType; }
    u32 getQuantity() const { return _m_quantity; }

private:
    TCreatureType _m_creatureType;
    u32 _m_quantity;
};

class TEditCreatureStackDlg : public dialogs::Dialog {
public:
    // A new stack: one of the first allowed creature that has a level.
    explicit TEditCreatureStackDlg(const std::bitset<kNumCreatureTypes>& abAllowedCreature);
    // An existing stack, whose creature stays allowed.
    TEditCreatureStackDlg(const TCreatureStack& stack, const std::bitset<kNumCreatureTypes>& abAllowedCreature);

    const TCreatureStack& getStack() const { return _m_stack; }

    enum { IDD = IDD_EDIT_CREATURE_STACK };
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_STACK_QUANTITY_SPIN);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_STACK_QUANTITY_EDIT);
    dialogs::Combo& _m_typeCombo = get<dialogs::Combo>(IDC_TYPE_COMBO);

protected:
    void onInit() override;
    void onOK() override;
    void OnKillFocusQuantityEdit();

private:
    TCreatureStack _m_stack;
    std::bitset<kNumCreatureTypes> _m_abAllowedCreature;
};

#endif
