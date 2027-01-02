// A Seer's Hut or a Quest Guard: its quest, the deadline (-1 for none) and
// the three messages. A location without a quest keeps no deadline or
// messages.
#ifndef HOMM3_EDITOR_QUESTLOCATION_H
#define HOMM3_EDITOR_QUESTLOCATION_H

#include <memory>
#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "Editor/Array.h"
#include "Editor/GameObject.h"
#include "Editor/Quest.h"

class TQuestLocation : public virtual TGameObject {
public:
    enum { s_kNumMessages = 3 };

    TQuestLocation(const TObjectType& objType);
    TQuestLocation(const TObjectType& objType, TRawIStream* pIStream, i32 version);
    TQuestLocation(const TQuestLocation& other);

    virtual void importText(std::istream* pIStream, EGameVersion version);
    virtual void write(TRawOStream* pOStream, i32 version) const;
    virtual bool isCustomized() const;
    virtual bool hasText() const;
    virtual void exportText(std::ostream* pOStream, EGameVersion version) const;

    // Drops the deadline and the messages back to none.
    virtual void resetQuestTerms();

    const TQuest* getPQuest() const { return _m_pQuest.get(); }
    void setQuest(std::auto_ptr<TQuest> pQuest);
    // No quest, and no deadline or messages.
    void clearQuest();
    i32 getDeadline() const { return _m_deadline; }
    void setDeadline(i32 newDeadline);
    const utf8::Text& getMessage(u32 i) const;
    void setMessage(u32 i, const utf8::Text& newMessage);

protected:
    void read(TRawIStream* pIStream, i32 version);

private:
    std::auto_ptr<TQuest> _m_pQuest;
    i32 _m_deadline;
    TArray<utf8::Text, s_kNumMessages> _m_aMessage;
};

#endif
