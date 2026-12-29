//! Player-facing names and instructions for scripts shipped with this branch.

pub(super) fn details(id: &str) -> Option<(&'static str, &'static str)> {
    Some(match id {
        "ac_ballista_blind" => (
            "Ballista and Blind",
            "A hero’s Ballista can hit blinded creatures without waking them. Other attacks can still break Blind.",
        ),
        "ac_necromancy_limit" => (
            "Skeleton raising limit",
            "Cap an attacker’s net Skeleton gains at 10% of the starting count for 800–14,999 Skeletons or 5% above 15,000. Exactly 15,000 is uncapped.",
        ),
        "ac_santa_guards" => (
            "Santa’s guards",
            "Neutral guards under 75 health beside Santa Gremlins get 2 health. Shooters get one shot. Ice Bolt deals 5 damage per Gremlin.",
        ),
        "ac_switching_actions" => (
            "Creature action keys",
            "In combat, press 1 for melee, 2 for a ranged attack or 3 for spellcasting. The creature must have that ability. Astral Spirits keep their normal controls.",
        ),
        "advanced_classes" => (
            "Advanced Classes",
            "The core class rules apply with every option off. On the hero screen, press W for class points, A for skill groups or E for the bonus table. With Spell Trainer enabled, R opens the spell list.",
        ),
        "ai_artifacts" => (
            "AI artifact management",
            "Let computer heroes share artifacts, assemble combinations and choose equipment for travel or battle.",
        ),
        "ai_behavior" => (
            "AI tactics and recovery",
            "Set how much of the usual casualty recovery applies after computer-only battles. The AI also trades resources, avoids teleporter loops, changes skills, raises demons and uses Necromancy.",
        ),
        "ai_handicaps" => (
            "AI mana recovery",
            "Choose when computer heroes regain their spell points. By default, they refill after battles against neutral armies.",
        ),
        "ai_hiring" => (
            "AI tavern hiring",
            "From day two, the AI can recruit a hero for free each day. At the limit, it can replace its weakest hero with a stronger candidate. Zero disables extra hiring.",
        ),
        "ai_troops" => (
            "AI troop transfers",
            "Send spare troops to the AI’s best heroes. In matching mode, only donated troops upgrade to match the receiving stack. Other modes upgrade either side. Visible transfers can happen in sight of a human player.",
        ),
        "chronicles" => (
            "Chronicles portraits",
            "Display Tarnum’s portraits in Heroes Chronicles. The pictures come from WoG’s campaigns_data.pac or matching PCX files in Data.",
        ),
        "difficulty_ai" => (
            "Difficulty Mod AI",
            "Set computer players’ strength and choose when bonuses start. Starting armies, town recruits and starting stat bonuses use the separate Difficulty Mod neutrals settings.",
        ),
        "difficulty_guards" => (
            "Difficulty Mod guards",
            "Set neutral growth, battle effects and hero experience rewards. Extra troops in creature banks use the starting strength from Difficulty Mod neutrals.",
        ),
        "difficulty_henchmen" => (
            "Henchman settings",
            "Shift-click the player crest to adjust experience gains, banners and revival for this scenario.",
        ),
        "difficulty_neutrals" => (
            "Difficulty Mod neutrals",
            "Replace WoG neutral rules. Set how quickly neutral armies grow in number and strength. Guarded towns and banks still receive reinforcements at every level.",
        ),
        "easy_cheats" => (
            "Easy cheats",
            "Open chat in single player and enter help for the command list. The game records cheat use.",
        ),
        "enhanced_henchmen" => (
            "Enhanced henchmen",
            "Use an alternate experience curve and return a surviving companion to the army on replacement. Replaces the base Henchmen rules.",
        ),
        "es_achievements" => (
            "Hero achievements",
            "Earn bonuses across 15 achievements. Right-click a hero portrait on the hero or exchange screen to check progress.",
        ),
        "es_additional_upgrades" => (
            "More Hill Fort upgrades",
            "Upgrade more creatures at Hill Forts. For example, turn Marksmen into Sharpshooters. The WoG archive adds further choices.",
        ),
        "es_advanced_stones" => (
            "Advanced Learning Stones",
            "Gain 100 extra experience for each hero level above the first when visiting a Learning Stone.",
        ),
        "es_armor_of_the_damned" => (
            "Armor of the Damned",
            "Give the wearer one extra point in every primary skill for every five hero levels.",
        ),
        "es_artifact_helper" => (
            "Artifact helper",
            "Right-click an artifact to see its description.",
        ),
        "es_artifact_market" => (
            "Restock artifact markets",
            "Refill empty Artifact Merchant and Black Market slots on Mondays with treasure or minor artifacts.",
        ),
        "es_backpack" => (
            "Active backpack items",
            "Let travel equipment improve movement and resource artifacts provide income while carried in the backpack.",
        ),
        "es_balanced_army" => (
            "Balanced starting armies",
            "On generated maps, spend a common budget on starting troops and war machines suited to each hero’s specialty.",
        ),
        "es_bargaining" => (
            "Bargaining",
            "Use Diplomacy and diplomatic artifacts to reduce gold costs at recruitment and upgrade sites. Each rank or item saves 10%.",
        ),
        "es_battle_dwarves" => (
            "Battle Dwarf reinforcements",
            "Surviving Battle Dwarves gain two Defense when attacked for the first time.",
        ),
        "es_battle_experience" => (
            "Stack experience",
            "Let troops earn ranks, in battle or after it with their hero. Right-click the picture in a creature’s window for its ranks. Drop a Warlord’s Banner on an army slot to equip it.",
        ),
        "es_bounty_hunting" => (
            "Bounty hunting",
            "From day eight, track down renegades and defeat them before they take a town. Take a reward or recruit the outlaw if you have space.",
        ),
        "es_buckler" => (
            "Buckler of Beelzebub",
            "Assemble four Inferno artifacts to learn Dimension Door, raise every primary skill by two and prevent enemy retaliation.",
        ),
        "es_city_limits" => (
            "Town population limits",
            "Cap unbought recruits at three weeks of growth, including building bonuses. With Peons enabled, AI towns can earn income from the excess.",
        ),
        "es_conflux_balance" => (
            "Conflux balance",
            "Reduce Pixie, Air and Water Elemental growth, increase Earth Elemental growth and remove morale from Firebirds and Phoenixes.",
        ),
        "es_cover_of_darkness" => (
            "Cover of Darkness",
            "Hide from enemy heroes through the next day or until combat. Each site works once a week. Attackers lose morale at a protected town.",
        ),
        "es_creature_specialists" => (
            "Creature specialists",
            "Give specialized creatures one extra Speed and increase Attack and Defense on alternate hero levels.",
        ),
        "es_critical_sorcery" => (
            "Critical spell damage",
            "Each Sorcery rank gives a 10% chance to deal 50% extra spell damage. Conjuring artifacts and specialists raise the chance.",
        ),
        "es_custom_primary" => (
            "Choose primary skills",
            "Save points at level-up and Shift-click a primary skill to spend them. Scholar earns extra points. Third Class assigns points automatically.",
        ),
        "es_cutthroats" => (
            "Cutthroats",
            "Rename Rogues to Cutthroats. They ignore morale and take another turn when they destroy an enemy stack.",
        ),
        "es_death_stare" => (
            "Ranged Death Stare",
            "Press Esc on a Mighty Gorgon’s turn to aim Death Stare at a living enemy in range. Hover to preview kills.",
        ),
        "es_demonic_rage" => (
            "Demonic rage",
            "A Horned Demon’s melee attack converts one point of Defense into three points of Attack while Defense remains.",
        ),
        "es_devils_sacrifice" => (
            "Devil’s sacrifice",
            "Wounded Arch Devils and Hell Barons can sacrifice living allies to restore their own stack.",
        ),
        "es_disable_necromancy" => (
            "Toggle Necromancy",
            "Ctrl-click Necromancy on the hero or exchange screen to switch it on or off for that hero.",
        ),
        "es_divest_dwellings" => (
            "Release dwellings",
            "Give up a dwelling you own and turn its unused recruits into guards. Choose whether level eight dwellings qualify.",
        ),
        "es_dragon_towns" => (
            "Dragon towns",
            "Rebuild a cleared Dragon Utopia as a town with a Castle and level three Mage Guild. Construction costs 30,000 gold plus resources.",
        ),
        "es_economy" => (
            "Economy",
            "Each rank of Estates now raises daily town income by 5%. An Estates specialist adds another 5%.",
        ),
        "es_elemental_suppression" => (
            "Elemental Suppression",
            "Replace Eagle Eye with a skill that lowers enemy mastery in all four magic schools. Opposing suppression cancels your advantage.",
        ),
        "es_enhanced_resistance" => (
            "Enhanced Resistance",
            "Reduce incoming spell damage by 5% per Resistance rank. Specialists and protective artifacts increase the reduction.",
        ),
        "es_exhaustion" => (
            "Exhaustible mines",
            "Mines run out after a number of days based on map size and underground access. Inspect a mine to see its reserves.",
        ),
        "es_experience_exchange" => (
            "Share experience",
            "Heroes with Scholar can spend movement to pass experience to a friendly hero when they meet.",
        ),
        "es_external_upgrades" => (
            "Dwelling upgrades",
            "Upgrade troops at an owned dwelling that sells the improved creature. Difficulty and Bargaining affect the gold price.",
        ),
        "es_field_repairs" => (
            "Field repairs",
            "Spend gold and movement after battle to fix destroyed war machines. Ballistics, Artillery and First Aid reduce the cost.",
        ),
        "es_flesheaters" => (
            "Flesheaters",
            "Turn Zombies into Flesheaters. Destroy a living stack in melee to restore lost health.",
        ),
        "es_ghost_block" => (
            "Spectral defense",
            "Wights and Wraiths trade health for a 30% chance to block an attack. Arctic and Lava Sharpshooters take less damage.",
        ),
        "es_gnoll_marauders" => (
            "Gnoll Marauder first strike",
            "Gnoll Marauders retaliate before a melee attacker strikes when they still have a response available.",
        ),
        "es_grand_maneuver" => (
            "Grand maneuver",
            "Move a Grand Elf or Sylvan Centaur one hex for a follow-up action. The move spends one of its two shots.",
        ),
        "es_halflings" => (
            "Nimble Halflings",
            "Let Halflings evade indirect attacks and indirect spell damage.",
        ),
        "es_health_artifacts" => (
            "Health artifacts",
            "Living troops gain 5% health per distinct life ring, 10% from the Vial of Lifeblood or 25% from the Elixir of Life.",
        ),
        "es_hero_limit" => (
            "Hero limit",
            "Set the maximum number of active adventure map heroes each player may command.",
        ),
        "es_hidden_enemies" => (
            "Hidden enemies",
            "From the second month, towns can face invaders on Mondays. Towns without a fort are twice as vulnerable.",
        ),
        "es_high_level_monsters" => (
            "Stronger wandering monsters",
            "Replace some wandering stacks with smaller groups of higher-tier creatures of roughly equal strength.",
        ),
        "es_hostile_ai" => (
            "Aggressive AI",
            "Increase the AI’s search range, favor attacks on human targets and grant experience based on difficulty.",
        ),
        "es_interceptors" => (
            "Zealot interception",
            "Give Zealots a chance to intercept and redirect a hostile spell aimed at another stack.",
        ),
        "es_land_navigation" => (
            "Navigation and dry maps",
            "Reduce boarding costs with Navigation. On dry maps, replace Navigation and remove sea spells and equipment from circulation.",
        ),
        "es_leadership" => (
            "Leadership growth",
            "Increase living troop counts each week according to Leadership rank. Growth starts in the second week.",
        ),
        "es_leprechaun_bank" => (
            "Leprechaun bank",
            "Click town income at a Marketplace to borrow for buildings, draw an advance or obtain emergency gold. Takes priority over WoG loans.",
        ),
        "es_letting_go" => (
            "Let them go",
            "Earn experience for releasing fleeing monsters. Use −1 to scale rewards by difficulty or set a fixed percentage before Learning bonuses.",
        ),
        "es_lizard_warriors" => (
            "Lizard Warrior retaliation",
            "Allow Lizard Warriors to return fire when shot, provided they have a retaliation left.",
        ),
        "es_machine_capture" => (
            "Capture war machines",
            "Take surviving war machines from a defeated hero. Ctrl-click an equipped machine to discard it.",
        ),
        "es_mana_arrow" => (
            "Mana Arrow",
            "When it would do more damage, Magic Arrow offers to use all remaining mana for a stronger strike.",
        ),
        "es_mana_recovery" => (
            "Mana recovery",
            "Restore spell points based on maximum mana, Mysticism, artifacts and nearby guild facilities. Magic Wells refill the entire pool.",
        ),
        "es_mana_shrines" => (
            "Mana shrines",
            "Restore up to five spell points per shrine level once a day. Visiting with full mana still uses that day’s visit.",
        ),
        "es_medicine" => (
            "Medicine",
            "First Aid increases the health of living troops by one per rank and improves tent healing. Specialists gain another rank.",
        ),
        "es_military_duty" => (
            "Military duty",
            "On Sunday, transfer eligible recruits from external dwellings to the first matching town. An upgraded dwelling can improve them.",
        ),
        "es_mills_and_gardens" => (
            "Capture mills and gardens",
            "Claim windmills, water wheels and gardens. Receive their weekly production automatically until another player takes control.",
        ),
        "es_misfortune" => (
            "Misfortune",
            "Extend the morale and luck range to −12 through +24. Bad luck can reduce attack damage.",
        ),
        "es_monster_artifacts" => (
            "Monster artifacts",
            "Some wandering stacks carry artifacts. The value of the creatures determines the quality of the treasure.",
        ),
        "es_monster_resources" => (
            "Monster supplies",
            "Collect resources after defeating or releasing monsters. Right-click the minimap to change a saved collection choice.",
        ),
        "es_mortal_heroes" => (
            "Mortal heroes",
            "Defeat replaces a hero with a new recruit who has fresh skills and a new specialty. Retreat and surrender preserve the old hero.",
        ),
        "es_necromancy" => (
            "Raise fallen allies",
            "Necromancy includes your own casualties. The base chance to raise the dead is 15%, 30% or 50% according to mastery.",
        ),
        "es_neutral_exchange" => (
            "Neutral exchanges",
            "Trade eligible troops at neutral dwellings. For example, exchange Peasants for Halflings.",
        ),
        "es_neutral_neighborhood" => (
            "Neutral neighbors",
            "Some neutral dwellings offer related creatures and extra guards. A Boar dwelling can also provide Nomads and Rogues.",
        ),
        "es_nightly_scouting" => (
            "Nightly scouting",
            "Find encounters overnight. Scouting extends the search. The hero screen has a button for the orders of hired Assassins.",
        ),
        "es_non_neutrals" => (
            "Neutral allegiances",
            "Assign factions to neutral creatures. Sharpshooters join Rampart, Enchanters join Tower and Mummies join Necropolis.",
        ),
        "es_open_map" => (
            "Open map",
            "Choose which players start with the map revealed. Human players are selected by default.",
        ),
        "es_pathfinding" => (
            "Terrain movement",
            "Vary movement costs by terrain. Each Pathfinding rank reduces the terrain penalty, eliminating it at Expert.",
        ),
        "es_peons" => (
            "Peons",
            "Convert troops from a town garrison into permanent daily gold income. Each stack needs confirmation.",
        ),
        "es_randomizer" => (
            "Randomized starts",
            "Vary town restrictions, mine guards, creature growth and starting skills. Choose how each hero receives starting skills.",
        ),
        "es_remagic" => (
            "ReMagic",
            "Rebalance spell levels, costs, power and starting magic. Add ERA Scripts.pac for matching names and descriptions.",
        ),
        "es_sacrifice" => (
            "Sacrifice artifacts",
            "Ctrl-click an artifact or scroll on the hero or exchange screen to trade it for experience or mana. Banners give temporary movement.",
        ),
        "es_scholars" => (
            "Scholar lessons",
            "Pay Scholars to learn spells or improve skills. Right-click a Scholar to see the lesson offered. Diplomacy can lower the price.",
        ),
        "es_secondary_skills" => (
            "Extra secondary skills",
            "Allow heroes to learn up to 28 secondary skills. Use Skill pages to browse those that the hero screen has no room for.",
        ),
        "es_self_education" => (
            "Self-education",
            "Convert unused movement into experience at the end of the turn. Heroes with Learning can study outside town.",
        ),
        "es_siege_mastery" => (
            "Siegecraft",
            "Make a defending hero’s Ballistics increase moat and tower damage by 10% per rank.",
        ),
        "es_single_slot" => (
            "Single-slot combinations",
            "Let a combined artifact occupy only its main slot. Equip other items in the freed slots.",
        ),
        "es_skeleton_artifacts" => (
            "Skeleton guardians",
            "Place artifacts at skeleton sites. A stronger artifact gives the guardian extra abilities and the power to summon Skeletons.",
        ),
        "es_study_scrolls" => (
            "Study scrolls",
            "Shift-click a Mage Guild to pay for learning spells from scrolls. A visiting hero needs a spellbook and a guild of sufficient level.",
        ),
        "es_stunning_boars" => (
            "Stunning Boars",
            "Boars can stun living targets on a melee attack. The chance depends on the health of the two stacks.",
        ),
        "es_tavern_preview" => (
            "Tavern previews",
            "Keep a read-only hero window open after releasing the right mouse button over a tavern recruit. The original release closes it on release.",
        ),
        "es_team_ai" => (
            "AI team treasury",
            "Let allied computer players pass their resources to the next surviving AI teammate.",
        ),
        "es_third_class" => (
            "Third Class",
            "Assign a warrior, wanderer or magic path and offer up to three secondary skills per level. Primary points are awarded automatically.",
        ),
        "es_trained_ai" => (
            "Trained AI heroes",
            "Give AI heroes a chance to improve an extra primary skill at level-up. Class and difficulty affect the result.",
        ),
        "es_treasuries" => (
            "Town treasuries",
            "Take a share of the former owner’s resources when capturing a town. Higher difficulties reduce the human player’s share.",
        ),
        "es_tyrant" => (
            "The Tyrant",
            "Give neutral towns to a new AI kingdom at the start. Requires a free computer player seat and at least one neutral town.",
        ),
        "es_unarmed" => (
            "Unarmed heroes",
            "Allow a hero to transfer away their last stack. An unarmed hero travels on land as if leading a Speed 3 creature.",
        ),
        "gem_darkness" => (
            "Darkness Dragon shroud",
            "Darkness Dragons hide the area around their hero at turn end. A radius of zero covers just the hero’s tile. Enemies keep sight of tiles near their heroes and towns.",
        ),
        "gem_fixes" => (
            "Gameplay fixes",
            "Fix battle stats, AI decisions, border key hints, adventure shortcuts, level caps and the Griffin Cliff in campaigns. Assemble or split combination artifacts when two heroes meet.",
        ),
        "gem_hints" => (
            "Map and artifact hints",
            "Right-click known creature banks, Universities, Refugee Camps and Black Markets for guards, skills, recruits and prices. Enhancement settings also control artifact bonuses and combination parts.",
        ),
        "gem_hota" => (
            "Mana Vortex and hero sprites",
            "Click a Dungeon Mana Vortex to give the visiting hero twice their normal spell points. With no visitor, the garrison hero can use it. Optional gem_hota.pac adds battle sprites by hero class and sex.",
        ),
        "gem_monoliths" => (
            "Monolith locator",
            "Ctrl+right-click a visible monolith to see each known link of the same color for 1.5 seconds. The map then returns to your starting view.",
        ),
        "gem_orders" => (
            "Group orders",
            "Order your stacks to wait with Alt+W or defend with Alt+D or Alt+Space. You can also Alt-click Wait or Defend. By default, orders skip siege weapons and stop when the opponent acts.",
        ),
        "gem_scripts" => (
            "Map, town and battle shortcuts",
            "Hold A and click troops in town to upgrade them. Hold Alt for the names of objects on the map. Alt+right-click a tile for travel cost. Right-click a hero in battle to inspect them. Ctrl+L loads a game. The April 1 town shuffle is optional.",
        ),
        "gem_settings" => (
            "Enhancement settings",
            "Set defaults for the enhancement scripts you enable. During a game, open System Options and choose GEM-Settings. Right-click a switch for details.",
        ),
        "gem_spell_research" => (
            "Spell research",
            "Click a Mage Guild scroll to replace a spell. Each town can pay for one attempt a day. Finish for free to let heroes learn the spell and lock the slot. Right-click the research button for eligible spells.",
        ),
        "gem_town" => (
            "Town commands",
            "With Advanced Classes and a visiting hero, press the tilde key (~) in town or click the button beside the town name to open the two war machine workshops and the Market of Time.",
        ),
        "human_ai" => (
            "Human AI",
            "Rank computer heroes and optionally replace weak starters. Enable other Human AI scripts for more changes. Lite mode on custom maps skips hero replacement, equipment changes and troop transfers.",
        ),
        "mix_view" => (
            "Neutral army preview",
            "Choose what a right-click shows. Original counts describe the creature on the map. The mixed roster shows each stack you’ll fight. Hovering still gives an estimate.",
        ),
        "mixed_neutrals" => (
            "Mixed Neutrals",
            "On a new map, neutral armies can bring other creatures to battle. Right-click to estimate each stack. Custom uses the pack’s weights, which match Balanced by default.",
        ),
        "quick_savings" => (
            "Quick saves",
            "On the adventure map, S saves to the weekday slot and F5 saves to Quick. Clicking End Turn saves to the weekday’s _End slot. The E key uses the usual autosave.",
        ),
        "secondary_skills_scrolling" => (
            "Skill pages",
            "Browse learned skills across pages without changing the order in which the hero acquired them.",
        ),
        "ten_skills" => (
            "Ten secondary skills",
            "Heroes can learn ten secondary skills. The hero screen shows them all and has numbers for morale and luck. Needs the pictures of the mod 10SSkills.",
        ),
        "random_wallpaper" => (
            "Random wallpaper",
            "The menus, the scenario window and the loading screen show other pictures each time the game starts and with each new map, and the menus have the logo of ERA. Needs the pictures of the mod Random wallpaper.",
        ),
        "trainer" => (
            "TrainerX editor",
            "Press F2 to select a hero or Alt+F2 to edit the current hero. F3 toggles the object scanner on the map or opens battle controls in combat. F6 opens map cheats, including coordinates and passability.",
        ),
        "trainer_battlefield" => (
            "Battlefield selector",
            "On your turn in battle, press F2 to pick one of nine special terrains or choose Random. Terrain changes the battlefield art and bonuses.",
        ),
        "trainer_tile_hint" => (
            "Map tile hints",
            "Show coordinates and object IDs when pointing at map tiles. Choose whether hints start on or off. With the TrainerX editor, press F6 and select Coordinates to toggle them during play.",
        ),
        "wog_adventure_cave" => (
            "Adventure Cave",
            "Explore up to four passages, learn from hermits and take goods to buyers on the adventure map. Return on another day for lessons.",
        ),
        "wog_ai_base" => (
            "AI base experience",
            "Add a flat amount to each AI hero’s experience gain before applying the army rate. Use Custom under Army training to change this value.",
        ),
        "wog_ai_experience" => (
            "Army training",
            "AI armies train from hero experience at turn end. Towns without a garrison hero share the total. Choose Custom to set rates for both AI and human troops.",
        ),
        "wog_ai_garrison" => (
            "AI garrison share",
            "Give each AI town without a garrison hero a percentage of the total experience awarded to that player’s armies this turn. Applies to Custom training.",
        ),
        "wog_ai_multiplier" => (
            "AI army rate",
            "Scale the experience that AI armies gain from their hero’s experience plus the base bonus. A rate of 100 gives the full amount. Applies to Custom training.",
        ),
        "wog_alms_house" => (
            "Alms House",
            "A hero in need can ask for charity once. Visit with movement remaining to receive help.",
        ),
        "wog_arcane_tower" => (
            "Arcane Tower",
            "Trade primary skill points once a week. Only the hero’s own points count toward the exchange.",
        ),
        "wog_armorer" => (
            "Armorer",
            "Reduce physical damage to your troops by 10% at Basic, 15% at Advanced and 20% at Expert Armorer.",
        ),
        "wog_artifact_bans" => (
            "Artifact bans",
            "Exclude the checked artifacts. Commander gear needs Commanders, and banners need Stack experience. On random maps an unchecked Vial or Blade can appear.",
        ),
        "wog_artifact_boost" => (
            "Artifact gifts",
            "Receive weekly gifts and upgrades from certain artifacts. Right-click a qualifying equipped item to toggle its effect.",
        ),
        "wog_artificer" => (
            "Artificer",
            "Upgrade, trade or combine worn artifacts twice a day. The second job costs double. With Mithril enabled, sell items from the backpack.",
        ),
        "wog_artillery" => (
            "Artillery",
            "Open combat with a Ballista shot aimed at the greatest loss of enemy fighting strength. Damage scales with Artillery rank.",
        ),
        "wog_bank" => (
            "WoG bank",
            "Click town income at a Marketplace to send resources or borrow a small amount. Leprechaun bank handles lending when both are on.",
        ),
        "wog_banner_orders" => (
            "Banner orders",
            "Ctrl-click a hero portrait to set one order for all equipped Warlord’s Banners, save current orders or recall them.",
        ),
        "wog_basic_ranks" => (
            "Basic stack ranks",
            "Limit the WoG rank table to Attack, Defense, health, damage and Speed bonuses. Omit extra shots, spells and special abilities.",
        ),
        "wog_battle_academy" => (
            "Battle Academy",
            "Take a combat lesson or buy the weapon of the day. Choose one service per visit.",
        ),
        "wog_battle_extender" => (
            "Longer battles",
            "Increase Defense and health for most troops, lower Speed and shots and add resource costs to some elite units.",
        ),
        "wog_battlefields" => (
            "Battlefield variety",
            "Choose from installed battlefield images by tile or at random. The game uses its usual scenery when no variants are available.",
        ),
        "wog_berserker_flies" => (
            "Berserker Dragon Flies",
            "Dragon Flies strike without retaliation, return to their starting hex and have a 20% chance to inflict Berserk.",
        ),
        "wog_build_twice" => (
            "Build twice a day",
            "Build up to two structures per town each day. The optional AI refund on the second building rises from 20% to 100% with difficulty.",
        ),
        "wog_buy_all" => (
            "Buy all creatures",
            "Click the castle icon in town or Ctrl-click a town in the adventure map list. Review a purchase of all affordable recruits, highest tier first.",
        ),
        "wog_cards_of_prophecy" => (
            "Cards of Prophecy",
            "Draw a card that can strengthen, weaken or shuffle your hero’s primary skills for one battle.",
        ),
        "wog_castle_upgrading" => (
            "Castle upgrading",
            "Click the City Hall or Capitol icon for 1,000 more gold per day or the town portrait for more weekly recruits. Buy one expansion per town per day.",
        ),
        "wog_cheat_menu" => (
            "WoG cheat menu",
            "Alt-click a hero or town on the map or in the sidebar to edit it. Alt-click the minimap three times to switch the menu on or off. Shift-click the minimap to reveal the map or Ctrl+Alt-click it to hide the map.",
        ),
        "wog_chest" => (
            "Trapped chests",
            "Add treasure chests with traps, artifacts and troop upgrades. A trap can curse the army for its next battle. Use WoGify to place them.",
        ),
        "wog_chest_ii" => (
            "Chests of opportunity",
            "Find deeds to unguarded mines, secondary skill advances, scrolls and mana. Use WoGify to replace ordinary chests.",
        ),
        "wog_commander_class" => (
            "Commander classes",
            "Choose one of nine classes when hiring a commander at an owned town. Cancel to keep your gold.",
        ),
        "wog_commander_gear" => (
            "Commander gear for heroes",
            "Let heroes wear ten commander items with random primary and secondary bonuses. Reaching Expert this way is permanent.",
        ),
        "wog_commander_sanctuary" => (
            "Sanctuary revival",
            "Donate two crystals or gems at a Sanctuary to revive a fallen commander. AI commanders return for free.",
        ),
        "wog_commander_witch_huts" => (
            "Commander lessons",
            "Let a commander learn a stat or ability at a Witch Hut. The same lesson cannot be taken twice.",
        ),
        "wog_commanders" => (
            "Commanders",
            "Give heroes a commander who gains levels and fights separately. Shift-click a hero portrait to manage equipment. Press F to cast on the commander’s turn.",
        ),
        "wog_conflux_growth" => (
            "Conflux growth",
            "Reduce weekly Firebird or Phoenix growth to three in a Conflux with a Castle.",
        ),
        "wog_creature_relationships" => (
            "Creature relationships",
            "Check player armies each morning. Rival stacks may fight, while friendly stacks can train together and improve.",
        ),
        "wog_custom_alliances" => (
            "Custom alliances",
            "Before the first turn, keep the map’s original teams or assign players to new alliances.",
        ),
        "wog_death_chamber" => (
            "Death Chamber",
            "Fight the Undead King and his reinforcements among the tombs. Victory earns gold and can also bring Mithril or Ghosts.",
        ),
        "wog_dragonmaster" => (
            "Dragon Utopia guards",
            "Change Dragon Utopia guards and gold according to the site’s tier. The second and third tiers use the WoG creature archive.",
        ),
        "wog_dwelling_hint" => (
            "Dwelling stock",
            "Right-click an allied dwelling without a visiting hero to inspect its available recruits.",
        ),
        "wog_eagle_eye_i" => (
            "Eagle Eye I",
            "Choose a spell on level-up with a spellbook. Learning every eligible spell can free this skill slot. Eagle Eye II keeps it for counterspells.",
        ),
        "wog_eagle_eye_ii" => (
            "Eagle Eye II",
            "Gain a 10% chance per rank to cancel a beneficial spell cast by the enemy. Eagle Eye artifacts improve the odds, especially with all three equipped.",
        ),
        "wog_elemental_protection" => (
            "Elemental protection",
            "Shorten hostile enchantments when the target has protection from the corresponding magic school.",
        ),
        "wog_emerald_tower" => (
            "Emerald Tower",
            "Pay resources and sacrifice creatures to improve a species permanently. The tower reopens each month.",
        ),
        "wog_enhanced_artifacts" => (
            "Enhanced artifacts",
            "Grant new bonuses to pendants, orbs and diplomatic artifacts. Complete the Forest Lord set for an additional reward.",
        ),
        "wog_enhanced_commanders" => (
            "Enhanced commanders",
            "Add faction abilities, improved spells and power stones. Optionally raise the commander skill limit to six.",
        ),
        "wog_enhanced_monsters" => (
            "Enhanced monsters",
            "Change creature stats and add abilities such as spell attacks, extra retaliations and regeneration. Ghost stacks above 100 lose troops daily.",
        ),
        "wog_espionage" => (
            "Espionage",
            "Level up with Scouting to train a spy. Click Scouting to send the spy to a revealed enemy town. Expert scouts can guard their own towns.",
        ),
        "wog_estates_i" => (
            "Estates I",
            "Increase daily gold by five times the hero’s level per rank of Estates. Can be combined with Estates II.",
        ),
        "wog_estates_ii" => (
            "Estates II",
            "Add daily income based on experience. Eligible Expert heroes can click Estates to choose their resource. Can be combined with Estates I.",
        ),
        "wog_extended_upgrades" => (
            "Extended upgrades",
            "Add Hill Fort upgrades such as Iron Golems to Gold Golems and Zombies to Mummies. Universal upgrades brings more offers to towns.",
        ),
        "wog_extension_heroes" => (
            "Campaign heroes",
            "Allow unassigned campaign heroes such as Gelu and Dracon to appear in taverns. Heroes in prisons stay reserved.",
        ),
        "wog_field_hospital" => (
            "Field hospital",
            "First Aid grants extra tents during battle and casts Cure during healing. Specialists also borrow spells for the battle.",
        ),
        "wog_first_aid" => (
            "First Aid",
            "After a victory, a First Aid Tent can revive casualties in one surviving stack. Hero level, First Aid and an Ammo Cart increase healing.",
        ),
        "wog_first_money" => (
            "Starting supplies",
            "Give every player 12,000 gold, 20 wood, 20 ore and 10 of each rare resource after starting bonuses and handicaps.",
        ),
        "wog_fishing_well" => (
            "Fishing Well",
            "Try fishing after a Magic Well restores mana. Each type of outcome is available once a month.",
        ),
        "wog_forgotten_shrine" => (
            "Forgotten Shrine",
            "Spend all remaining movement to bless eligible stacks for the next battle. You need more than 200 points to pray.",
        ),
        "wog_freelancers" => (
            "Freelancer’s Guild contracts",
            "Hire a company to hunt an enemy hero or faction. Six offers rotate each week. Hired troops move after a two-day delay.",
        ),
        "wog_garrisons" => (
            "Garrisons",
            "Choose how many neutral garrisons guard narrow passes at map start. The game remembers your last choice until you change it here. Their armies grow weekly. Defeat them for treasure.",
        ),
        "wog_henchmen" => (
            "Henchmen",
            "Click the player crest to select a companion from your army. Revive a fallen companion at an owned town.",
        ),
        "wog_hero_bars" => (
            "Hero movement and mana",
            "Right-click the bars beside a hero portrait to see exact movement or spell points and whether the hero visited the Stables or Magic Well.",
        ),
        "wog_hidden_skills" => (
            "Hidden skills",
            "Click the hero’s experience icon to see all skills. Shift-click to rotate visible skills. Ctrl-click to bring the next eight to the front.",
        ),
        "wog_hourglass" => (
            "Asmodeus’s bargain",
            "Use the Hourglass of the Evil Hour to let Asmodeus command an attack. Pay in power or fight three Devils afterward.",
        ),
        "wog_human_multiplier" => (
            "Human army rate",
            "Set how much of a human hero’s experience goes to the army. A rate of 100 gives the full share. Applies to Custom training.",
        ),
        "wog_junk_merchant" => (
            "Junk Merchant",
            "Trade scrolls and spare artifacts from the backpack for resources, troops or other items.",
        ),
        "wog_karmic_battles" => (
            "Karmic battles",
            "Add reinforcements to battles against wandering creatures. Choose the tougher variant to double the bonus.",
        ),
        "wog_learning_i" => (
            "Learning I",
            "When you level up, gain a chance to raise an extra primary skill by one. The chance rises from 20% to 35% to 50% with each rank.",
        ),
        "wog_learning_ii" => (
            "Learning II",
            "From the second day, gain 100 experience per rank of Learning each morning while another player remains.",
        ),
        "wog_life_without_towns" => (
            "Life without towns",
            "Stay in the game beyond seven days without a town while you still have a hero. Losing all heroes and towns is still a defeat.",
        ),
        "wog_list_reordering" => (
            "Reorder hero and town lists",
            "Alt-click an entry to swap it with the top entry. Shift-click to move it to the first visible position.",
        ),
        "wog_living_scrolls" => (
            "Living scrolls",
            "Equipped scrolls can cast spells automatically when attacking neutral troops. These spells cost no mana.",
        ),
        "wog_living_skull" => (
            "Living Skull",
            "Find artifacts, spells and boxes. Each week’s first clue is free. Pay to reveal a location or arrange delivery.",
        ),
        "wog_luck" => (
            "Luck",
            "At battle start, one random stack per rank can gain Fortune and +2 Attack and Defense. Each has a 10%, 20% or 30% chance as Luck improves.",
        ),
        "wog_magic_mushrooms" => (
            "Magic Mushrooms",
            "Visit a magic mushroom to gain Expert mastery in its school through the end of the week.",
        ),
        "wog_map_rules" => (
            "Map rules",
            "Choose rules for a new map. Your save remembers the final choices. Open your hero’s quest log to review them.",
        ),
        "wog_market_of_time" => (
            "Market of Time",
            "Forget a secondary skill for 2,000 gold and 500 movement, freeing a slot for a new skill.",
        ),
        "wog_masters_of_life" => (
            "Masters of Life",
            "Train Peasants and basic first-tier troops into the hero’s upgraded first tier each morning, except in Necropolis.",
        ),
        "wog_message_settings" => (
            "Message settings",
            "Choose which notices start muted. A button in the System Options changes them for the current player.",
        ),
        "wog_metamorphs" => (
            "Metamorphs",
            "Turn Earth Messengers into Metamorphs that copy defeated enemies. Their new numbers depend on the stack’s total health.",
        ),
        "wog_mirror" => (
            "Mirror of the Home-Way",
            "Use a mirror to travel to an unoccupied town for free.",
        ),
        "wog_mithril" => (
            "Mithril",
            "Collect Mithril and right-click sites to buy improvements, such as a week of double mine production. Clear all options to display the balance only.",
        ),
        "wog_monolith_toll" => (
            "Monolith tolls",
            "Pay 100 gold times the week number to use a two-way monolith. AI players pay up to half that amount.",
        ),
        "wog_mysterious_dwelling" => (
            "Mysterious Creature Dwelling",
            "Hire seven groups of troops from the hero’s homeland once per hero. The date and hero level shape the offer.",
        ),
        "wog_mysticism" => (
            "Mysticism and divination",
            "Regenerate mana and inspect future guild spells or nearby enemies. With Week of Monsters enabled, predict next week’s event.",
        ),
        "wog_mysticism_ii" => (
            "Mysticism II",
            "Seal 20%, 30% or 40% of the enemy hero’s mana during battle. The hero recovers the sealed mana after combat.",
        ),
        "wog_navigation" => (
            "Navigation",
            "While your hero is aboard a ship, give troops one extra point of Attack and Defense per rank of Navigation.",
        ),
        "wog_neutral_town" => (
            "Neutral Conflux",
            "Replace the Conflux roster with neutral creatures. Adapt hero specialties, starting armies, map dwellings and Hill Fort upgrades.",
        ),
        "wog_neutral_towns" => (
            "Neutral town factions",
            "Select at least one faction. Unowned towns outside the list change to a random checked faction. Garrison troops keep their tiers.",
        ),
        "wog_neutral_units" => (
            "WoG neutral units",
            "Strengthen encounters as the weeks pass. Choose which guards gain combat bonuses and ranks, increase wandering stack sizes or replenish guards and rewards.",
        ),
        "wog_no_cartographers" => (
            "No Cartographers",
            "Replace Cartographers with Covers of Darkness on new maps.",
        ),
        "wog_no_forts" => (
            "Start without forts",
            "Remove starting forts from neutral and human towns. Choose whether AI towns also lose their forts.",
        ),
        "wog_no_free_joining" => (
            "Restrict free recruits",
            "Require payment for joining monsters except compliant stacks and creatures placed by the visiting player.",
        ),
        "wog_obelisk_runes" => (
            "Obelisk runes",
            "Use an obelisk’s rune to cast an adventure spell without spending mana. Each obelisk remembers its spell.",
        ),
        "wog_options" => (
            "WoG options",
            "Change the built-in WoG rules for dwellings, demolition, arrow towers, abandoned troops and artifacts, and cheats. Without this script, the usual WoG defaults apply.",
        ),
        "wog_palace_of_dreams" => (
            "Palace of Dreams",
            "Spend 300 movement to enter. Play for resources or artifacts at 100 gold per attempt.",
        ),
        "wog_pathfinding" => (
            "Pathfinding",
            "When the slowest troop has speed below eight, calculate land movement using speed six, seven or eight according to Pathfinding rank.",
        ),
        "wog_piercing_shot" => (
            "Piercing bolts",
            "Archers ignore part of enemy Defense. Marksmen replace their double shot with a bolt that can hit a second enemy behind the target.",
        ),
        "wog_potion_fountains" => (
            "Potion fountains",
            "Visit a fountain for three doses of Hydromel, Berserker or Venus potion. Returning refreshes the supply.",
        ),
        "wog_quick_combat" => (
            "Quick Combat prompt",
            "Choose whether to use Quick Combat before each battle.",
        ),
        "wog_rampart_dragons" => (
            "Rampart dragons",
            "Recruit Faerie and Diamond Dragons at Rampart towns. This changes their faction, costs and weekly growth.",
        ),
        "wog_random_hero" => (
            "Neutral leaders",
            "Give a wandering stack a temporary hero in battles with a human player if a free color is available.",
        ),
        "wog_rebalanced_factions" => (
            "Rebalanced factions",
            "Choose which parts of each faction to rebalance. Right-click a hero portrait for changes, or Ctrl-right-click with Hero achievements enabled.",
        ),
        "wog_rename_hero" => (
            "Rename heroes",
            "Change the name of a hero you control from the hero screen.",
        ),
        "wog_rename_town" => (
            "Rename towns",
            "Click an owned town’s name on the town screen to rename it.",
        ),
        "wog_resistance_i" => (
            "Resistance I",
            "Temporarily downgrade one enemy stack per rank, starting with the cheapest upgrades. Survivors regain their upgrades after battle.",
        ),
        "wog_resistance_ii" => (
            "Resistance II",
            "Resist spells with a 10% chance per rank. Wearing all three Resistance artifacts adds 20 percentage points on top of their usual bonuses.",
        ),
        "wog_scholar" => (
            "Scholar",
            "Each week, heroes with spellbooks have a 40%, 50% or 60% chance to learn a new spell. Scholar and Wisdom limit its level.",
        ),
        "wog_school_of_wizardry" => (
            "School of Wizardry",
            "Buy magic lessons or spells. Schools of magic and Wisdom appear twice as often as other skills.",
        ),
        "wog_scouting_i" => (
            "Scouting I",
            "Recruit one, three or five Rogues daily. Click Scouting to pause or resume recruitment. With Espionage enabled, right-click instead.",
        ),
        "wog_scouting_ii" => (
            "Scouting II",
            "Find supplies, recruits and camps as you travel over land. Higher Scouting ranks bring more frequent encounters.",
        ),
        "wog_seventh_experience" => (
            "Slower elite training",
            "Halve experience gains for tier seven troops and above during battle.",
        ),
        "wog_signs" => (
            "Editable signs",
            "Visit a sign to replace its message. Right-click a sign you have visited to read its text again.",
        ),
        "wog_skill_text" => (
            "Skill and artifact text",
            "Show WoG skill and artifact bonuses. Compact mode shortens all skill descriptions.",
        ),
        "wog_sorcery" => (
            "Sorcery I",
            "Right-click nearby sites to inspect them. Advanced Sorcery improves pickups. Expert heroes can visit mills, gardens and other sites from a distance.",
        ),
        "wog_sorcery_ii" => (
            "Sorcery II",
            "Increase spell damage by 10% per rank of Sorcery, up to 30% at Expert.",
        ),
        "wog_specialization" => (
            "Hero specialization bonuses",
            "Give specialists additional powers, including opening spells, temporary mana and stronger troops. Commanders can also gain abilities.",
        ),
        "wog_spell_bans" => (
            "Spell bans",
            "Choose spells to remove and the sources to restrict. By default all sources are checked and no spells are banned.",
        ),
        "wog_spellbook" => (
            "Recovered spellbooks",
            "Learn spells from a recovered spellbook. Luck and Wisdom raise the highest spell level available.",
        ),
        "wog_summon_elementals" => (
            "Adventure summoning",
            "Summon permanent elementals into the army for ten times the spell’s usual mana cost. All four schools share one cast per week.",
        ),
        "wog_summoning_stones" => (
            "Summoning Stones",
            "Once a day, summon an entire garrison stack or buy the full stock of one dwelling from an owned town.",
        ),
        "wog_tactics" => (
            "Tactics",
            "Skip pre-battle troop placement. Each rank of Tactics adds one point of speed to your troops in combat.",
        ),
        "wog_tavern_gambling" => (
            "Tavern card games",
            "Bet gold at adventure map taverns. Luck and Fortune improve your odds. Frequent winners may be asked to stay away for a few days.",
        ),
        "wog_transfer_owner" => (
            "Transfer ownership",
            "Shift-click an owned town, mine, garrison or other eligible site to give it away. Neutral transfers dismiss resident heroes.",
        ),
        "wog_transformation_altar" => (
            "Altar of Transformation",
            "Convert eligible troops to a different faction while retaining each stack’s size and tier.",
        ),
        "wog_treasure_chests" => (
            "Richer treasure chests",
            "Add a chance for ordinary treasure chests to hold 2,500 or 3,000 gold.",
        ),
        "wog_universal_upgrades" => (
            "Universal upgrades",
            "Use a town’s upgraded dwelling to improve troops of the same tier from another faction.",
        ),
        "wog_upgraded_dwellings" => (
            "Upgraded dwellings",
            "Give some ordinary external dwellings upgraded creatures and, at higher tiers, matching guards.",
        ),
        "wog_war_machines_1" => (
            "Enhanced War Machines I",
            "Upgrade equipped machines at a Blacksmith, up to three upgrades per day per town. Click a machine on the hero screen to toggle deployment.",
        ),
        "wog_war_machines_2" => (
            "Enhanced War Machines II",
            "Ballistics deploys field catapults. First Aid Tents can revive troops. An Ammo Cart restores 10 movement points per step on land.",
        ),
        "wog_war_machines_3" => (
            "Enhanced War Machines III",
            "Buy multiple war machines from a Blacksmith or War Machine Factory. Click the machine during a hero exchange to split the stack.",
        ),
        "wog_warfare" => (
            "Warfare",
            "Combine Ballistics, Artillery and First Aid in one slot. Click the skill to cycle icons or right-click to see all three.",
        ),
        "wog_week_of_monsters" => (
            "Week of Monsters",
            "Vary weekly events, including doubled mine output for a resource. Choose whether to add supplies, camps, guards and banners.",
        ),
        "wog_witch_huts" => (
            "Witch Hut choices",
            "Choose whether to learn, improve or forget the skill offered at a Witch Hut. You can also walk away.",
        ),
        "wog_world" => (
            "World changes",
            "Change dwellings, banks, creatures and treasures on new maps and add Sphinxes with riddles. WoGify scales building replacements. Other changes use their own chances.",
        ),
        "wogify" => (
            "WoGify",
            "Set the replacement rate for selected landmarks, chests and World changes buildings. At 100% each site uses its usual chance.",
        ),
        _ => return None,
    })
}
