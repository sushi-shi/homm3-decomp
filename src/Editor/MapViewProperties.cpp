// The properties of the objects and of the map, each in a dialog of its kind.
// A dialog works on the map copy or the object that it is given, and the view
// commits the copy if the dialog changed something.
#include "Editor/MapView.h"
#include "terrain.h"

#include "retailobjecttype.h"
#include "Dialogs/Desktop.h"
#include "Editor/AbandonedMinePropsDlg.h"
#include "Editor/ArtifactPropsSheet.h"
#include "Editor/BlackBox.h"
#include "Editor/BlackBoxPropsSheet.h"
#include "Editor/Event.h"
#include "Editor/EventPropsSheet.h"
#include "Editor/FlaggablePropsDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameResource.h"
#include "Editor/GarrisonPropsDlg.h"
#include "Editor/Generator.h"
#include "Editor/HeroPlaceholderPropsDlg.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/HolyGrailPropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsSheet.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsSheet.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/QuestGuard.h"
#include "Editor/QuestGuardPropsDlg.h"
#include "Editor/RandomGeneratorPropsDlg.h"
#include "Editor/ResourcePropsSheet.h"
#include "Editor/ScholarPropsDlg.h"
#include "Editor/SeersHut.h"
#include "Editor/SeersHutPropsDlg.h"
#include "Editor/ShrinePropsDlg.h"
#include "Editor/SignPropsDlg.h"
#include "Editor/SpellScrollPropsSheet.h"
#include "Editor/Town.h"
#include "Editor/TownPropsSheet.h"
#include "Editor/WitchHutPropsDlg.h"
#include "Editor/resource.h"

namespace {
class TObjectPropsDlg : public dialogs::Dialog {
public:
    explicit TObjectPropsDlg(const TGameObject* pObject) : Dialog(IDD_OBJECT_PROPS), _m_pObject(pObject) {}

protected:
    void onInit() override;

private:
    const TGameObject* _m_pObject;
};

void TObjectPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pObject->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDC_NO_PROPERTIES_STATIC).setText(kNoPropertiesStr);
    Dialog::onInit();
}

// Show a dialog or a sheet; whether the player changed something in it.
template <class TDialog>
bool runDialog(TDialog&& dlg)
{
    dlg.run();
    return dlg.wasModified();
}
}

// An object without properties only gets a dialog that says so.
bool TMapView::onEditProperties(TGameObject* pObj, TGameMap*, bool, u32)
{
    TObjectPropsDlg(pObj).run();
    return false;
}

bool TMapView::onEditProperties(THeroPlaceholder*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(THeroPlaceholderPropsDlg(pMap, bSecondLayer, objID));
}

bool TMapView::onEditProperties(TNonRandomHero*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TNonRandomHeroPropsSheet(pMap, bSecondLayer, objID, true));
}

bool TMapView::onEditProperties(TRandomHero*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TRandomHeroPropsSheet(pMap, bSecondLayer, objID, true));
}

bool TMapView::onEditProperties(TPrison*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TPrisonPropsSheet(pMap, bSecondLayer, objID));
}

bool TMapView::onEditProperties(TTown*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TTownPropsSheet(pMap, bSecondLayer, objID));
}

// Of an abandoned mine only the owner could be set, and it has none: its
// subtype is kNumGameResourceTypes.
bool TMapView::onEditProperties(TFlaggableObject* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    if ((pObj->getType() == MINE || pObj->getType() == ABANDONED_MINE) && pObj->getExtra() >= kNumGameResourceTypes)
        return onEditProperties(static_cast<TGameObject*>(pObj), pMap, bSecondLayer, objID);
    return runDialog(TFlaggablePropsDlg(pObj));
}

bool TMapView::onEditProperties(TAbandonedMine* pObj, TGameMap*, bool, u32)
{
    return runDialog(TAbandonedMinePropsDlg(pObj));
}

bool TMapView::onEditProperties(TGarrison* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TGarrisonPropsDlg(pObj, pMap->getVersion()));
}

bool TMapView::onEditProperties(TSign* pObj, TGameMap*, bool, u32)
{
    return runDialog(TSignPropsDlg(pObj));
}

bool TMapView::onEditProperties(TScholar* pObj, TGameMap*, bool, u32)
{
    return runDialog(TScholarPropsDlg(pObj));
}

bool TMapView::onEditProperties(THolyGrail* pObj, TGameMap*, bool, u32)
{
    return runDialog(THolyGrailPropsDlg(pObj));
}

bool TMapView::onEditProperties(TShrine* pObj, TGameMap*, bool, u32)
{
    return runDialog(TShrinePropsDlg(pObj));
}

bool TMapView::onEditProperties(TRandomGenerator*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TRandomGeneratorPropsDlg(pMap, bSecondLayer, objID));
}

bool TMapView::onEditProperties(TRandomlyAlignedGenerator*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TRandomlyAlignedGeneratorPropsDlg(pMap, bSecondLayer, objID));
}

bool TMapView::onEditProperties(TRandomlyLeveledGenerator* pObj, TGameMap*, bool, u32)
{
    return runDialog(TRandomlyLeveledGeneratorPropsDlg(pObj));
}

bool TMapView::onEditProperties(TWitchHut* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TWitchHutPropsDlg(pObj, pMap->getVersion()));
}

bool TMapView::onEditProperties(TSeersHut*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TSeersHutPropsDlg(pMap, bSecondLayer, objID));
}

bool TMapView::onEditProperties(TQuestGuard*, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    return runDialog(TQuestGuardPropsDlg(pMap, bSecondLayer, objID));
}

// An event can be for any of the players on the map.
bool TMapView::onEditProperties(TEvent* pObj, TGameMap* pMap, bool, u32)
{
    TPlayerMask availablePlayers;
    for (u32 player = 0; player < kNumPlayers; ++player)
        availablePlayers[player] = pMap->isPlayerPresent(TPlayer(player));
    return runDialog(TEventPropsSheet(pObj, availablePlayers, pMap->getVersion()));
}

bool TMapView::onEditProperties(TBlackBox* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TBlackBoxPropsSheet(pObj, pMap->getVersion()));
}

bool TMapView::onEditProperties(TMonster* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TMonsterPropsSheet(pObj, pMap->getVersion()));
}

bool TMapView::onEditProperties(TGameArtifact* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TArtifactPropsSheet(pObj, pMap->getVersion()));
}

bool TMapView::onEditProperties(TSpellScroll* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TSpellScrollPropsSheet(pObj, pMap->getVersion()));
}

bool TMapView::onEditProperties(TGameResource* pObj, TGameMap* pMap, bool, u32)
{
    return runDialog(TResourcePropsSheet(pObj, pMap->getVersion()));
}

// Edit the map's specifications on a copy. When they changed, back the map
// up for undo and commit the copy.
void TMapView::OnToolsMapSpecifications()
{
    TGameMap map(*_getPMap());
    TMapSpecsSheet sheet(&map, TMapDoc::getSpecialTileFrequency());
#if HOMM3_FIX_BUGS
    if (sheet.run() != IDOK || !sheet.wasModified())
        return;
#else
    if (!runDialog(sheet))
        return;
#endif
    _m_pDocument->backupMap();
    *_getPMap() = map;
    _m_pDocument->SetModifiedFlag(true);
    _followMapLevels();
}
