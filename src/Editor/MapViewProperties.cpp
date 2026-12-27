// The properties of the objects and of the map, each in a dialog of its kind.
// A dialog works on the map copy or the object that it is given, and the view
// commits the copy if the dialog changed something.
#include "Editor/MapView.h"
#include "terrain.h"

#include "retailobjecttype.h"
#include "Dialogs/Desktop.h"
#include "Editor/AbandonedMinePropsDlg.h"
#include "Editor/BlackBox.h"
#include "Editor/Event.h"
#include "Editor/FlaggablePropsDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameResource.h"
#include "Editor/GarrisonPropsDlg.h"
#include "Editor/Generator.h"
#include "Editor/HeroPlaceholderPropsDlg.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/HolyGrailPropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/QuestGuard.h"
#include "Editor/RandomGeneratorPropsDlg.h"
#include "Editor/ScholarPropsDlg.h"
#include "Editor/SeersHut.h"
#include "Editor/ShrinePropsDlg.h"
#include "Editor/SignPropsDlg.h"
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
    control(ID_HELP).remove();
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

// Stands where a dialog is still to come, which it names. Nothing is changed.
bool reportMissingDialog(const std::string& object, const char* dialog)
{
    dialogs::messageBox("The dialog for the properties of \"" + object + "\" is not in this version of the editor yet ("
                            + dialog + ").",
                        kAppTitleStr, dialogs::Buttons::OK, dialogs::Sign::Information);
    return false;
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

// --- Dialogs that are still to come ---------------------------------------------
//
// Each is made as its line says and goes to runDialog, as above. When the last
// is there, reportMissingDialog goes too.

// Quests and rewards:
//     TSeersHutPropsDlg(pMap, bSecondLayer, objID)
//     TQuestGuardPropsDlg(pMap, bSecondLayer, objID)
bool TMapView::onEditProperties(TSeersHut* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TSeersHutPropsDlg");
}

bool TMapView::onEditProperties(TQuestGuard* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TQuestGuardPropsDlg");
}

// Events, boxes, monsters and treasure:
//     TEventPropsSheet(pObj, availablePlayers, pMap->getVersion()), a TPlayerMask
//         with every player for whom pMap->isPlayerPresent holds
//     TBlackBoxPropsSheet(pObj, pMap->getVersion())
//     TMonsterPropsSheet(pObj, pMap->getVersion())
//     TArtifactPropsSheet(pObj, pMap->getVersion())
//     TSpellScrollPropsSheet(pObj, pMap->getVersion())
//     TResourcePropsSheet(pObj, pMap->getVersion())
bool TMapView::onEditProperties(TEvent* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TEventPropsSheet");
}

bool TMapView::onEditProperties(TBlackBox* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TBlackBoxPropsSheet");
}

bool TMapView::onEditProperties(TMonster* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TMonsterPropsSheet");
}

bool TMapView::onEditProperties(TGameArtifact* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TArtifactPropsSheet");
}

bool TMapView::onEditProperties(TSpellScroll* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TSpellScrollPropsSheet");
}

bool TMapView::onEditProperties(TGameResource* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TResourcePropsSheet");
}

// Edit the map's specifications on a copy. When they changed, back the map
// up for undo, commit the copy, give the obstacle mask a second layer or
// take it away to match the map, and leave the underground if the map
// lost it.
void TMapView::OnToolsMapSpecifications()
{
    TGameMap map(*_getPMap());
    // Map specifications: TMapSpecsSheet(&map, TMapDoc::getSpecialTileFrequency()).
    if (!reportMissingDialog(map.getName(), "TMapSpecsSheet"))
        return;
    _m_pDocument->backupMap();
    *_getPMap() = map;
    _m_pDocument->SetModifiedFlag(true);
    if (map.isTwoLayer()) {
        if (!_m_pObstacleMask->isTwoLayer())
            _m_pObstacleMask->addSecondLayer();
    } else if (_m_pObstacleMask->isTwoLayer())
        _m_pObstacleMask->removeSecondLayer();
    if (_m_bViewUnderground && !map.isTwoLayer())
        _setViewUnderground(false);
}
