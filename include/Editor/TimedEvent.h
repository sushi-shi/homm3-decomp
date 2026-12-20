// A timed map event: its name and message, the resources it grants, the
// players it applies to, whether humans and computers receive it, its
// first day and its repeat interval.
#ifndef HOMM3_EDITOR_TIMEDEVENT_H
#define HOMM3_EDITOR_TIMEDEVENT_H

#include <exception>
#include <iosfwd>
#include <string>

#include "gameversion.h"
#include "mapformat.h"

#include "Editor/Player.h"
#include "Editor/ResourceQuantities.h"

class TRawIStream;
class TRawOStream;

// The calendar.
const unsigned int kNumDaysPerWeek = 7;
const unsigned int kNumWeeksPerMonth = 4;
const unsigned int kNumDaysPerMonth = kNumDaysPerWeek * kNumWeeksPerMonth;
const unsigned int kNumMonthsPerYear = 12;
const unsigned int kNumDaysPerYear = kNumDaysPerMonth * kNumMonthsPerYear;

class TTimedEvent {
public:
    // importText's failure (the map's importText catches it).
    class TImportTextFailure : public std::exception {
    };

    TTimedEvent();

    // The map file's record.
    void read(TRawIStream* pIStream, int version);
    void write(TRawOStream* pOStream, int version) const;
    // The map text's event entry.
    void importText(std::istream* pIStream, EGameVersion version);
    void exportText(std::ostream* pOStream, EGameVersion version) const;

    enum { s_kMaxMessageLen = kMaxRoEMapMessageLength };

    void setName(const std::string& newName) { _m_name = newName; }
    void setMessage(const std::string& newMessage) { _m_message = newMessage; }
    void setResourceQuantities(const TResourceQuantities& newQuantities)
    {
        _m_resourceQuantities = newQuantities;
    }
    void setBApplyToPlayer(TPlayer player, bool bApply);
    void setBApplyToHuman(bool bApply) { _m_bApplyToHuman = bApply; }
    void setBApplyToComputer(bool bApply) { _m_bApplyToComputer = bApply; }
    void setFirstOccurence(unsigned int newDay);
    void setSubsequentInterval(unsigned int newInterval);

    const std::string& getName() const { return _m_name; }
    const std::string& getMessage() const { return _m_message; }
    const TResourceQuantities& getResourceQuantities() const { return _m_resourceQuantities; }
    bool getBApplyToPlayer(TPlayer player) const;
    bool getBApplyToHuman() const { return _m_bApplyToHuman; }
    bool getBApplyToComputer() const { return _m_bApplyToComputer; }
    unsigned int getFirstOccurence() const { return _m_firstOccurence; }
    unsigned int getSubsequentInterval() const { return _m_subsequentInterval; }

    friend bool operator==(const TTimedEvent& lhs, const TTimedEvent& rhs);

private:
    std::string _m_name;
    std::string _m_message;
    TResourceQuantities _m_resourceQuantities;
    TPlayerMask _m_bApplyToPlayer;
    bool _m_bApplyToHuman;
    bool _m_bApplyToComputer;
    unsigned int _m_firstOccurence;
    unsigned int _m_subsequentInterval;
};

#endif
