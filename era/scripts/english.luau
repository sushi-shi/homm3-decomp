--!strict
--@library
-- English descriptions from the 2.306 language files.
return table.freeze({
    es281 = table.freeze({
        name = "Buckler of Beelzebub",
        desc = "{Buckler of Beelzebub}\n\n+2 to all primary skills. Places Dimension Door Spell in your hero's spell book. All allied creatures gain the no enemy retaliation ability.",
    }),
    es282 = table.freeze({
        desc = " The wearer's primary attributes are increased by 1 for every five hero levels.",
    }),
    es350 = table.freeze({
        desc = " Ranged Retaliation.",
    }),
    es727 = table.freeze({
        desc = "\n\n(Effective from the backpack)",
    }),
    es737 = table.freeze({
        heroScr = "Do you wish to destroy the war machine?",
    }),
    es739 = table.freeze({
        desc1 = "{Basic Pathfinding}\n\nReduces the movement penalty for rough terrain:\n\nGrass and Subterranean: by 5 move points\nDirt and Lava: by 10 move points\nRough: by 15 move points\nDesert and Snow: by 20 move points\nSwamp: by 25 move points",
        desc2 = "{Advanced Pathfinding}\n\nReduces the movement penalty for rough terrain:\n\nGrass and Subterranean: by 10 move points\nDirt and Lava: by 20 move points\nRough: by 30 move points\nDesert and Snow: by 40 move points\nSwamp: by 50 move points",
        desc3 = "{Expert Pathfinding}\n\nReduces the movement penalty for rough terrain:\n\nGrass and Subterranean: by 15 move points\nDirt and Lava: by 30 move points\nRough: by 45 move points\nDesert and Snow: by 60 move points\nSwamp: by 75 move points",
    }),
    es740 = table.freeze({
        spec = "{Creature Specialist}\n\nCreatures that the hero specializes on receive the following bonuses:\n\n+1 speed,\n+1 to attack skill for every even level of the hero,\n+1 to defense skill for every odd level of the hero.",
    }),
    es741 = table.freeze({
        desc = " Redirect spells.",
    }),
    es743 = table.freeze({
        desc1 = "{Rings of Vitality}\n\nIncreases the health of living creatures by 5%.",
        desc2 = "{Ring of Life}\n\nIncreases the health of living creatures by 5%.",
        desc3 = "{Vial of Liveblood}\n\nIncreases the health of living creatures by 10%.",
    }),
    es744 = table.freeze({
        desc = "\nRepair @mon@ after battle",
        dlg = "@hero@ has enough skill to repair the broken war machines. But repairs will take some time and require paying a local craftsmen.\n\nDo you want to repair the broken war machine(s)?",
    }),
    es747 = table.freeze({
        desc = "\n@percent@% of unused movement points convert to experience points",
    }),
    es748 = table.freeze({
        dlg = "Do you want to give up ownership of this dwelling?\n\n{After divesting ownership, all creatures in this dwelling become its guards.}",
    }),
    es750 = table.freeze({
        desc = " Rage before attack.",
        battleLog0 = "The @mon@ is furious!",
        battleLog1 = "The @mon@ are furious!",
    }),
    es751 = table.freeze({
        desc1 = "{Basic Necromancy}\n\nAnimate 15% of the hero's own combat casualties",
        desc2 = "{Advanced Necromancy}\n\nAnimate 30% of the hero's own combat casualties",
        desc3 = "{Expert Necromancy}\n\nAnimate 50% of the hero's own combat casualties",
    }),
    es752 = table.freeze({
        desc = " Evades indirect attacks and damaging spells.",
        battleLog = "@halfling@ evaded and received no damage!",
    }),
    es753 = table.freeze({
        desc = " Stunning attack.",
        battleLog = "@mon@ stunned the enemy!",
    }),
    es756 = table.freeze({
        name = "{Siegecraft}",
        desc1 = "{Basic Siegecraft}\n\nControl of catapult\n1 aimed shot\nIncreased damage\nIncreases moat and tower damage by +10% when under siege",
        desc2 = "{Advanced Siegecraft}\n\nControl of catapult\n2 aimed shot\nIncreased damage\nIncreases moat and tower damage by +20% when under siege",
        desc3 = "{Expert Siegecraft}\n\nControl of catapult\n2 aimed shot\nMaximum damage\nIncreases moat and tower damage by +30% when under siege",
    }),
    es758 = table.freeze({
        singName = "Cutthroat",
        plurName = "Cutthroats",
        desc = " No morale from heroes. Gets bloodthirsty from killing an enemy.",
        battleLog = "Bloodlust encourages the @cutthroat@!",
    }),
    es759 = table.freeze({
        desc = " Can sacrifice allied units.",
        hint = "{~r}Sacrifice: @victim@{~}",
        battleLog = "@devil@ sacrifices @victim@ and resurrects!",
    }),
    es761 = table.freeze({
        desc = " Reinforcement.",
        battleLog = "The defence of the @mon@ increases!",
    }),
    es762 = table.freeze({
        singName = "Flesheater",
        plurName = "Flesheaters",
        desc = " Flesheater.",
        battleLog0 = "@flesheater@ eats the remains of the enemies and restores @hp@ life!",
        battleLog1 = "@flesheater@ eat the remains of the enemies and restore @hp@ life!",
    }),
    es765 = table.freeze({
        dlg = "After securing @town@, you loot the treasury!",
    }),
    es768 = table.freeze({
        select = "Select the option status:",
        enable = "Enable the reminder of Monster Resources",
        exit = "Exit without changes",
        ask = "The @mon@ had resources. Do you want to collect them?\n\n(Right-click on minimap to re-enable option display)",
        opt1 = "Yes, collect the resources, uses 500 movement points (Currently: @movement@).",
        opt2 = "No, don't collect the resources, I'm in a hurry!",
        opt3 = "Yes, collect them every time and don't display these options again.",
        opt4 = "No, don't collect them and don't display these options again.",
        fled = "After the @mon@ fled, @hero@'s army searches the camp and finds some treasure they left behind!",
        defeated = "After defeating the @mon@, @hero@'s army searches the camp and finds treasure!",
    }),
    es769 = table.freeze({
        singEncounter = "As you approach the @mon@, you can see that it's jealously guarding the {@art@}!",
        plurEncounter = "As you approach the @mon@, you can see that they're jealously guarding the {@art@}!",
        leave = "Now, with the threat eliminated, @hero@ obtains:",
    }),
    es773 = table.freeze({
        desc1 = "{Basic Navigation}\n\n+10% water movement\nReduces the cost of boarding/landing by 100 MP",
        desc2 = "{Advanced Navigation}\n\n+20% water movement\nReduces the cost of boarding/landing by 200 MP",
        desc3 = "{Expert Navigation}\n\n+30% water movement\nReduces the cost of boarding/landing by 300 MP",
        spec = "{Navigation}\n\nIncreases the Navigation skill by 5% per level\nReduces the cost of boarding/landing by another 100 MP",
        logSpec = "{Logistics}\n\nReceives 5% per level bonus to Logistics skill percentage",
    }),
    es774 = table.freeze({
        desc1 = "\nThe hero collects an amount of experience that can be transmitted when leveling up",
        desc2 = "\nThe hero collects an amount of experience that can be transmitted when leveling up (accumulates twice as much experience and the training time is reduced by half)",
        desc3 = "\nThe hero collects an amount of experience that can be transmitted when leveling up (accumulates three times more experience and the training time is reduced threefold)",
        maleDlg = "During many travels and battles @hero1@ has gained a lot of experience, part of which can be shared with an ally. But, it will take some time.\n\n{@hero1@ and @hero2@: -@movement@ movement points}\n{@hero2@: +@exp@ experience}\n\nStart learning?",
        femaleDlg = "During many travels and battles @hero1@ has gained a lot of experience, part of which can be shared with an ally. But, it will take some time.\n\n{@hero1@ and @hero2@: -@movement@ movement points}\n{@hero2@: +@exp@ experience}\n\nStart learning?",
    }),
    es775 = table.freeze({
        dwell73 = "Greetings, @hero@!\n\n{* hobbit-elder smiles *}\n\nI see you think that \"they\" are warriors, hehe! Well, some of them may be after a short course of Young Slingers. Give us some so we may try to teach them, but those who will not cope will have to work for us.\nDoes that sound good?\n\n{[You will receive: @num@ @mon@]}",
        dwell78 = "Hi, @hero@!\n\n{* bandit leader grins deviously *}\n\nYou were really going to fight with those jerks? Come on. Their work? Washing floors and cooking? Speaking of which, my guys have already dirtied the whole shebang. I need a few heads that can cook and clean better than this lot. Leave us these \"warriors\" and I'll give you a couple of my guys. Those scumbags are terrible people, but you will not regret it!\n\n{[You will receive: @num@ @mon@]}",
        dwell77 = "Do not pass, @hero@!\n\n{* according to the the clothes and flashy sword, it's their commander *}\n\nWe have recently suffered serious losses and now we have a couple of extra horses. We could prepare a few horses and train your warriors for riding and handling swords, but part of them will need to join our division to make up for the recent casualties.\nWhat do you think?\n\n{[You will receive: @num@ @mon@]}",
        dwell79 = "You come! You bring food?\n{* huge troll comes out to meet you *}\nTrolls big. Eating little.\nTrolls starve. Animals tasty.\nRiders delicious. Trolls must eat.\nTrolls protect you. Trolls are good.\nYes?\n\n{[You will receive: @num@ @mon@]}",
        dwell76 = "The curse will not touch you, @hero@, do not be afraid. Come here... Imagine all of our centuries of experience at your service. I see that you have the right \"stuff\" for our.. um... needs.\n\n{* you're pretty interested in what this ancient mummy is saying *}\n\nWe can make an exchange for some {warriors} {who} {do} {not} {fear} {death}.\nDo you have any?\n\n{[You will receive: @num@ @mon@]}",
        dwell98 = "Hello hello! You're just in time...\nDo you want to {imprrrove} yourrr warrrriorrrs?\n{* saliva trickles from the mouth of an alpha werewolf *}\nNot all of courrrse... Those who don't surrrvive the transforrrmation will sate my stomach rrrumbles...\n\n{[You will receive: @num@ @mon@]}",
    }),
    es776 = table.freeze({
        name = "{El. Suppression}",
        desc = "\n\nReduces the opponent's magic skills in all schools by @lv@ level",
        neutralized = " (neutralized by any \"suppressing artifacts\" and Elemental Suppression skill of the enemy)",
        spec = "{Elemental Suppression}\n\nActs like an additional level of the {Elemental Suppression} skill",
        suppArt = "\n\n{Suppressing Artifact}",
    }),
    es777 = table.freeze({
        desc = "\nReduces magic damage received for heroes armies by @percent@%",
        spec = "{Resistance}\n\nReceives a 5% per level bonus to Resistance skill percentage\nReduces magic damage received from heroes armies by {5}%",
    }),
    es782 = table.freeze({
        name = "{Medicine}",
        desc1 = "{Basic Medicine}\n\nIncreases the health of living creatures by 1\nAllows you to control a First Aid Tent healing 26-50 points of damage",
        desc2 = "{Advanced Medicine}\n\nIncreases the health of living creatures by 2\nAllows you to control a First Aid Tent healing 51-75 points of damage",
        desc3 = "{Expert Medicine}\n\nIncreases the health of living creatures by 3\nAllows you to control a First Aid Tent healing 76-100 points of damage",
        spec = "{Medicine}\n\nIncreases the health of living creatures by 1\nFirst Aid Tent healing increases by 25 points",
        battleLog = "First Aid Tent healing is increased by @hp@ points.",
    }),
    es785 = table.freeze({
        button = "Add Peons",
        dlg1 = "Peons in this town bring you @gold@ gold every day.\nWhich units do you want to disband and depart for work?",
        dlg2 = "Peons in this town bring you @gold@ gold every day.\nGarrison units can be sent to work.",
        opt = "@num@ @mon@ (@gold@ gold per day)",
    }),
    es786 = table.freeze({
        descA = "\n\nReduces hiring or upgrade cost for creatures from map objects up to @percent1@% (gold only)",
        descB = "Reduces the surrender price by @percent2@%",
        scholar = "Reduces the cost of training from a scholar by @percent@%",
    }),
    es787 = table.freeze({
        desc = "\n\nAllows you to additionally restore spell points:\n\nUp to @percent1@% (minimum of @min1@) per night when outside a town\nUp to @percent2@% (minimum of @min2@) when visiting a magic well or spending the night in a town with a Mage Guild",
        spec = "{Mysticism}\n\nAllows you to additionally restore spell points:\n\nUp to 3% (minimum of 1) per night when outside a town.\nUp to 20% (minimum of 20) when visiting a magic well or spending the night in a town with a Mage Guild",
        heroScr = "SP is restored daily at a rate of 3% of the max. number of SP (but not if the hero has less than 1 SP). Staying overnight in a town enhances this by up to 20% (min. of 20 SP) for each level of the Mage Guild the town has.\n{@hero@} staying overnight at this location will restore up to {@regenSp@} SP.",
        advMap = "{@hero@}\n\nHas {@currSp@} spell points out of the maximum of {@maxSp@}.\nStaying overnight at this location will restore up to {@regenSp@} Spell Points.",
    }),
    es789 = table.freeze({
        desc = "\nGives @percent@% chance to deal x1.5 spell damage to each target",
        spec = "{Sorcery}\n\nReceives a 5% per level bonus to Sorcery skill percentage\nAdds 10% chance to deal x1.5 spell damage to each target",
    }),
    es790 = table.freeze({
        dlg = "Spend all mana for this spell?\n\nThe expected damage is: @dmg@.",
    }),
    es793 = table.freeze({
        name = "{Economy}",
        desc1 = "{Basic Economy}\n\nIncreases the daily income of towns by 5%",
        desc2 = "{Advanced Economy}\n\nIncreases the daily income of towns by 10%",
        desc3 = "{Expert Economy}\n\nIncreases the daily income of towns by 15%",
        spec = "{Economy}\n\nIncrease the daily income of towns by 5%",
        currBonus = "\nCurrent bonus: {@gold@} gold per day",
    }),
    es794 = table.freeze({
        title = "Reveal map.\n\nChoose which players to reveal the map for:",
        opt = "@player@ (@colour@)",
    }),
    es822 = table.freeze({
        wraithDesc = " 30% Block.",
        shooterDesc = " Reduce @percent@% of physical damage taken.",
        battleLog = "@mon@ managed to block the next attack.",
    }),
    es878 = table.freeze({
        person1 = "A young man",
        person2 = "An elderly peasant",
        person3 = "A peasant girl",
        enemy1 = "the creatures",
        enemy2 = "the usurpers",
        enemy3 = "the defilers",
        exp1 = "Accept these books as a gift. You can learn a lot by reading them.",
        exp2 = "Let me share my knowledge with you.",
        exp3 = "I wish you to be enlighted in knowledge.",
        dlg = "@person@ approaches you:\n\"Thank you for expelling @enemy@ without bloodshed. @exp@\"",
    }),
    es880 = table.freeze({
        noHero = "Only visiting heroes may study spell scrolls.",
        noBook = "You have no spell book to study spell scrolls.",
        ask = "Do you want to write spells from your scrolls to your Spell Book for @gold@ gold?",
        cantAfford = "You do not have enough gold to pay.",
        noScroll = "You have no spell scroll we could write in your Spell Book.",
    }),
    es881 = table.freeze({
        noPoint = "You do not have any free skill points.",
        ask1 = "Add points in this skill?",
        ask2 = "How many skill points to add?",
        avail = "(Available skill points: @points@)",
    }),
    es995 = table.freeze({
        hint = "Ranged Death Stare (damage: @dmg@ damage, kills: @kill@)",
        battleLog = "Death Stare deals @dmg@ damage. @kill@ creatures die.",
    }),
    es996 = table.freeze({
        desc = " First strike.",
    }),
    es997 = table.freeze({
        desc = " Grand maneuver.",
    }),
})
