#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "textresource.h"
#include "soundmgr.h"
#include "objnames.h"
#include "castle.h"
#include "misc.h"
#include "era_repairs.h"
#include "era.h"
#include "era_creature_bank.h"
#include "era_enhancement.h"
#include "era_buttons.h"
#include "era_language.h"
#include "csprite.h"
#include "resourcemanager.h"
#include "era_window.h"
#include "era_profile.h"
#include "era_frame.h"
#include "era_classes.h"
#include "expansion.h"
#include "creature_bank.h"
#include "sskilltraits.h"
#include "advmgr.h"
#include "recruit.h"
#include "university_window.h"
#include "era_creatures.h"
#include "tradpost.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_hooks.h"
#include "era_rules.h"
#include "bridge.h"
#include "state.h"

#include <vector>
#include <stdio.h>
#include <limits.h>
#include <string.h>


namespace Era {

// Numbers that rules keep between games.
static const char* settingsFile()
{
    static char path[MAX_PATH];
    _snprintf(path,sizeof(path)-1,"%s\\enhancements.ini",profileDirectory() ? profileDirectory() : ".");
    return path;
}

bool keepEnhancementSetting(const char* name,int value)
{
    char text[16];
    sprintf(text,"%d",value);
    return WritePrivateProfileStringA("main",name,text,settingsFile())!=0;
}

int enhancementSetting(const char* name,int missing)
{
    return GetPrivateProfileIntA("main",name,missing,settingsFile());
}

CSprite* gemSprite(const char* name, EResourceType type, int width, int height)
{
    const size_t n=name ? strlen(name) : 0;
    if (n<5 || n>=sizeof(resource::TResourceName) || strcspn(name,"\\/:.*?\"<>|")!=n-4 ||
        stricmp(name+n-4,".def") || !ResourceManager::PointToSpriteResource(name))
        return NULL;
    CSprite* sprite=ResourceManager::GetSprite(name);
    if (sprite && (sprite->get_resType()!=type || sprite->GetWidth()!=width ||
                   sprite->GetHeight()!=height || !sprite->HasFrame(0,0))) {
        ResourceManager::Dispose(sprite);
        return NULL;
    }
    return sprite;
}

// AdventureManager_Show/Hide, GEM 0x1000B7A0 and 0x1000BA30. Keep the
// plugin's two tables for the life of the map graphics, loading on first use.
struct HeroPicture {
    bool loaded;
    CSprite* sprite;

    static bool standing(int seq) { return seq < hs_walk_n; }

    void load(const std::string& field)
    {
        const char* name=findModText("gem_plugin.map_item_view.54."+field);
        sprite=gemSprite(name,RType_hero,96,64);
        // DrawHero, DrawHeroShadow and DrawHeroAlpha index the original
        // standing and walking sequences even on a replacement sprite.
        for (int seq=hs_stand_n; sprite && seq<=hs_walk_s; ++seq)
            if (!sprite->HasFrame(seq,standing(seq) ? 0 : 7))
                clear();
        loaded=true;
    }

    void clear()
    {
        if (sprite)
            ResourceManager::Dispose(sprite);
        sprite=NULL;
        loaded=false;
    }
};

enum { HeroImages=1024, ClassImages=128, Sexes=eSexFemale+1 };
static HeroPicture s_heroes[HeroImages], s_classes[Sexes][ClassImages];

// 0x1000B630 checks a valid hero ID before falling back to class and sex.
CSprite* mapHero(const hero& h, CSprite* man)
{
    if (!mapPictures())
        return man;
    if (unsigned(h.id)<HeroImages) {
        HeroPicture& named=s_heroes[h.id];
        if (!named.loaded)
            named.load("id."+numberText(h.id));
        if (named.sprite)
            return named.sprite;
    }
    const int sex=h.get_sex();
    if (unsigned(sex)>=Sexes || unsigned(h.hero_class)>=ClassImages)
        return man;
    HeroPicture& group=s_classes[sex][h.hero_class];
    if (!group.loaded)
        group.load("class."+numberText(h.hero_class)+"."+numberText(sex));
    return group.sprite ? group.sprite : man;
}

void releaseMapHeroes()
{
    int i;
    for (i=0; i<HeroImages; ++i)
        s_heroes[i].clear();
    for (i=0; i<ClassImages; ++i)
        for (int sex=0; sex<Sexes; ++sex)
            s_classes[sex][i].clear();
}

// GEM 0x1000B520 at 0x4C980D. ConvertObject handles towns with no fort
// and capitols separately, and leaves a castle with its usual picture.
const char* mapTown(const town& city, const char* castle)
{
    if (!mapPictures() || unsigned(city.townType)>=kNumTownTypes || city.HasBuilding(CASTLE_CASTLE_ID,false))
        return castle;
    const char* field=city.HasBuilding(CASTLE_CITADEL_ID,false) ? ".citadel" : ".fort";
    const char* name=findModText("gem_plugin.map_item_view.98."+numberText(city.townType)+field);
    CSprite* sprite=gemSprite(name,RType_advobj,192,192);
    if (!sprite)
        return castle;
    ResourceManager::Dispose(sprite);
    return name;
}

CSprite* combatPortrait(const hero& h)
{
    const std::string name = generalSprite(h.hero_class, h.get_sex() == eSexFemale);
    return name.empty() ? NULL : ResourceManager::GetSprite(name.c_str());
}

int automaticVortexMana(const town& city,const hero& h)
{
    return heroNumber(HeroNumberVortexMana,&h,h.GetMaxMana()*2,h.GetMaxMana(),city.id);
}

}
