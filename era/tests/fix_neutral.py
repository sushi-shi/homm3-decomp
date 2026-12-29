"""Neutral encounters and the Mixed Neutrals settings supplied by the Difficulty Mod."""
import struct

import difficulty


def fix_neutral(vm, records, ref):
    with vm.profile("mixed_neutrals"):
        # Inferno gets two allies of weight 50. Only the second has an
        # eligible creature. Check both ends of each interval.
        seed = records["MixSeed"](unit=42, count=8, preset=0)
        for unit, town, level in [(42, 3, 1), (56, 4, 6), (70, 5, 1)]:
            seed.faction[unit], seed.tier[unit], seed.fight[unit] = town, level, 10
        for roll in (1, 100, 101, 150):
            empty = records["MixSeedResult"]()
            for row in empty.slots:
                row.unit = -1
            with vm.draws(2, roll, 1) as ranges:
                result = vm.send("MixSeed", seed, empty)
            assert ranges == [(2, 4), (1, 150), (1, 1)]
            assert result.slots[5].unit == (42 if roll <= 100 else 70)

        def form(count, price, slots, x=0, y=0, z=0):
            order = records["MixArmy"](count=count, fight=price, x=x, y=y, z=z)
            for part in order.slots:
                part.unit = -1
            for i, unit, value, spread in slots:
                order.slots[i].unit, order.values[i], order.slots[i].spread = unit, value, spread
                order.slots[i].weight = 0x3f000000  # 0.5
            empty = records["MixArmyResult"]()
            empty.units[:] = [-1]*7
            with vm.draws():
                return vm.send("MixArmy", order, empty)

        # Thirty points buy one of each with twelve left over. Neither
        # stack can use a half share, but the first can spend ten.
        army = form(3, 10, [(0, 0, 10, 0), (1, 1, 8, 0)])
        assert list(army.counts) == [2, 1, 0, 0, 0, 0, 0]
        assert struct.unpack("<f", struct.pack("<i", army.reserve))[0] == 2

        # These three tiles all had x | y | z == 3. Random spread must use
        # the same local seed on every preview without a game draw.
        for point, slots in [((1, 2, 0), [0, 4, 6]), ((2, 1, 0), [0, 2, 4]), ((1, 2, 1), [0, 2, 6])]:
            for _ in range(2):
                army = form(24, 1, [(0, 0, 1, 5), (3, 1, 1, 5)], *point)
                assert [i for i, u in enumerate(army.units) if u == 0] == slots
                assert sum(army.counts) == 24

        pane = difficulty.Pane(vm, "mixed")
        pane.do("press", 12)
        assert pane.values[28] == pane.items[12, "frame"] == 1
        pane.do("press", 32)
        assert pane.values[28] == pane.items[12, "frame"] == 0
        for value in (-10, -1, 0, 1, 10):
            pane.values[24] = value
            pane.do("press", 19)
            expected = int(value == 0)
            assert pane.values[24] == pane.items[19, "frame"] == expected
            assert pane.items[59, "text"] == str(expected).encode()

    with vm.profile("enhanced_henchmen"):
        settings = vm.send("HenchRules").settings
        npc = records["Henchman"](unit=1, status=2, experience=50, banner=-1)
        for rate in (0, 25, 100, 1000):
            settings.ai = rate
            award = records["HenchReward"](settings=settings, npc=npc, alive=1, gain=10000)
            with vm.draws(2):
                result = vm.send("HenchReward", award, npc=npc).npc
            assert result.experience == 50+13*rate//100
            assert result.stackXP == 8750
        npc.experience = 2147483640
        award.npc = npc
        with vm.draws(2):
            assert vm.send("HenchReward", award, npc=npc).npc.experience == 2147483647
