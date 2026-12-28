// The properties dialogs of the Armageddon's Blade random dwellings. Each
// lays the owner, level and alignment panels over its frames and
// edits a copy: of the map for the dwellings with a random alignment (the
// alignment may link the dwelling to a random town), of the object for the
// randomly leveled one. run() assigns the copy back when OK changed
// something.
#ifndef HOMM3_EDITOR_RANDOMGENERATORPROPSDLG_H
#define HOMM3_EDITOR_RANDOMGENERATORPROPSDLG_H

#include <memory>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TRandomGenerator;
class TRandomlyAlignedGenerator;
class TRandomlyLeveledGenerator;

class TRandomGeneratorPropsDlg : public dialogs::Dialog {
public:
    TRandomGeneratorPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID);
    ~TRandomGeneratorPropsDlg() override;

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOM_GENERATOR_PROPS };

protected:
    void onInit() override;
    void onOK() override;

private:
    struct _TDialogs;

    TGameMap* _m_pMap;
    TGameMap _m_newMap;
    const TRandomGenerator* _m_pOldGenerator;
    bool _m_bModified;
    std::unique_ptr<_TDialogs> _m_pDialogs;
};

class TRandomlyAlignedGeneratorPropsDlg : public dialogs::Dialog {
public:
    TRandomlyAlignedGeneratorPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID);
    ~TRandomlyAlignedGeneratorPropsDlg() override;

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOMLY_ALIGNED_GENERATOR_PROPS };

protected:
    void onInit() override;
    void onOK() override;

private:
    struct _TDialogs;

    TGameMap* _m_pMap;
    TGameMap _m_newMap;
    const TRandomlyAlignedGenerator* _m_pOldGenerator;
    bool _m_bModified;
    std::unique_ptr<_TDialogs> _m_pDialogs;
};

class TRandomlyLeveledGeneratorPropsDlg : public dialogs::Dialog {
public:
    explicit TRandomlyLeveledGeneratorPropsDlg(TRandomlyLeveledGenerator* pGenerator);
    ~TRandomlyLeveledGeneratorPropsDlg() override;

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_RANDOMLY_LEVELED_GENERATOR_PROPS };

protected:
    void onInit() override;
    void onOK() override;

private:
    struct _TDialogs;

    TRandomlyLeveledGenerator* _m_pGenerator;
    std::unique_ptr<TRandomlyLeveledGenerator> _m_pNewGenerator;
    bool _m_bModified;
    std::unique_ptr<_TDialogs> _m_pDialogs;
};

#endif
