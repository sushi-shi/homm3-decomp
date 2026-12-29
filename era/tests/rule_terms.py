"""Compare the C++ integer resolver against independent exact fractions."""
from fractions import Fraction
from itertools import permutations
import random
import subprocess
import sys


def cases():
    add, rate, scale, floor, cap = range(5)
    low, high = -(2**31), 2**31 - 1
    for order in permutations([(add, 5), (rate, -1000), (rate, 5000), (scale, 5000)]):
        yield 100, 0, high, order
    yield -3, low, high, [(scale, 5000)]
    yield high, low, high, [(scale, 1000000)] * 63 + [(scale, 0)]
    yield low, low, high, [(rate, -1000000)] * 64
    yield high, low, high, [(scale, 5000), (scale, 20000)] * 32
    yield high, low, high, [(scale, 9999)] * 64
    yield 100, 0, 100, [(floor, 50), (cap, 49)]
    yield 100, 0, 100, [(scale, -1)]
    yield 100, 0, 100, [(rate, 1000001)]
    yield 100, 0, 100, [(add, 1)] * 65
    rng = random.Random(2306)
    for _ in range(4096):
        base = rng.choice([rng.randint(low, high), rng.randint(-1000, 1000)])
        entries = []
        for _ in range(rng.randrange(65)):
            operation = rng.choice([add, rate, scale, scale])
            amount = [rng.randint(-100000, 100000), rng.randint(-1000000, 1000000),
                      rng.randint(1, 20000)][operation]
            entries.append((operation, amount))
        yield base, low, high, entries


def answer(base, minimum, maximum, terms):
    if len(terms) > 64:
        return "too many terms"
    subtotal = Fraction(base)
    product = Fraction(1)
    for op, n in terms:
        if op == 0:
            subtotal += n
        elif op == 1:
            if abs(n) > 1000000:
                return "rate out of bounds"
            subtotal += Fraction(n * base, 10000)
        elif op == 2:
            if not 0 <= n <= 1000000:
                return "scale out of bounds"
            product *= Fraction(n, 10000)
        elif op == 3:
            minimum = max(minimum, n)
        else:
            maximum = min(maximum, n)
    if minimum > maximum:
        return "incompatible bounds from rule0 and rule1"
    return max(minimum, min(maximum, subtotal * product // 1))


def main():
    rows = list(cases())
    vectors = "".join(f"{n} {a} {b} {len(ts)}" + "".join(f" {op} {amount}" for op, amount in ts)
                      + "\n" for n, a, b, ts in rows)
    actual = subprocess.run([sys.argv[1]], input=vectors, text=True, capture_output=True, check=True).stdout.splitlines()
    for inputs, response in zip(rows, actual, strict=True):
        expected = answer(*inputs)
        if response != str(expected) and not (isinstance(expected, str) and expected in response):
            raise AssertionError((inputs, expected, response))
    print(f"{len(rows)} exact arithmetic comparisons passed")


if __name__ == "__main__":
    main()
