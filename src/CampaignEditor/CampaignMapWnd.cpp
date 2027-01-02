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

// What a turn of the wheel and an arrow of a scroll bar move the map by.
enum { kLine = 32 };

TCampaignMapWnd::TCampaignMapWnd(TCampaignMapWndClient* pClient)
    : _m_pClient(pClient), _m_selectedScenario(0), _m_pPicture(new Bitmap16Bit(kMapWidth, kMapHeight)), _m_version(0)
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
    _m_pMapImage->Draw(0, 0, kMapWidth, kMapHeight, _m_pPicture.get(), 0, 0, false);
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
        pImage->Draw(0, 0, pImage->GetWidth(), pImage->GetHeight(), _m_pPicture.get(), traits.m_offsetX, traits.m_offsetY, true);
    }
    ++_m_version;
}

// A bar that is there takes some of the room that the other one needs.
void TCampaignMapWnd::OnSize()
{
    using dialogs::Axis;
    showScrollBar(Axis::Across, false);
    showScrollBar(Axis::Down, client().height < kMapHeight);
    showScrollBar(Axis::Across, client().width < kMapWidth);
    showScrollBar(Axis::Down, client().height < kMapHeight);
    _scrollTo(Axis::Across, scrollBar(Axis::Across).position);
    _scrollTo(Axis::Down, scrollBar(Axis::Down).position);
}

void TCampaignMapWnd::_scrollTo(dialogs::Axis axis, i32 position)
{
    const bool bAcross = axis == dialogs::Axis::Across;
    ScrollBar bar = { bAcross ? kMapWidth : kMapHeight, bAcross ? client().width : client().height, 0 };
    bar.position = bar.after(dialogs::ScrollStep::To, position);
    setScrollBar(axis, bar);
}

void TCampaignMapWnd::onScroll(dialogs::Axis axis, dialogs::ScrollStep step, i32 position)
{
    _scrollTo(axis, scrollBar(axis).after(step, position, kLine));
}

void TCampaignMapWnd::onWheel(i32 notches, u32)
{
    _scrollTo(dialogs::Axis::Down, scrollBar(dialogs::Axis::Down).position - notches * kLine);
}

dialogs::Point TCampaignMapWnd::getPlace(dialogs::Point pixel) const
{
    return { pixel.x + max((client().width - kMapWidth) / 2, 0) - scrollBar(dialogs::Axis::Across).position,
             pixel.y + max((client().height - kMapHeight) / 2, 0) - scrollBar(dialogs::Axis::Down).position };
}

dialogs::Point TCampaignMapWnd::_getPointedPixel() const
{
    const dialogs::Point corner = getPlace({ 0, 0 });
    return { pointer().x - corner.x, pointer().y - corner.y };
}

void TCampaignMapWnd::onPaint(dialogs::Drawing& drawing)
{
    drawing.picture(getPlace({ 0, 0 }), _m_pPicture->GetMap(), kMapWidth, kMapHeight,
                    _m_pPicture->GetPitch() / Bitmap16Bit::PixelSize, _m_version);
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
i32 TCampaignMapWnd::_getScenario(dialogs::Point pixel) const
{
    const TCampaignMapTraits& mapTraits = _m_pClient->getCampaign()->getMapTraits();
    i32 scenario;
    for (scenario = 0; scenario < getNumRegions(mapTraits); scenario++) {
        const TCampaignMapTraits::TRegionTraits& traits = mapTraits.m_akRegionTraits[scenario];
        i32 imageX = pixel.x - traits.m_offsetX;
        i32 imageY = pixel.y - traits.m_offsetY;
        const Bitmap816* pImage = _m_regionImages[scenario].m_selected[0].get();
        if (imageX >= 0 && imageX < pImage->GetWidth() && imageY >= 0 && imageY < pImage->GetHeight()
            && *pImage->GetMap(imageX, imageY) >= 10)
            break;
    }
    return scenario;
}

// The right button opens the menu for the region that it selects.
void TCampaignMapWnd::onButtonDown(dialogs::MouseButton button, u32)
{
    if (button == dialogs::MouseButton::Middle)
        return;
    i32 scenario = _getScenario(_getPointedPixel());
    if (scenario < getNumRegions(_m_pClient->getCampaign()->getMapTraits()) && scenario != _m_selectedScenario) {
        _m_selectedScenario = scenario;
        _m_pClient->selectScenario(scenario);
        update();
    }
    if (button == dialogs::MouseButton::Right) {
        dialogs::Menu menu(dialogs::Desktop::current().resources().menu(IDR_SCENARIO_MENU));
        menu.setTexts({ kPropertiesStr });
        dialogs::runContextMenu(menu);
    }
}

void TCampaignMapWnd::onDoubleClick()
{
    OnScenarioProperties();
}

void TCampaignMapWnd::onPointerMoved(dialogs::Point)
{
    setTip(getTip(_getPointedPixel()));
}

utf8::Text TCampaignMapWnd::getTip(dialogs::Point pixel) const
{
    const TCampaign* pCampaign = _m_pClient->getCampaign();
    const i32 scenario = _getScenario(pixel);
    if (scenario == getNumRegions(pCampaign->getMapTraits()))
        return utf8::Text();
    const TCampaignMapTraits::TRegionTraits& traits = pCampaign->getMapTraits().m_akRegionTraits[scenario];
    const TCampaignScenarioMap* pMap = pCampaign->getScenario(scenario).getMap();
    return pMap != NULL ? pMap->m_name + " - " + traits.m_name : utf8::Text(traits.m_name);
}

void TCampaignMapWnd::OnScenarioProperties()
{
    _m_pClient->editScenario(_m_selectedScenario);
}
