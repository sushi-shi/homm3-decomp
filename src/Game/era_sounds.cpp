#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "button.h"
#include "era.h"
#include "era_settings.h"
#include "era_sounds.h"
#include "game.h"
#include "hero.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "sample.h"
#include "soundmgr.h"
#include "town.h"
#include "winmgr.h"

#include <set>

namespace Era {
static sample* s_release;
static std::set<const button*> s_down;

void switchClickSounds()
{
    // SoundSettings::CreatePatches and 0x1000C020. Keep one reference to each sound for
    // the life of the buttons. Repeated GetSample calls would add a reference on every switch.
    static sample* original = button::click_sample;
    button::click_sample = original;
    s_down.clear();
    s_release = NULL;
    if (installed() && settings().alternativeClick) {
        static sample* press = ResourceManager::GetSample("BUTTON0.wav");
        static sample* release = ResourceManager::GetSample("BUTTON1.wav");
        if (press && release) {
            button::click_sample = press;
            s_release = release;
        }
    }
}

// DefButtonOnDraw (0x1000B9F0) can see more than one selected button. A redraw while
// covered cancels the sound. Destroying a pressed button cannot leave its address armed.
void buttonDrawn(const button& shown)
{
    if (!s_release)
        return;
    const bool top = gpWindowManager && shown.parentWindow == gpWindowManager->GetTopWindow();
    if (top && (shown.status & widget::WIDGET_SELECTED))
        s_down.insert(&shown);
    else if (s_down.erase(&shown) && top && (shown.status & widget::WIDGET_ACTIVE))
        releaseSound();
}

void buttonGone(const button& gone)
{
    if (s_release)
        s_down.erase(&gone);
}

void releaseSound()
{
    if (!s_release || !gpSoundManager)
        return;
    const int saved = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = true;
    s_release->memSample.memVolume = BUTTON_CLICK_VOLUME;
    s_release->memSample.memLooping = MILES_PLAY_ONCE;
    s_release->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
    gpSoundManager->MemorySample(s_release);
    gpSoundManager->m_playSounds = saved;
}

bool mapSoundsOff()
{
    return plugins() && !settings().backgroundLooping;
}

void switchMapSounds()
{
    if (!gpAdvManager || !gpAdvManager->advWindow)
        return;
    if (!gConfig.soundOn || mapSoundsOff()) {
        gpAdvManager->SetEnvironmentOrigin(type_point(-1, 0, 0), true);
        return;
    }
    // ApplyBackgroundSoundsState (0x1000BB00) resumes at the local player's
    // selection even when the map has been dragged away from it.
    const playerData* player = gpGame->GetLocalPlayer();
    town* city = gpGame->GetTown(player->currTown);
    if (city)
        gpAdvManager->SetEnvironmentOrigin(city->get_location(), false);
    else {
        hero* selected = gpGame->GetHero(player->currHero);
        if (selected)
            gpAdvManager->SetEnvironmentOrigin(selected->get_location(), false);
    }
}
}
