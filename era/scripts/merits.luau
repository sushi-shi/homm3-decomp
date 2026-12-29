--!strict
--@library
-- ERA Scripts 760: the number of an achievement in the texts, how much one rank
-- takes, and what a rank is worth (lines 149 to 165).
type Merit = {number: number, interval: number, effect: number}
local merits: {[string]: Merit} = {
    treasure = {number=0, interval=3, effect=500},
    collector = {number=1, interval=5, effect=25},
    dragonbane = {number=2, interval=1, effect=1},
    raider = {number=3, interval=3, effect=1},
    wisdom = {number=4, interval=3, effect=1},
    inspector = {number=5, interval=2, effect=1},
    punisher = {number=6, interval=20000, effect=2},
    inquisitor = {number=7, interval=20000, effect=2},
    ruffian = {number=8, interval=20000, effect=2},
    courier = {number=9, interval=1, effect=200},
    witcher = {number=10, interval=1, effect=10},
    defender = {number=11, interval=1, effect=5},
    invader = {number=12, interval=2, effect=10},
    slayer = {number=13, interval=2, effect=1},
    scholar = {number=14, interval=3, effect=10},
}
return table.freeze(merits)
