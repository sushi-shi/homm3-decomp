// The properties of the objects and of the map, each in a dialog of its kind.
// A dialog works on the map copy or the object that it is given, and the view
// commits the copy if the dialog changed something.
#include "Editor/MapView.h"
#include "terrain.h"

#include "retailobjecttype.h"
#include "Dialogs/Desktop.h"
#include "Editor/FormattedStdString.h"
#include "Editor/BlackBox.h"
#include "Editor/Event.h"
#include "Editor/GameResource.h"
#include "Editor/Generator.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/QuestGuard.h"
#include "Editor/SeersHut.h"
#include "Editor/Town.h"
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

// Stands where a dialog is still to come, which it names. Nothing is changed.
// Each of the original's was made in one of these ways, ran, and told by
// wasModified() what the function here returns:
//
//     (pMap, bSecondLayer, objID)         THeroPlaceholderPropsDlg, TPrisonPropsSheet, TTownPropsSheet,
//                                         TSeersHutPropsDlg, TRandomGeneratorPropsDlg,
//                                         TRandomlyAlignedGeneratorPropsDlg, TQuestGuardPropsDlg
//     (pMap, bSecondLayer, objID, true)   TNonRandomHeroPropsSheet, TRandomHeroPropsSheet
//     (pObj, pMap->getVersion())          TMonsterPropsSheet, TGarrisonPropsDlg, TArtifactPropsSheet,
//                                         TSpellScrollPropsSheet, TResourcePropsSheet, TBlackBoxPropsSheet,
//                                         TWitchHutPropsDlg
//     (pObj)                              TFlaggablePropsDlg, TAbandonedMinePropsDlg, TSignPropsDlg,
//                                         TScholarPropsDlg, THolyGrailPropsDlg, TShrinePropsDlg,
//                                         TRandomlyLeveledGeneratorPropsDlg
//     (pObj, availablePlayers, pMap->getVersion())
//                                         TEventPropsSheet, with the players present on the map
//     (&map, specialTileFrequency)        TMapSpecsSheet, TMapDoc::getSpecialTileFrequency()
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

bool TMapView::onEditProperties(THeroPlaceholder* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "THeroPlaceholderPropsDlg");
}

bool TMapView::onEditProperties(TNonRandomHero* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TNonRandomHeroPropsSheet");
}

bool TMapView::onEditProperties(TRandomHero* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TRandomHeroPropsSheet");
}

bool TMapView::onEditProperties(TPrison* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TPrisonPropsSheet");
}

bool TMapView::onEditProperties(TTown* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TTownPropsSheet");
}

bool TMapView::onEditProperties(TEvent* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TEventPropsSheet");
}

bool TMapView::onEditProperties(TMonster* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TMonsterPropsSheet");
}

// Of an abandoned mine only the owner could be set, and it has none: its
// subtype is kNumGameResourceTypes.
bool TMapView::onEditProperties(TFlaggableObject* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID)
{
    if ((pObj->getType() == MINE || pObj->getType() == ABANDONED_MINE) && pObj->getExtra() >= kNumGameResourceTypes)
        return onEditProperties(static_cast<TGameObject*>(pObj), pMap, bSecondLayer, objID);
    return reportMissingDialog(pObj->getTypeName(), "TFlaggablePropsDlg");
}

bool TMapView::onEditProperties(TAbandonedMine* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TAbandonedMinePropsDlg");
}

bool TMapView::onEditProperties(TGarrison* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TGarrisonPropsDlg");
}

bool TMapView::onEditProperties(TSign* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TSignPropsDlg");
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

bool TMapView::onEditProperties(TBlackBox* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TBlackBoxPropsSheet");
}

bool TMapView::onEditProperties(TScholar* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TScholarPropsDlg");
}

bool TMapView::onEditProperties(TSeersHut* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TSeersHutPropsDlg");
}

bool TMapView::onEditProperties(THolyGrail* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "THolyGrailPropsDlg");
}

bool TMapView::onEditProperties(TShrine* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TShrinePropsDlg");
}

bool TMapView::onEditProperties(TRandomGenerator* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TRandomGeneratorPropsDlg");
}

bool TMapView::onEditProperties(TRandomlyAlignedGenerator* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TRandomlyAlignedGeneratorPropsDlg");
}

bool TMapView::onEditProperties(TRandomlyLeveledGenerator* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TRandomlyLeveledGeneratorPropsDlg");
}

bool TMapView::onEditProperties(TQuestGuard* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TQuestGuardPropsDlg");
}

bool TMapView::onEditProperties(TWitchHut* pObj, TGameMap*, bool, u32)
{
    return reportMissingDialog(pObj->getTypeName(), "TWitchHutPropsDlg");
}

// Edit the map's specifications on a copy. When they changed, back the map
// up for undo, commit the copy, give the obstacle mask a second layer or
// take it away to match the map, and leave the underground if the map
// lost it.
void TMapView::OnToolsMapSpecifications()
{
    TGameMap map(*_getPMap());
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
