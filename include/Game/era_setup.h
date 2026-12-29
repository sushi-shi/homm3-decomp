#ifndef HOMM3_ERA_SETUP_H
#define HOMM3_ERA_SETUP_H

#include <vector>
#include "bridge.h"

class generator;
class NewmapCell;
struct type_point;

namespace Era {

// Resolve filters once per pass in MapSite priority order. A rule can
// request several kinds without grouping the map by object or by script.
class SiteScan {
    struct Rule {
        Listener who;
        MapScanResult request;
        int comparison;
        bool wants(int kind) const;
    };
    const SiteStageNames m_stage;
    Challenge m_options;
    std::vector<Rule> m_rules;
    SiteScan(const SiteScan&);
    SiteScan& operator=(const SiteScan&);
    void residents(generator& home, MapSite& site) const;
public:
    explicit SiteScan(SiteStageNames stage);
    // After object conversion, offer randomly sampled land to each rule.
    void scatter() const;
    bool empty() const { return m_rules.empty(); }
    bool selected(int kind) const;
    // The chosen rule supplies its own draw limits and exclusions.
    const MapScanResult* choose(MapSite& site, MapSiteResult& result) const;
    void visit(NewmapCell& cell, const type_point& point) const;
    void residents(generator& home) const;
};

// One additional attempt for the same module during a player turn.
bool scatterSite(const Listener& owner);

}
#endif
