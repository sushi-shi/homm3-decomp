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
    es743 = table.freeze({
        desc1 = "{Rings of Vitality}\n\nIncreases the health of living creatures by 5%.",
        desc2 = "{Ring of Life}\n\nIncreases the health of living creatures by 5%.",
        desc3 = "{Vial of Liveblood}\n\nIncreases the health of living creatures by 10%.",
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
    es773 = table.freeze({
        desc1 = "{Basic Navigation}\n\n+10% water movement\nReduces the cost of boarding/landing by 100 MP",
        desc2 = "{Advanced Navigation}\n\n+20% water movement\nReduces the cost of boarding/landing by 200 MP",
        desc3 = "{Expert Navigation}\n\n+30% water movement\nReduces the cost of boarding/landing by 300 MP",
        spec = "{Navigation}\n\nIncreases the Navigation skill by 5% per level\nReduces the cost of boarding/landing by another 100 MP",
        logSpec = "{Logistics}\n\nReceives 5% per level bonus to Logistics skill percentage",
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
    es996 = table.freeze({
        desc = " First strike.",
    }),
})
