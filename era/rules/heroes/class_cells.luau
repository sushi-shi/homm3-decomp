--!strict
-- The two sides of each battle keep independent copies of these counters.
return table.freeze({
    gold = 0, experience = 1, distance = 2, chanceSpent = 3,
    shots = 4, summons = 5, machines = 6, strength = 7,
    armorSpent = 8, risen = 9, rescued = 10, machineCalled = 11,
    regenerated = 12, extraTurn = 13, machineHero = 14, equipment = 15,
    orderActor = 16, extraOrders = 17, firedVolley = 18,
    summoned = 19, lastSummon = 20, -- 20 through 23, one per element
    animated = 24, sacrificed = 25, berserk = 26, spread = 27, rageActor = 28,

    -- Bits in the ward and hit flags.
    physicalWard = 1, magicWard = 2, cripplingShift = 2, cripplingMask = 12, stoneHit = 16,
})
