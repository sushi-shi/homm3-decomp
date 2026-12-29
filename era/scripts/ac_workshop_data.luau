--!strict
--@library
-- The 24 war machine upgrades of war_machines_upgrades.json, twelve of the smith
-- and twelve of the enchanter: seven resources, the skills with their ranks, and
-- the points each level adds to the efficiency (line 18825). Names and texts are
-- in AC_Warmachine.upgrades.
type Tier = {price: {number}, skills: {{number}}, efficiency: number}
local upgrades: {[number]: {Tier}} = {
    [0]={ -- Artificial Glory
        {price={15,0,15,0,0,0,6000},skills={{6,1}},efficiency=0},
        {price={15,2,15,2,2,2,10000},skills={{6,2},{7,2}},efficiency=10},
        {price={15,3,15,3,3,3,20000},skills={{6,3},{7,3},{2,3}},efficiency=10},
    },
    [1]={ -- Additional Shot
        {price={5,5,5,5,5,5,10000},skills={{11,1}},efficiency=0},
        {price={5,5,5,5,5,5,15000},skills={{11,2},{1,2}},efficiency=0},
        {price={5,5,5,5,5,5,20000},skills={{11,3},{1,3},{24,3}},efficiency=10},
    },
    [2]={ -- Crippling Blow
        {price={5,5,5,5,5,5,15000},skills={{10,1}},efficiency=0},
        {price={10,5,10,5,5,5,20000},skills={{10,2},{3,2}},efficiency=0},
        {price={15,5,15,5,5,5,30000},skills={{10,3},{3,3},{16,3}},efficiency=10},
    },
    [3]={ -- Supply Cart
        {price={5,5,5,5,5,5,10000},skills={{26,1}},efficiency=0},
        {price={5,10,5,10,10,10,15000},skills={{26,2},{11,2}},efficiency=10},
        {price={20,15,20,15,15,15,30000},skills={{26,3},{11,3},{15,3}},efficiency=25},
    },
    [4]={ -- Goblin Support
        {price={5,5,5,5,5,5,10000},skills={{9,1}},efficiency=5},
        {price={10,10,10,10,10,10,15000},skills={{9,2},{17,2}},efficiency=10},
        {price={10,10,10,10,10,10,25000},skills={{9,3},{17,3},{5,3}},efficiency=25},
    },
    [5]={ -- Enhanced Arrows
        {price={15,0,0,15,0,5,10000},skills={{8,1}},efficiency=0},
        {price={20,0,0,20,5,5,15000},skills={{8,2},{20,2}},efficiency=10},
        {price={20,5,5,20,5,5,20000},skills={{8,3},{20,3},{0,3}},efficiency=25},
    },
    [6]={ -- Improved Tent
        {price={0,1,0,1,1,10,8000},skills={{23,1}},efficiency=5},
        {price={0,2,0,2,2,10,10000},skills={{23,2},{25,2}},efficiency=10},
        {price={0,5,0,5,5,10,20000},skills={{23,3},{25,3},{4,3}},efficiency=15},
    },
    [7]={ -- Heal Capacity
        {price={5,0,5,0,10,0,6000},skills={{18,1}},efficiency=10},
        {price={10,0,10,0,15,0,10000},skills={{18,2},{13,2}},efficiency=10},
        {price={10,0,10,0,20,0,15000},skills={{18,3},{13,3},{6,3}},efficiency=25},
    },
    [8]={ -- Treatment
        {price={0,3,0,3,3,3,10000},skills={{13,1}},efficiency=5},
        {price={0,5,0,5,5,5,15000},skills={{13,2},{16,2}},efficiency=10},
        {price={5,10,5,10,10,10,25000},skills={{13,3},{16,3},{9,3}},efficiency=25},
    },
    [9]={ -- Fortification
        {price={10,0,20,0,0,0,5000},skills={{20,1}},efficiency=0},
        {price={15,0,20,0,0,0,10000},skills={{20,2},{21,2}},efficiency=10},
        {price={20,0,20,0,0,0,15000},skills={{20,3},{21,3},{17,3}},efficiency=0},
    },
    [10]={ -- Maintainability
        {price={10,0,0,0,0,0,10000},skills={},efficiency=0},
        {price={10,0,10,0,0,0,15000},skills={{2,2},{19,2}},efficiency=10},
        {price={10,5,10,5,5,5,20000},skills={{2,3},{19,3},{18,3}},efficiency=20},
    },
    [11]={ -- Versatility
        {price={10,3,10,3,0,0,10000},skills={{0,2}},efficiency=0},
        {price={10,5,10,5,0,0,15000},skills={{0,2},{8,2}},efficiency=10},
        {price={20,10,20,0,0,0,20000},skills={{0,3},{8,3},{1,3}},efficiency=25},
    },
    [12]={ -- Exploding Arrow
        {price={0,0,0,15,10,0,10000},skills={{15,1}},efficiency=0},
        {price={0,10,0,15,10,0,15000},skills={{15,2},{22,2}},efficiency=0},
        {price={5,10,2,15,10,5,20000},skills={{15,3},{22,3},{11,3}},efficiency=-10},
    },
    [13]={ -- Magic Arrow
        {price={0,10,0,0,0,5,10000},skills={{25,1}},efficiency=0},
        {price={0,10,0,5,5,5,15000},skills={{25,2},{5,2}},efficiency=0},
        {price={0,15,0,10,10,10,20000},skills={{25,3},{5,3},{10,3}},efficiency=25},
    },
    [14]={ -- Spell Trigger
        {price={0,10,0,10,10,10,5000},skills={{4,1}},efficiency=0},
        {price={0,15,0,15,15,15,10000},skills={{4,2},{26,2}},efficiency=0},
        {price={10,15,10,15,15,15,15000},skills={{4,3},{26,3},{14,3}},efficiency=25},
    },
    [15]={ -- Booby trap
        {price={15,0,10,5,0,0,10000},skills={{22,1}},efficiency=10},
        {price={10,5,10,10,5,5,10000},skills={{22,2},{18,2}},efficiency=15},
        {price={15,5,10,15,5,5,15000},skills={{22,3},{18,3},{3,3}},efficiency=30},
    },
    [16]={ -- Replenish SP
        {price={5,5,5,5,5,5,5000},skills={{19,1}},efficiency=5},
        {price={5,5,5,5,5,5,10000},skills={{19,2},{7,2}},efficiency=10},
        {price={5,10,5,10,10,10,20000},skills={{19,3},{7,3},{27,3}},efficiency=25},
    },
    [17]={ -- Fire Arrow
        {price={10,5,5,10,5,5,15000},skills={{14,1}},efficiency=0},
        {price={20,5,5,20,5,5,20000},skills={{14,2},{2,2}},efficiency=0},
        {price={20,10,10,20,10,10,25000},skills={{14,3},{2,3},{20,3}},efficiency=0},
    },
    [18]={ -- Herbalism
        {price={5,5,5,5,5,5,10000},skills={{27,1}},efficiency=5},
        {price={7,7,7,7,7,7,15000},skills={{27,2},{24,2}},efficiency=10},
        {price={10,10,10,10,10,10,20000},skills={{27,3},{24,3},{26,3}},efficiency=25},
    },
    [19]={ -- Overheal
        {price={2,2,2,2,2,2,15000},skills={{21,1}},efficiency=5},
        {price={2,5,2,5,5,5,20000},skills={{21,2},{9,2}},efficiency=10},
        {price={2,10,2,10,10,10,25000},skills={{21,3},{9,3},{8,3}},efficiency=25},
    },
    [20]={ -- Life Aura
        {price={0,5,10,5,5,5,15000},skills={{16,1}},efficiency=0},
        {price={10,10,15,10,10,10,20000},skills={{16,2},{23,2}},efficiency=10},
        {price={10,15,10,15,15,15,25000},skills={{16,3},{23,3},{21,3}},efficiency=25},
    },
    [21]={ -- Shield Enchantment
        {price={0,3,0,2,2,5,6000},skills={{17,1}},efficiency=5},
        {price={0,5,0,5,5,5,8000},skills={{17,2},{0,2}},efficiency=10},
        {price={0,7,0,7,7,10,15000},skills={{17,3},{0,3},{19,3}},efficiency=15},
    },
    [22]={ -- Magic Resistance
        {price={5,5,5,5,5,5,6000},skills={},efficiency=5},
        {price={10,5,10,5,5,5,10000},skills={{24,2},{6,2}},efficiency=10},
        {price={10,10,10,10,10,10,15000},skills={{24,3},{6,3},{13,3}},efficiency=20},
    },
    [23]={ -- Resistance Aura
        {price={5,7,5,7,7,7,10000},skills={{5,1}},efficiency=0},
        {price={10,10,10,10,10,10,15000},skills={{5,2},{15,2}},efficiency=10},
        {price={10,5,10,5,5,5,20000},skills={{5,3},{15,3},{22,3}},efficiency=25},
    },
}
return upgrades
