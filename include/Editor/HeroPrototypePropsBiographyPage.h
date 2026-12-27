// The biography page of the hero prototype sheet: an edit of the edited
// prototype's biography, its lines ended by CR LF.
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSBIOGRAPHYPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSBIOGRAPHYPAGE_H

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class THeroPrototype;

class THeroPrototypePropsBiographyPage : public dialogs::Page {
public:
    explicit THeroPrototypePropsBiographyPage(THeroPrototype* pNewPrototype);
    virtual ~THeroPrototypePropsBiographyPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_BIOGRAPHY };
    dialogs::Edit& _m_biographyEdit = get<dialogs::Edit>(IDC_BIOGRAPHY_EDIT);

    void onInit() override;
    void onOK() override;

private:
    THeroPrototype* _m_pNewPrototype;
    bool _m_bModified;
};

#endif
