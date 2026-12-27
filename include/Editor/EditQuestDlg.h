// The quest editor a quest location's properties dialog opens: one radio
// per quest kind, none first, and the kind's page over the dialog's frame.
// The pages are TQuestTypeDlg's, panels of their own; each tells the dialog
// when its quest becomes valid or invalid, and OK follows the shown page. The
// dialog visits the quest it opens with to fill and show that kind's page.
#ifndef HOMM3_EDITOR_EDITQUESTDLG_H
#define HOMM3_EDITOR_EDITQUESTDLG_H

#include <memory>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/Quest.h"
#include "Editor/resource.h"

class TGameMap;

// A page of the quest editor: it builds the quest of its kind and reports
// to its client when the quest it would build becomes valid or invalid.
class TQuestTypeDlg : public dialogs::Dialog {
public:
    class TClient {
    public:
        virtual void onValidityChanged(TQuestTypeDlg* pDlg, bool bValid) = 0;
    };

    TQuestTypeDlg(i32 id, TClient* pClient, bool bValid) : Dialog(id), _m_pClient(pClient), _m_bValid(bValid) {}
    TQuestTypeDlg(const dialogs::DialogTemplate& shape, TClient* pClient, bool bValid)
        : Dialog(shape), _m_pClient(pClient), _m_bValid(bValid)
    {
    }

    // Whether the map has quests of this kind.
    virtual bool isAvailable() const { return true; }
    virtual std::auto_ptr<TQuest> getQuest() const = 0;

    bool isValid() const { return _m_bValid; }

protected:
    void _setValid(bool bValid);

private:
    TClient* _m_pClient;
    bool _m_bValid;
};

class TEditQuestDlg : public dialogs::Dialog, private TQuest::TVisitor, private TQuestTypeDlg::TClient {
public:
    enum { s_kNumQuestTypes = kNumQuestTypes };

    TEditQuestDlg(const TQuest* pQuest, const TGameMap* pMap);
    ~TEditQuestDlg() override;

    // The quest OK left, none for the first radio; the dialog lets go of it.
    std::auto_ptr<TQuest> getQuest();

    enum { IDD = IDD_EDIT_QUEST };

protected:
    void onInit() override;
    void onOK() override;
    void OnQuestTypeRadio();

private:
    struct _TPages;

    void visit(const TQuestAchieveExperienceLevel& quest) override;
    void visit(const TQuestAchievePrimarySkillLevel& quest) override;
    void visit(const TQuestDefeatHero& quest) override;
    void visit(const TQuestDefeatMonster& quest) override;
    void visit(const TQuestBringArtifacts& quest) override;
    void visit(const TQuestBringCreatures& quest) override;
    void visit(const TQuestBringResources& quest) override;
    void visit(const TQuestBeASpecificHero& quest) override;
    void visit(const TQuestBelongToASpecificPlayer& quest) override;
    void onValidityChanged(TQuestTypeDlg* pDlg, bool bValid) override;

    void _showPage(i32 questType);

    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    i32 _m_questType;
    std::auto_ptr<TQuest> _m_pQuest;
    std::unique_ptr<_TPages> _m_pPages;
    // Until onInit has shown the quest: the pages' validity then leaves OK
    // alone.
    bool _m_bInactive;
};

#endif
