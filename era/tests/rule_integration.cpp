// Console entry point linked against the same objects as H3ERA.EXE.
#include "platform.h"
#include "advmgr.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "gzfile.h"
#include "netgame.h"
#include "remote.h"
#include "town.h"
#include "mapcell.h"
#include "text.h"
#include "findpath.h"
#include "philai.h"
#include "prefs.h"
#include "misc.h"
#include "objnames.h"
#include "creature_bank.h"
#include "events.h"
#include "initialize.h"
#include "exec.h"
#include "mousemgr.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "army.h"
#include "message.h"
#include "inputmgr.h"
#include "textresource.h"
#include "textntry.h"
#include "window.h"
#include "winmgr.h"
#include "adventuremapwindow.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "herotraits.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "monframeinfo.h"
#include "soundmgr.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "era.h"
#include "era_market.h"
#include "era_before_battle.h"
#include "era_calendar.h"
#include "era_career.h"
#include "era_choice.h"
#include "era_conversion.h"
#include "era_creatures.h"
#include "era_generation.h"
#include "era_profile.h"
#include "era_rematch.h"
#include "era_rounds.h"
#include "era_sites.h"
#include "era_strikes.h"
#include "era_visits.h"
#include "bridge.h"
#include "state.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

bool InitializeCreatureAnimationTraitsTable();

#include "integration_setup.h"
#include "profile_probe.h"
#include "rule_game.h"

static int runGroups(const char* name, bool child)
{
    // Use identical table indices for the parent and child shared counts.
    // Examples need their own pack and are requested by name.
    const Headless::Group* groups = s_ruleGroups;
    int count = sizeof(s_ruleGroups) / sizeof(*s_ruleGroups);
    const int examples = sizeof(s_exampleGroups) / sizeof(*s_exampleGroups);
    for (int j = 0; name && j < examples; ++j) {
        if (!strcmp(name, s_exampleGroups[j].name)) {
            groups = s_exampleGroups;
            count = examples;
            break;
        }
    }
    if (!rulePack()) {
        fprintf(stderr, "Expected an ERA-LUAU-2 era.pack beside EraIntegration.exe\n");
        return 2;
    }
    if (!child)
        return Headless::runAll(groups, count, name);
    int i = 0;
    while (i < count && strcmp(name, groups[i].name))
        ++i;
    if (i == count) {
        fprintf(stderr, "No group %s\n", name);
        return 2;
    }
    Headless::s_group = i;
    const Headless::Group& group = groups[i];
    Headless::install();
    Headless::startWatch();
    testProfile(group.modules, group.run, group.run == RuleTests::scatter || group.run == RuleTests::campAi);
    printf("%d/%d checks of %s passed\n", checks - failures, checks, name);
    return failures ? 1 : 0;
}

int __cdecl main(int argc, char** argv)
{
    setbuf(stdout, NULL);
    bool media = argc == 3 && !strcmp(argv[2], "--check-media");
    if (argc > 1 && !strcmp(argv[1], "--check-profile") && (argc == 2 || media))
        return inspectProfile(media);
    if (argc == 3 && !strcmp(argv[1], "--check-save") && argv[2][0]
        && !strpbrk(argv[2], "\\/:") && strcmp(argv[2], ".") && strcmp(argv[2], ".."))
        return inspectProfile(true, argv[2]);
    // The last argument names the memory where the driver reads the counts.
    if (argc >= 3 && !strcmp(argv[1], "--group") &&
        (argc == 3 || (argc == 4 && Headless::openCounts(argv[3])))) {
        SetUnhandledExceptionFilter(Headless::onCrash);
        return runGroups(argv[2], true);
    }
    if (argc == 1 || (argc == 2 && argv[1][0] != '-'))
        return runGroups(argc == 2 ? argv[1] : NULL, false);
    fprintf(stderr, "Usage: EraIntegration.exe [GROUP | --group GROUP | --check-profile [--check-media]"
                    " | --check-save SLOT]\n");
    return 2;
}
