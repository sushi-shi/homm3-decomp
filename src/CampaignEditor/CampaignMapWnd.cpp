// The campaign map window. The map image and the region images come from
// the campaign map traits.
#include "CampaignEditor/common.h"

#include "campaignmap.h"
#include "resourcemanager.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignMapWnd.h"
#include "CampaignEditor/resource.h"

// The size of the campaign map images.
enum { kMapWidth = 456, kMapHeight = 600 };

TCampaignMapWnd::TCampaignMapWnd(TCampaignMapWndClient* pClient) : _m_pClient(pClient), _m_selectedScenario(0)
{
    onCommand(ID_SCENARIO_PROPERTIES, &TCampaignMapWnd::OnScenarioProperties);
}

template <class TBitmap>
static TResourcePtr<TBitmap> checked(TBitmap* pImage)
{
    if (pImage == NULL)
        throw TRuntimeError();
    return TResourcePtr<TBitmap>(pImage);
}

// Load the campaign's map image and, for every region, its selected,
// enabled and conquered image in each player color, then select the first
// region.
void TCampaignMapWnd::initialUpdate()
{
    const TCampaignMapTraits& mapTraits = _m_pClient->getCampaign()->getMapTraits();
    _m_pMapImage = checked(ResourceManager::GetBitmap16(mapTraits.m_imageName));
    _m_regionImages = make_unique<TRegionImages[]>(getNumRegions(mapTraits));
    for (i32 scenario = 0; scenario < getNumRegions(mapTraits); scenario++) {
        const TCampaignMapTraits::TRegionTraits& traits = mapTraits.m_akRegionTraits[scenario];
        TRegionImages& images = _m_regionImages[scenario];
        for (u32 color = 0; color < kNumPlayers; color++) {
            images.m_selected[color] = checked(ResourceManager::GetBitmap816(traits.m_selectedImageName[color]));
            images.m_enabled[color] = checked(ResourceManager::GetBitmap816(traits.m_enabledImageName[color]));
            images.m_conquered[color] = checked(ResourceManager::GetBitmap816(traits.m_conqueredImageName[color]));
        }
    }
    _m_selectedScenario = 0;
    _m_pClient->selectScenario(0);
    update();
}

// Draw the map, then each region in its color: the selected image for the
// selected region, the enabled one for a region with a map and the
// conquered one for a region without.
void TCampaignMapWnd::update()
{
    const TCampaign* pCampaign = _m_pClient->getCampaign();
    Bitmap16Bit picture(kMapWidth, kMapHeight);
    _m_pMapImage->Draw(0, 0, kMapWidth, kMapHeight, &picture, 0, 0, false);
    for (i32 scenario = 0; scenario < getNumRegions(pCampaign->getMapTraits()); scenario++) {
        const TCampaignMapTraits::TRegionTraits& traits = pCampaign->getMapTraits().m_akRegionTraits[scenario];
        const i32 color = pCampaign->getScenario(scenario).getRegionColor();
        const Bitmap816* pImage;
        if (scenario == _m_selectedScenario)
            pImage = _m_regionImages[scenario].m_selected[color].get();
        else if (pCampaign->getScenario(scenario).getMap() != NULL)
            pImage = _m_regionImages[scenario].m_enabled[color].get();
        else
            pImage = _m_regionImages[scenario].m_conquered[color].get();
        pImage->Draw(0, 0, pImage->GetWidth(), pImage->GetHeight(), &picture, traits.m_offsetX, traits.m_offsetY, true);
    }
    setImage(dialogs::imageFrom15Bit(picture.GetMap(), kMapWidth, kMapHeight, picture.GetPitch() / Bitmap16Bit::PixelSize));
}

// The region at a pixel of the map, or the region count for none. A region's
// image covers a box on the map; only its pixels of palette index 10 and up
// belong to the region, the rest let the regions after it be found.
//
//     map image
//     +--------------------------------------+
//     |  region offset                       |
//     |  +--------+                          |
//     |  | ..##.. |    # index 10 and up: hit|
//     |  | .####. |    . below 10: look on   |
//     |  +--------+                          |
//     +--------------------------------------+
//     image pixel = point - region offset
i32 TCampaignMapWnd::_getScenario(i32 x, i32 y) const
{
    const TCampaignMapTraits& mapTraits = _m_pClient->getCampaign()->getMapTraits();
    i32 scenario;
    for (scenario = 0; scenario < getNumRegions(mapTraits); scenario++) {
        const TCampaignMapTraits::TRegionTraits& traits = mapTraits.m_akRegionTraits[scenario];
        i32 imageX = x - traits.m_offsetX;
        i32 imageY = y - traits.m_offsetY;
        const Bitmap816* pImage = _m_regionImages[scenario].m_selected[0].get();
        if (imageX >= 0 && imageX < pImage->GetWidth() && imageY >= 0 && imageY < pImage->GetHeight()
            && *pImage->GetMap(imageX, imageY) >= 10)
            break;
    }
    return scenario;
}

void TCampaignMapWnd::onPress(i32 x, i32 y)
{
    i32 scenario = _getScenario(x, y);
    if (scenario < getNumRegions(_m_pClient->getCampaign()->getMapTraits()) && scenario != _m_selectedScenario) {
        _m_selectedScenario = scenario;
        _m_pClient->selectScenario(scenario);
        update();
    }
}

void TCampaignMapWnd::onDoublePress(i32, i32)
{
    OnScenarioProperties();
}

string TCampaignMapWnd::tip(i32 x, i32 y) const
{
    const TCampaign* pCampaign = _m_pClient->getCampaign();
    const i32 scenario = _getScenario(x, y);
    if (scenario == getNumRegions(pCampaign->getMapTraits()))
        return string();
    const TCampaignMapTraits::TRegionTraits& traits = pCampaign->getMapTraits().m_akRegionTraits[scenario];
    const TCampaignScenarioMap* pMap = pCampaign->getScenario(scenario).getMap();
    return pMap != NULL ? pMap->m_name + " - " + traits.m_name : string(traits.m_name);
}

void TCampaignMapWnd::OnScenarioProperties()
{
    _m_pClient->editScenario(_m_selectedScenario);
}

void TCampaignMapWnd::onRightClick(i32 x, i32 y)
{
    onPress(x, y);
    dialogs::Menu menu(dialogs::Desktop::current().resources().menu(IDR_SCENARIO_MENU));
    menu.setTexts({ kPropertiesStr });
    dialogs::runContextMenu(menu);
}
