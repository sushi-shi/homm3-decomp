// The hero class picker: lists the classes a mask allows, the random class
// last.
#ifndef HOMM3_EDITOR_SELECTHEROCLASSDLG_H
#define HOMM3_EDITOR_SELECTHEROCLASSDLG_H

#include <bitset>

#include "gameversion.h"
#include "heroclass.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

// The hero classes, and the random class after them.
typedef std::bitset<kNumHeroClasses + 1> THeroClassMask;

class TSelectHeroClassDlg : public dialogs::Dialog {
public:
    TSelectHeroClassDlg(const THeroClassMask& mask, EGameVersion mapVersion);

    THeroClass getHeroClass() const { return _m_heroClass; }

    enum { IDD = IDD_SELECT_HERO_CLASS };
    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    dialogs::List& _m_heroClassListBox = get<dialogs::List>(IDC_HERO_CLASS_LIST);

protected:
    void onInit() override;
    void onOK() override;
    void OnSelChangeHeroClassList();
    void OnDblClkHeroClassList();

private:
    THeroClassMask _m_mask;
    EGameVersion _m_mapVersion;
    THeroClass _m_heroClass;
};

#endif
