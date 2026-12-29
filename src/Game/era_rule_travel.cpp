#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "armygrp.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_rule_orders.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "mapcell.h"
#include "era_rule_travel.h"
#include "era_rule_world.h"

namespace Era {
namespace Rules {

static bool inBounds(const type_point& point)
{
    return unsigned(point.x) < MAP_WIDTH && unsigned(point.y) < MAP_HEIGHT &&
        unsigned(point.z) < gpGame->GetNumMapLevels();
}

static bool at(const Trigger& t, const NewmapCell& cell)
{
    return t.object == cell.type && (t.subtype < 0 || t.subtype == cell.objectIndex);
}

static bool priced(const NewmapCell& from)
{
    const Api* api = active();
    if (api)
        for (unsigned i = 0; i < api->triggerCount; ++i) {
            const Trigger& t = api->triggers[i];
            if (t.source == Journey && at(t, from))
                return true;
        }
    return false;
}

static bool fare(const hero& h, const NewmapCell& from, const type_point& origin,
                 Wallet& wallet, std::vector<Call>& calls, int* total)
{
    Facts view = {0};
    if (!inBounds(origin) || gpGame->get_cell(origin) != &from || !from.is_trigger ||
        !snapshotHero(h, view) || !snapshotDay(h.playerOwner, wallet, view.day))
        return false;
    const Api* api = active();
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Journey || !at(t, from) || !eligible(t, view))
            continue;
        Call c = invoice(i, h, tile(origin), view);
        c.view.day.quantity = 1;
        for (int j = 0; j < Resources; ++j) {
            if (c.view.day.price[j] > INT_MAX - total[j])
                return false;
            total[j] += c.view.day.price[j];
        }
        calls.push_back(c);
    }
    return true;
}

// The search sees just this traveler's costs. Searching on behalf of
// an opponent cannot use their private balance or reveal an unknown exit.
bool canCross(const hero& h, const NewmapCell& from, const type_point& origin, bool explain)
{
    if (!priced(from) || h.playerOwner != giCurPlayer)
        return true;
    Wallet wallet;
    int bill[Resources] = {0};
    std::vector<Call> calls;
    WorldOrder order(h.playerOwner, h.id);
    bool affordable = fare(h, from, origin, wallet, calls, bill) &&
        (calls.empty() || order.prepare(calls, wallet, bill));
    if (!affordable && explain)
        NormalDialog("You cannot pay for this passage.", NORMAL_DIALOG_DEFAULT);
    return affordable;
}

struct Endpoint {
    type_point point;
    int kind, variant, instance;
    unsigned link;

    Endpoint(const type_point& where, const NewmapCell& cell)
        : point(where), kind(cell.type), variant(cell.objectIndex), instance(cell.object_type_index),
          link(cell.extraInfo) {}

    bool live() const
    {
        if (!inBounds(point))
            return false;
        const NewmapCell& cell = *gpGame->get_cell(point);
        return cell.is_trigger && cell.type == kind && cell.objectIndex == variant &&
               int(cell.object_type_index) == instance && cell.extraInfo == link;
    }
};

static bool connected(const hero& h, int player, const type_point& start, const Endpoint& a, const Endpoint& b)
{
    if (h.playerOwner != player || player != giCurPlayer || h.get_location() != start ||
        start.z != a.point.z || abs(start.x - a.point.x) > 1 || abs(start.y - a.point.y) > 1 ||
        a.kind != b.kind || a.point == b.point || !a.live() || !b.live())
        return false;
    if (a.kind == UNDERGROUND_GATE)
        return gpGame->get_underground_gate_exit(gpGame->get_cell(a.point)) == b.point &&
               gpGame->get_underground_gate_exit(gpGame->get_cell(b.point)) == a.point;
    if (a.kind != LITH_TWOWAY || a.variant != b.variant || unsigned(a.variant) >= MONOLITH_POOL_COUNT)
        return false;
    const std::vector<type_point>& list = gpGame->get_liths(a.variant);
    return a.link < list.size() && b.link < list.size() && list[a.link] == a.point && list[b.link] == b.point;
}

bool crossing(const hero& h, const NewmapCell& from, const type_point& origin,
              const type_point& destination, bool human)
{
    if (!priced(from))
        return true;
    if (!inBounds(destination) || unsigned(h.id) >= kNumHeroes || gpGame->GetHero(h.id) != &h)
        return false;
    const THeroID id = h.id;
    const int player = h.playerOwner;
    const type_point start = h.get_location();
    const Endpoint a(origin, from), b(destination, *gpGame->get_cell(destination));
    if (!connected(h, player, start, a, b))
        return false;
    Wallet wallet;
    int bill[Resources] = {0};
    std::vector<Call> calls;
    if (!fare(h, from, origin, wallet, calls, bill))
        return false;
    if (calls.empty())
        return true;
    WorldOrder order(player, id);
    if (!order.prepare(calls, wallet, bill)) {
        if (human)
            NormalDialog("You cannot pay for this passage.", NORMAL_DIALOG_DEFAULT);
        return false;
    }
    if (human) {
        if (!localTurn(player))
            return false;
        const Decision& offer = order.decision();
        std::string question = "{Crossing}";
        for (unsigned i = 0; i < offer.count(); ++i) {
            const Branch& branch = offer.branch(i);
            ResourceDelta net;
            if (!payment(wallet, branch, bill, net))
                return false;
            question += "\n";
            if (offer.count() > 1) {
                char odds[32];
                sprintf(odds, "%.2f%%  ", branch.probability * 100);
                question += odds;
            }
            question += amountList(net.change, true);
            for (unsigned j = 0; j < branch.count; ++j) {
                const Effect& e = branch.effects[j];
                if (e.op == Pool) {
                    char change[48];
                    sprintf(change, "  %+d %s", e.amount, e.id == Mana ? "mana" : "movement");
                    question += change;
                }
            }
        }
        if (!confirm(question + "\n\nContinue?"))
            return false;
    }
    if (!order.current())
        return false;
    const hero& current = *gpGame->GetHero(id);
    int refreshed[Resources] = {0};
    std::vector<Call> now;
    return connected(current, player, start, a, b) &&
        (!human || localTurn(player)) &&
        fare(current, *gpGame->get_cell(a.point), a.point, wallet, now, refreshed) &&
        order.accept(now, wallet, refreshed);
}

}
}
