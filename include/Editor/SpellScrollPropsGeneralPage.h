// The general page of the spell scroll property sheet, the artifact general
// page plus a spell combo: the scroll's type name, its spell and its pickup
// message.
#ifndef HOMM3_EDITOR_SPELLSCROLLPROPSGENERALPAGE_H
#define HOMM3_EDITOR_SPELLSCROLLPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "armygrp.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TSpellScroll;

class TSpellScrollPropsGeneralPage : public dialogs::Page {
public:
    TSpellScrollPropsGeneralPage(TSpellScroll* pSpellScroll, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    utf8::Text getMessage() const { return _m_message; }
    SpellID getSpell() const { return _m_spell; }

    enum { IDD = IDD_SPELL_SCROLL_PROPS_GENERAL };
    dialogs::Combo& _m_spellCombo = get<dialogs::Combo>(IDC_SCROLL_SPELL_COMBO);
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    utf8::Text _m_typeName;
    utf8::Text _m_message;

    void onInit() override;
    void onOK() override;

private:
    TSpellScroll* _m_pSpellScroll;
    EGameVersion _m_mapVersion;
    SpellID _m_spell;
    bool _m_bModified;
};

#endif
