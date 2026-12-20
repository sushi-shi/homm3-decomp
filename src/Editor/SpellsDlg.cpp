// The spell check list. Only school spells that are not disabled by default
// are listed, in two columns, each item's data its spell.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/SpellsDlg.h"

TSpellsDlg::TSpellsDlg(CWnd* pParent, EGameVersion mapVersion)
    : CDialog(TSpellsDlg::IDD, pParent),
      _m_mapVersion(mapVersion)
{
    if (!Create(TSpellsDlg::IDD, pParent))
        throw TRuntimeError();
}

void TSpellsDlg::setSpells(const std::bitset<kNumSpells>& spells)
{
    _m_spells = spells;
    int count = _m_spellsList.GetCount();
    for (int index = 0; index < count; index++)
        _m_spellsList.SetCheck(index, _m_spells[_m_spellsList.GetItemData(index)]);
}

void TSpellsDlg::enableSpells(bool bEnable)
{
    int count;
    int index;
    if (bEnable) {
        if (!_m_bEnabled) {
            _m_bEnabled = true;
            count = _m_spellsList.GetCount();
            for (index = 0; index < count; index++)
                _m_spellsList.Enable(index, TRUE);
        }
    } else if (_m_bEnabled) {
        _m_bEnabled = false;
        count = _m_spellsList.GetCount();
        for (index = 0; index < count; index++)
            _m_spellsList.Enable(index, FALSE);
    }
}

void TSpellsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_SPELLS_LIST, _m_spellsList);
}

BEGIN_MESSAGE_MAP(TSpellsDlg, CDialog)
    ON_CLBN_CHKCHANGE(IDC_SPELLS_LIST, OnCheckChangeSpellsList)
END_MESSAGE_MAP()

// Start with no spells checked and list the spells.
BOOL TSpellsDlg::OnInitDialog()
{
    GetDlgItem(IDC_SPELLS_STATIC)->SetWindowText(SSpellsDlgText::kSpellsStaticStr);
    _m_spells = THeroPrototype::TSpells();
    CDialog::OnInitDialog();
    CRect rect;
    _m_spellsList.GetClientRect(&rect);
    _m_spellsList.SetColumnWidth(rect.Width() / 2);
    for (unsigned int spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellsList.SetItemData(_m_spellsList.AddString(akSpellTraits[spell].m_name), spell);
    }
    _m_bEnabled = true;
    return TRUE;
}

// Follow the changed check; before Shadow of Death a newly checked spell
// clears the one checked before it.
void TSpellsDlg::OnCheckChangeSpellsList()
{
    int curSel = _m_spellsList.GetCurSel();
    unsigned int spell = _m_spellsList.GetItemData(curSel);
    if (_m_mapVersion >= GAME_VERSION_SOD)
        _m_spells[spell] = _m_spellsList.GetCheck(curSel) != 0;
    else if (_m_spellsList.GetCheck(curSel)) {
        if (!_m_spells[spell]) {
            _m_spells[spell] = true;
            int count = _m_spellsList.GetCount();
            for (int index = 0; index < count; index++) {
                if (index != curSel && _m_spellsList.GetCheck(index)) {
                    unsigned int otherSpell = _m_spellsList.GetItemData(index);
                    _m_spellsList.SetCheck(index, BST_UNCHECKED);
                    _m_spells[otherSpell] = false;
                    return;
                }
            }
        }
    } else
        _m_spells[spell] = false;
}
