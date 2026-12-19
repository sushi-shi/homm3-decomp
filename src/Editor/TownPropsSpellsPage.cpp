// The spells page of the town property sheet. A guild level holds a fixed
// number of spells, so once that many must appear the other spells of the
// level cannot be made obligatory. Before Armageddon's Blade no spell can be
// made obligatory, and a spell the town type never offers cannot be allowed.
//
// Evidence: h3maped 0x4c6c3c..0x4c7653; Loki h3maped object 95.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/FormattedString.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Town.h"
#include "Editor/TownPropsSpellsPage.h"

VA(0x004c6e10, 0x102)
TTownPropsSpellsPage::TTownPropsSpellsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, unsigned int objID)
    : CPropertyPage(TTownPropsSpellsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = kSpellsPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

VA_COMPGEN(0x004c6f12, 0x1c, SCALAR_DELETING_DTOR, TTownPropsSpellsPage)

VA(0x004c6f2e, 0x5f)
TTownPropsSpellsPage::~TTownPropsSpellsPage()
{
}

// List the level's school spells that are not disabled by default in both
// lists, each item's data its spell: checked in the first when obligatory,
// checked in the second when allowed. A random town may get any of them.
VA(0x004c6f8d, 0x1a2)
void TTownPropsSpellsPage::_fillSpellLists(unsigned int level)
{
    TTown* pNewTown = _getNewTown();
    const TTown::TTypeTraits& typeTraits = pNewTown->getTownTypeTraits();
    TTownType townType = pNewTown->getTownType();
    for (unsigned int spell = 0; spell < kNumSpells; spell++) {
        const TSpellTraits& traits = akSpellTraits[spell];
        if (!(traits.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && traits.m_school != const_invalid_school && traits.m_level - 1 == level) {
            int index = _m_obligatorySpellsList.AddString(traits.m_name);
            _m_obligatorySpellsList.SetItemData(index, spell);
            if (_m_newMap.getVersion() >= GAME_VERSION_AB) {
                if (_m_obligatorySpells[spell])
                    _m_obligatorySpellsList.SetCheck(index, BST_CHECKED);
                else {
                    _m_obligatorySpellsList.SetCheck(index, BST_UNCHECKED);
                    if (_m_aNumObligatorySpells[level] == g_spellsPerGuildLevel[level])
                        _m_obligatorySpellsList.Enable(index, FALSE);
                }
            } else
                _m_obligatorySpellsList.Enable(index, FALSE);
            index = _m_disabledSpellsList.AddString(traits.m_name);
            _m_disabledSpellsList.SetItemData(index, spell);
            if (townType < kNumTownTypes && traits.m_townGetsItChance[townType] <= 0) {
                _m_disabledSpellsList.SetCheck(index, BST_UNCHECKED);
                _m_disabledSpellsList.Enable(index, FALSE);
            } else
                _m_disabledSpellsList.SetCheck(index, _m_disabledSpells[spell] ? BST_UNCHECKED : BST_CHECKED);
        }
    }
}

VA(0x004c712f, 0x42)
const TTown* TTownPropsSpellsPage::_getOldTown() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TTown*>(layer.getPObject(_m_objectID));
}

VA(0x004c7171, 0x42)
TTown* TTownPropsSpellsPage::_getNewTown()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TTown*>(pLayer->getPObject(_m_objectID));
}

VA(0x004c71b3, 0x43)
void TTownPropsSpellsPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_SPELL_LEVEL_COMBO, _m_levelCombo);
    DDX_Control(pDX, IDC_OBLIGATORY_SPELLS_LIST, _m_obligatorySpellsList);
    DDX_Control(pDX, IDC_DISABLED_SPELLS_LIST, _m_disabledSpellsList);
}

VA(0x004c71f6, 0x6)
BEGIN_MESSAGE_MAP(TTownPropsSpellsPage, CPropertyPage)
    ON_CBN_SELCHANGE(IDC_SPELL_LEVEL_COMBO, OnSelChangeLevelCombo)
    ON_CLBN_CHKCHANGE(IDC_OBLIGATORY_SPELLS_LIST, OnCheckChangeObligatorySpellsList)
    ON_CLBN_CHKCHANGE(IDC_DISABLED_SPELLS_LIST, OnCheckChangeDisabledSpellsList)
END_MESSAGE_MAP()

// Load the spell masks, count the obligatory spells of each level and list
// the levels the town type's guild has, showing the first.
VA(0x004c71fc, 0x185)
BOOL TTownPropsSpellsPage::OnInitDialog()
{
    GetDlgItem(IDC_SPELL_LEVEL_STATIC)->SetWindowText(STownPropsSpellsPageText::kSpellLevelStaticStr);
    GetDlgItem(IDC_OBLIGATORY_SPELLS_STATIC)->SetWindowText(STownPropsSpellsPageText::kMustAppearStaticStr);
    GetDlgItem(IDC_DISABLED_SPELLS_STATIC)->SetWindowText(STownPropsSpellsPageText::kMayAppearStaticStr);
    _m_bModified = false;
    TTown* pNewTown = _getNewTown();
    const TTown::TTypeTraits& typeTraits = pNewTown->getTownTypeTraits();
    _m_obligatorySpells = pNewTown->getObligatorySpellsMask();
    _m_disabledSpells = pNewTown->getDisabledSpellsMask();
    unsigned int level;
    for (level = 0; level < s_kNumSpellLevels; level++)
        _m_aNumObligatorySpells[level] = 0;
    for (unsigned int spell = 0; spell < kNumSpells; spell++) {
        if (_m_obligatorySpells[spell]) {
            int spellLevel = akSpellTraits[spell].m_level - 1;
            ++_m_aNumObligatorySpells[spellLevel];
        }
    }
    CPropertyPage::OnInitDialog();
    for (level = 0; level < s_kNumSpellLevels; level++) {
        if (typeTraits.hasMageGuildLevel(level)) {
            int index = _m_levelCombo.AddString(TFormattedString("%d", level + 1));
            _m_levelCombo.SetItemData(index, level);
        }
    }
    _m_levelCombo.SetCurSel(0);
    _fillSpellLists(_m_levelCombo.GetItemData(0));
    return TRUE;
}

VA(0x004c7381, 0x81)
void TTownPropsSpellsPage::OnOK()
{
    CPropertyPage::OnOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setObligatorySpellsMask(_m_obligatorySpells);
    pNewTown->setDisabledSpellsMask(_m_disabledSpells);
    _m_bModified = _m_bModified || pNewTown->getObligatorySpellsMask() != _m_pOldTown->getObligatorySpellsMask()
                   || pNewTown->getDisabledSpellsMask() != _m_pOldTown->getDisabledSpellsMask();
}

VA(0x004c7402, 0x52)
void TTownPropsSpellsPage::OnSelChangeLevelCombo()
{
    _m_obligatorySpellsList.ResetContent();
    _m_disabledSpellsList.ResetContent();
    _fillSpellLists(_m_levelCombo.GetItemData(_m_levelCombo.GetCurSel()));
}

// Follow the changed check; reaching the level's spell count disables the
// other unchecked spells, and dropping below it enables them again.
VA(0x004c7454, 0x19d)
void TTownPropsSpellsPage::OnCheckChangeObligatorySpellsList()
{
    int curSel = _m_obligatorySpellsList.GetCaretIndex();
    unsigned int spell = _m_obligatorySpellsList.GetItemData(curSel);
    int level = akSpellTraits[spell].m_level - 1;
    bool bWasObligatory = _m_obligatorySpells[spell];
    bool bObligatory = _m_obligatorySpellsList.GetCheck(curSel) != 0;
    _m_obligatorySpells.set(spell, bObligatory);
    if (bObligatory) {
        if (!bWasObligatory && ++_m_aNumObligatorySpells[level] == g_spellsPerGuildLevel[level]) {
            int count = _m_obligatorySpellsList.GetCount();
            for (int index = 0; index < count; index++) {
                if (index != curSel && !_m_obligatorySpells[_m_obligatorySpellsList.GetItemData(index)])
                    _m_obligatorySpellsList.Enable(index, FALSE);
            }
        }
    } else if (bWasObligatory && _m_aNumObligatorySpells[level]-- == g_spellsPerGuildLevel[level]) {
        int count = _m_obligatorySpellsList.GetCount();
        for (int index = 0; index < count; index++) {
            if (index != curSel && !_m_obligatorySpells[_m_obligatorySpellsList.GetItemData(index)])
                _m_obligatorySpellsList.Enable(index, TRUE);
        }
    }
}

VA(0x004c75f1, 0x62)
void TTownPropsSpellsPage::OnCheckChangeDisabledSpellsList()
{
    int curSel = _m_disabledSpellsList.GetCaretIndex();
    unsigned int spell = _m_disabledSpellsList.GetItemData(curSel);
    _m_disabledSpells[spell] = !_m_disabledSpellsList.GetCheck(curSel);
}
