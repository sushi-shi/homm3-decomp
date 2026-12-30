#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "artifact.h"
#include "kb.h"
#include "era.h"
#include "era_none.h"
#include "era_actor.h"
#include "era_hero_view.h"
#include "era_rule_host.h"
#include "era_services.h"
#include "era_world_api.h"
#include "bridge.h"

#include <string.h>

namespace Era {

static bool localTurn(int player)
{
    return gpGame && player == giCurPlayer && gpGame->IsLocalHuman(player) &&
           player == gpGame->GetLocalPlayerGamePos();
}

// The moment at which a question was asked. A dialog can outlive it.
class Seat {
    const MemoryActor m_actor;
    const unsigned m_session;
    const int m_player, m_day;
    Seat(const Seat&);
    void operator=(const Seat&);
public:
    Seat(const MemoryActor& actor, int player)
        : m_actor(actor), m_session(Rules::generation()), m_player(player), m_day(gpGame->get_current_turn()) {}
    bool holds() const
    {
        return m_session == Rules::generation() && m_actor.current() && localTurn(m_player) &&
               m_day == gpGame->get_current_turn();
    }
};

// The most that choose() has room for.
enum { MostAnswers = 11 };

int pickRow(const char* question, const std::vector<std::string>& rows)
{
    const int player = giCurPlayer;
    if (rows.empty() || !localTurn(player))
        return NoRow;
    const Seat seat(MemoryActor::forPlayer(player), player);
    int base = 0;
    for (;;) {
        const char* labels[MostAnswers];
        const int left = int(rows.size()) - base;
        const int page = left <= MostAnswers ? left : MostAnswers - 1;
        int n = 0;
        while (n < page) {
            labels[n] = rows[base + n].c_str();
            ++n;
        }
        if (left > page)
            labels[n++] = "More...";
        const int selected = choose(question, labels, n);
        // A page may contain a private balance. Do not show the next
        // page or a confirmation once another player has the screen.
        if (selected < 0 || selected >= n || !seat.holds())
            return NoRow;
        if (selected < page)
            return base + selected;
        base += page;
    }
}

bool servicesOffered(const hero* who)
{
    return who && handles(onHeroServices) && unsigned(who->id) < kNumHeroes &&
           unsigned(who->playerOwner) < kNumPlayers && who->playerOwner == giCurPlayer &&
           gpGame->GetHero(who->id) == who && !gpGame->playerDead[who->playerOwner] && localTurn(giCurPlayer);
}

// The rule that made the offer goes on by itself.
static void serve(const hero& who, const Listener& author)
{
    Listener rule;
    for (bool more = firstListener(onServiceChosen, rule); more; more = nextListener(rule))
        if (!strcmp(rule.module, author.module)) {
            ServiceChosen e = { who.id };
            ServiceChosenResult r;
            emitOne(rule, e, r);
            World::settle();
            return;
        }
    rejectRequest(author, "an offer needs a handler for ServiceChosen");
}

bool offerServices(hero& who)
{
    if (!servicesOffered(&who))
        return false;
    const THeroID id = who.id;
    const Seat seat(MemoryActor::forHero(id, who.playerOwner), who.playerOwner);
    const std::string heading = std::string("{Training}  ") + who.name;
    std::vector<Listener> authors;
    std::vector<std::string> titles;
    Listener author;
    for (bool more = firstListener(onHeroServices, author); more; more = nextListener(author)) {
        HeroServices e = { id };
        HeroServicesResult r = {{0}};
        if (!emitOne(author, e, r) || !r.title[0])
            continue;
        authors.push_back(author);
        titles.push_back(r.title);
    }
    if (titles.empty()) {
        NormalDialog((heading + "\n\nNo new training is available.").c_str(), NORMAL_DIALOG_DEFAULT);
        return true;
    }
    const int chosen = titles.size() == 1 ? 0 : pickRow(heading.c_str(), titles);
    if (chosen >= 0 && seat.holds() && activeListener(authors[chosen]) && servicesOffered(gpGame->GetHero(id)))
        serve(*gpGame->GetHero(id), authors[chosen]);
    return true;
}

}
