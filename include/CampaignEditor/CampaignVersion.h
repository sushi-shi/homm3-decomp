// The target game determines the format of a campaign and its maps.
// The version dialog uses these values without the campaign reader.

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

#endif  /* HOMM3_CAMPAIGN_EDITOR_CAMPAIGNVERSION_H */
