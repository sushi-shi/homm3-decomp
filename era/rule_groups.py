"""Single source of game group names, entry points and profiles."""
import json
from pathlib import Path
import sys


GAME = {
    "rule_roster": ("roster", "battle_extender conflux_growth inferno_muster spectral_guard marksman_armor"),
    "rule_growth": ("economicRoster", "conflux_growth"),
    "rule_accounts": ("localAccounts", "project_credit"),
    "rule_fishing": ("fishing", "fishing_well"),
    "rule_book": ("book", "project_credit workforce diplomatic_prices"),
    "rule_emblem": ("incomeRelics", "weekly_dividend leadership"),
    "rule_gear": ("fieldRelics", "club_of_havoc vampire_cowl"),
    "rule_bank_tables": ("tables", "stewards"),
    "rule_camp": ("camp", "monster_resources"),
    "rule_camp_ai": ("campAi", "monster_resources"),
    "rule_recovery": ("renewal", "meditation mana_artifacts"),
    "rule_prices": ("bargains", "diplomatic_prices gate_tolls artificer"),
    "rule_leadership": ("partyGrowth", "leadership"),
    "rule_seer": ("seer", "officers"),
    "rule_tower": ("tower", "emerald_tower"),
    "rule_tower_ai": ("towerAi", "emerald_tower"),
    "rule_workers": ("workers", "workforce"),
    "rule_replay": ("replayCave", "adventure_cave"),
    "rule_rage": ("rage", "demonic_rage"),
    "rule_follow": ("follow", "cutthroats"),
    "rule_maneuver": ("maneuver", "maneuver"),
    "rule_momentum": ("momentum", "momentum"),
    "rule_officers": ("officers", "officers"),
    "rule_brood": ("brood", "brood"),
    "rule_artillery": ("artillery", "opening_artillery"),
    "rule_reactions": ("reactions", "stunning_boars dwarven_guard flesheaters"),
    "rule_flock": ("flock", "berserker_flies"),
    "rule_sorcery": ("sorcery", "critical_sorcery magic_resistance elemental_ward"),
    "rule_ghosts": ("ghosts", "spectral_guard"),
    "rule_placement": ("scatter", "adventure_cave artificer wogify"),
    "rule_workshop": ("workshop", "artificer"),
    "rule_caves": ("caves", "adventure_cave"),
    "rule_monoliths": ("monoliths", "gate_tolls"),
    "rule_gates": ("gates", "gate_tolls"),
    "rule_learning": ("stone", "veteran_students"),
    "rule_careers": ("careers", "careers armorer"),
    "rule_recruitment": ("recruitment", "scouts"),
    "rule_thresholds": ("thresholds", "damned_armor"),
    "rule_projects": ("projects", "project_credit"),
    "rule_lending": ("lending", "market_loans"),
    "rule_computer": ("computer", "project_credit"),
    "rule_earnings": ("earnings", "stewards scouts leadership surplus_trade self_education"),
    "rule_shrines": ("shrines", "mana_shrines"),
}

EXAMPLES = {
    "rule_short_map": ("shortLessons", "veteran_students short_lessons"),
    "rule_field_notes": ("notebook", "field_notes"),
}


def header():
    text = ""
    for name, groups in (("s_ruleGroups", GAME), ("s_exampleGroups", EXAMPLES)):
        text += "static const Headless::Group " + name + "[] = {\n"
        for group, (method, features) in groups.items():
            config = json.dumps("\n".join(features.split()) + "\n")
            text += f'    {{ "{group}", RuleTests::{method}, {config} }},\n'
        text += "};\n"
    return text


if __name__ == "__main__":
    path = Path(sys.argv[1])
    contents = header().encode()
    if not path.is_file() or path.read_bytes() != contents:
        path.write_bytes(contents)
