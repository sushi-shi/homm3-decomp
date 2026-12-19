// The spells page of the hero prototype sheet: the spells dialog over the
// page's frame, filled with the edited prototype's spells.
//
// Evidence: GOG only. The original and edited prototypes are at 0x8c, then
// the map version, the modified flag and the dialog (0xa4 bytes).
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSSPELLSPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSSPELLSPAGE_H

#include <memory>

#include "gameversion.h"
#include "Editor/resource.h"

class TSpellsDlg;
class THeroPrototype;

class THeroPrototypePropsSpellsPage : public CPropertyPage {
public:
    THeroPrototypePropsSpellsPage(const THeroPrototype& oldPrototype, THeroPrototype* pNewPrototype, EGameVersion mapVersion);
    virtual ~THeroPrototypePropsSpellsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_SPELLS };

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    const THeroPrototype& _m_oldPrototype;
    THeroPrototype* _m_pNewPrototype;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::auto_ptr<TSpellsDlg> _m_pSpellsDlg;
};

#endif  /* HOMM3_EDITOR_HEROPROTOTYPEPROPSSPELLSPAGE_H */
