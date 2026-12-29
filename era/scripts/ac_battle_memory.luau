--!strict
--@library
-- Private battle cells belonging to advanced_classes, one set per army.
-- The two sides and any nested battles start independently at zero.
return table.freeze({
    gold = 0, experience = 1, distance = 2, chanceSpent = 3,
    shots = 4, summons = 5, machines = 6, strength = 7,
    armorSpent = 8, risen = 9, rescued = 10, machineCalled = 11,
    regenerated = 12, extraTurn = 13, machineHero = 14, equipment = 15,
    orderActor = 16, extraOrders = 17, firedVolley = 18,
    -- Bits in targetMark, local to the individual stack through revival.
    physicalWard = 1, magicWard = 2, cripplingShift = 2, cripplingMask = 12, stoneHit = 16,
})
