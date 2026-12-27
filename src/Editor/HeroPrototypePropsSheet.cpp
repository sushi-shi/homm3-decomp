// The properties sheet of one hero's map definition. The pages edit a copy
// of the map's prototype; the players on the map may hire the hero.
#include "Editor/common.h"

#include "Editor/HeroPrototypePropsArtifactsPage.h"
#include "Editor/HeroPrototypePropsBiographyPage.h"
#include "Editor/HeroPrototypePropsPriSkillsPage.h"
#include "Editor/HeroPrototypePropsSecSkillsPage.h"
#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/HeroPrototypePropsSpellsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsSheet::THeroPrototypePropsSheet(TGameMap& gameMap, THeroID heroID)
    : Sheet(SHeroPrototypePropsSheetText::kCaptionStr),
      _m_map(gameMap),
      _m_heroID(heroID),
      _m_prototype(gameMap.getHeroPrototype(heroID)),
      _m_disableOKCtr(0)
{
    TPlayerMask playersPresent;
    for (i32 player = 0; player < kNumPlayers; player++)
        playersPresent[player] = _m_map.isPlayerPresent(TPlayer(player));
    _m_pGeneralPage.reset(new THeroPrototypePropsGeneralPage(this, _m_heroID, &_m_prototype, playersPresent));
    _m_pBiographyPage = std::make_unique<THeroPrototypePropsBiographyPage>(&_m_prototype);
    _m_pPriSkillsPage = std::make_unique<THeroPrototypePropsPriSkillsPage>(&_m_prototype);
    _m_pSecSkillsPage = std::make_unique<THeroPrototypePropsSecSkillsPage>(&_m_prototype);
    _m_pArtifactsPage = std::make_unique<THeroPrototypePropsArtifactsPage>(&_m_prototype, _m_map.getVersion());
    _m_pSpellsPage = std::make_unique<THeroPrototypePropsSpellsPage>(&_m_prototype, _m_map.getVersion());
    addPage(*_m_pGeneralPage);
    addPage(*_m_pBiographyPage);
    addPage(*_m_pPriSkillsPage);
    addPage(*_m_pSecSkillsPage);
    addPage(*_m_pArtifactsPage);
    addPage(*_m_pSpellsPage);
}

THeroPrototypePropsSheet::~THeroPrototypePropsSheet() = default;

bool THeroPrototypePropsSheet::wasModified() const
{
    return _m_pGeneralPage->wasModified() || _m_pBiographyPage->wasModified() || _m_pPriSkillsPage->wasModified()
           || _m_pSecSkillsPage->wasModified() || _m_pArtifactsPage->wasModified() || _m_pSpellsPage->wasModified();
}

// A reason to hold OK off went away; when none is left, OK is enabled.
void THeroPrototypePropsSheet::onEnableOK()
{
    if (--_m_disableOKCtr == 0)
        control(IDOK).enable();
}

// A reason to hold OK off; the first one disables it.
void THeroPrototypePropsSheet::onDisableOK()
{
    if (_m_disableOKCtr++ == 0)
        control(IDOK).enable(false);
}

i32 THeroPrototypePropsSheet::run()
{
    i32 result = Sheet::run();
    if (result == IDOK && wasModified())
        _m_map.setHeroPrototype(_m_heroID, _m_prototype);
    return result;
}
