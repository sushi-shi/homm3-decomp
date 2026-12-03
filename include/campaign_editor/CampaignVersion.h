// CampaignVersion.h - the game a campaign is made for, and how many campaign
// maps each game has.
//
// A header of its own because NewCampaignDlg.cpp needs these and nothing else
// of the campaign model: retail's NewCampaignDlg object runs no
// std::ctype<wchar_t>::id guard (its last function ends at h3ccmped 0x42988e
// and Player.cpp's first starts at 0x429890), so its source read no header
// that reaches <istream>, and Campaign.h needs <string> and <bitset>. The
// original header's name is not known.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNVERSION_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNVERSION_H

// The game a campaign is made for: its maps' format version and the campaign
// maps it may use (the first 14 are Armageddon's Blade's, the rest The Shadow
// of Death's).
enum TCampaignVersion {
    eCampaignVersionRestorationOfErathia,
    eCampaignVersionArmageddonsBlade,
    eCampaignVersionShadowOfDeath
};

// The new campaign and campaign properties dialogs' version radios start at
// Armageddon's Blade: a radio's index plus this is its version.
enum { kFirstRadioCampaignVersion = eCampaignVersionArmageddonsBlade };

enum {
    kNumArmageddonsBladeCampaigns = 14,
    kNumShadowOfDeathCampaigns = 21
};

#endif  /* HOMM3_CAMPAIGN_EDITOR_CAMPAIGNVERSION_H */
