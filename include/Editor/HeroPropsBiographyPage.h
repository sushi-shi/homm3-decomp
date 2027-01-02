// The biography page of the hero property sheets: a customize check over
// the biography edit, which shows the custom biography, or the hero's
// default one while uncustomized. Before Armageddon's Blade a map keeps no
// custom biography.
#ifndef HOMM3_EDITOR_HEROPROPSBIOGRAPHYPAGE_H
#define HOMM3_EDITOR_HEROPROPSBIOGRAPHYPAGE_H

#include "Platform/Utf8.h"

#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class THero;

class THeroPropsBiographyPage : public dialogs::Page {
public:
    THeroPropsBiographyPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion);
    virtual ~THeroPropsBiographyPage();

    bool wasModified() const { return _m_bModified; }
    // The biography shown while uncustomized (the hero's identity's).
    void setDefaultBiography(const utf8::Text& biography);

    enum { IDD = IDD_HERO_PROPS_BIOGRAPHY };
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOM_BIOGRAPHY_CHECK);
    dialogs::Edit& _m_biographyEdit = get<dialogs::Edit>(IDC_BIOGRAPHY_EDIT);

    void onInit() override;
    void onOK() override;

protected:
    void OnCustomizeCheck();

private:
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    utf8::Text _m_defaultBiography;
    utf8::Text _m_customBiography;
    bool _m_bCustomBiography;
};

#endif
