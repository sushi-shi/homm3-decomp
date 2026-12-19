// The artifacts page of the hero prototype sheet: the artifacts dialog
// over the page's frame, filled with the edited prototype's artifacts.
//
// Evidence: GOG only. The original and edited prototypes are at 0x8c, then
// the map's version, the modified flag and the dialog (0xa4 bytes).
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSARTIFACTSPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSARTIFACTSPAGE_H

#include <memory>

#include "gameversion.h"
#include "Editor/resource.h"

class TArtifactsDlg;
class THeroPrototype;

class THeroPrototypePropsArtifactsPage : public CPropertyPage {
public:
    THeroPrototypePropsArtifactsPage(const THeroPrototype& oldPrototype, THeroPrototype* pNewPrototype,
                                     EGameVersion mapVersion);
    virtual ~THeroPrototypePropsArtifactsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_ARTIFACTS };

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    const THeroPrototype& _m_oldPrototype;
    THeroPrototype* _m_pNewPrototype;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::auto_ptr<TArtifactsDlg> _m_pArtifactsDlg;
};

#endif  /* HOMM3_EDITOR_HEROPROTOTYPEPROPSARTIFACTSPAGE_H */
