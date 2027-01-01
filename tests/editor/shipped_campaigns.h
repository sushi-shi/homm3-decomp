// What the tests of the campaign editor share: the campaigns of an installed
// game, and the comparison of two campaign files.
#ifndef HOMM3_TESTS_SHIPPED_CAMPAIGNS_H
#define HOMM3_TESTS_SHIPPED_CAMPAIGNS_H

#include <string>
#include <utility>
#include <vector>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"

extern i32 g_checked;
extern i32 g_failed;

bool check(bool passed, const std::string& name, const std::string& what);

std::string readBytes(const std::string& path);
void writeBytes(const std::string& path, const std::string& data);

struct TShippedCampaign {
    std::string m_name;    // archive/member
    std::string m_data;
};

// Every *.h3c of the two archives in the folder.
std::vector<TShippedCampaign> readShippedCampaigns(const std::string& dataFolder);

// A shipped campaign that the editor does not open.
struct TRefusedCampaign {
    const char* m_name;
    i32 m_fileVersion;
};

// NULL for one that the editor opens.
const TRefusedCampaign* findRefused(const std::string& name);

// One gzip member of a file: its own bytes, and what they unpack to.
struct TMember {
    std::string m_packed;
    std::string m_plain;
};

u32 numberAt(const std::string& data, size_t at);

// Unpack a file member by member. False if the bytes are anything else.
bool splitMembers(const std::string& data, std::vector<TMember>& members);

// Compare two files member by member: as many, each with the same bytes when
// unpacked except for text imported as UTF-8. Embedded maps stay byte-for-byte identical.
bool checkSame(const std::string& name, const std::string& original, const std::string& saved);

typedef std::pair<TCampaign, i32> TLoadedCampaign;

TLoadedCampaign load(const std::string& data);
std::string save(const TCampaign& campaign, i32 version);
u32 countMaps(const TCampaign& campaign);

// The shipped campaigns that the editor opens. The files test checks that
// the others are the ones that findRefused names.
struct TOpenCampaign {
    std::string m_name;
    std::string m_data;
    TCampaign m_campaign;
    i32 m_version;
};

std::vector<TOpenCampaign> openShippedCampaigns(const std::string& dataFolder);

#endif
