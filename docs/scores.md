# Match scores

[Documentation](README.md)

How much of the original program the source reproduces. `homm3 odbuild
score --write-readme` writes the figures.

- **CUR** is the score of the current build.
- **MAX** is the best score of a function's current source. It can be higher
  than CUR, because the compiler's output for one function also depends on the
  code around it.

The [list of functions](../config/od_baseline.tsv) compares machine code with
the address fields left out and checks the functions it calls.

<!-- od-match-score:start -->

**[Simplified Chinese SoD 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) (`/Od /ZI`, July 2000)**

- Current function matches (CUR) — 13,012 / 13,070 tracked definitions, including unpaired functions and version differences in the total.
- Exact in both SoD and Complete (CUR) — 4,121 functions, including 304 identified by position alone in SoD.
- Whole executable — not identical to the original yet. Left to fix: incremental jumps 7 off; 2,563 jumps out of the original's table order; 290 breaks in code order; 62,610 bytes of original code not emitted; 62,302 bytes of code with no original counterpart; 237,144 differing bytes in placed code; 13,199 address fields in placed code reaching other targets; 1,513 differing bytes in placed data; 1,808 address fields in placed data reaching other targets; 16 differing header fields; 231 Rich header counts off; 6 import table differences; 4 differing resource payloads; section sizes 6,160 bytes off in total. Last linked 2026-12-14 (`homm3 odbuild link`, compared by `homm3 odbuild exe-diff`).

The [shared-source comparison](reference/od-structure.md) sets aside 0 reviewed version differences; 44 more match through this branch's version hunks and count below. Of the remaining functions, 34 are unpaired and 1,725 are identified by position alone. Among the 13,036 paired functions, 13,012 reached an exact match (mean MAX 99.96%).

The linked candidate against the original, each PE segment byte for byte at the same file offset (a size or position difference shifts every byte behind it), the original's no-CD edits reverted to LINK's bytes:

| Segment    |     Identical bytes | Identical |      Raw size (original / ours) |  Virtual size (original / ours) |
| :--------- | ------------------: | --------: | ------------------------------: | ------------------------------: |
| `headers`  |       3,757 / 4,096 |    91.72% |                   4,096 / 4,096 |                                 |
| `.text`    | 500,170 / 3,854,336 |    12.98% |           3,854,336 / 3,854,336 | 3,852,319 / 3,850,982 (differs) |
| `.rdata`   |   147,988 / 307,200 |    48.17% |               307,200 / 307,200 |     305,869 / 305,941 (differs) |
| `.data`    |   122,975 / 151,552 |    81.14% |               151,552 / 151,552 |     283,692 / 283,532 (differs) |
| `.idata`   |      5,015 / 12,288 |    40.81% |                 12,288 / 12,288 |       11,890 / 11,786 (differs) |
| `.rsrc`    |     30,942 / 40,960 |    75.54% |       40,960 / 45,056 (differs) |       40,841 / 41,052 (differs) |
| `.reloc`   |    28,041 / 151,552 |    18.50% |               151,552 / 151,552 |     149,365 / 149,185 (differs) |
| whole file | 838,888 / 4,521,984 |    18.55% | 4,521,984 / 4,526,080 (differs) |                                 |

<!-- od-match-score:end -->
