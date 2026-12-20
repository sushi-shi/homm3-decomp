# Miles Sound System 5.0e

`orig/Mss.h` preserves the complete public 5.0e header unmodified. It comes
from the Jagged Alliance 2.5 repository at commit
`9503575b46c8587f73cdf40eeb2844f03b120d54`.

`include/Mss.h` is a byte-for-byte copy and needs no patch: the game's
sample handles are the header's own `HSAMPLE` (`struct _SAMPLE*`), which the
SoD 3.1 jump table fits in five `soundManager` members (`StopSample`,
`WaitSample`, `ModifySample`, `MemorySample`, `DigitalReport`). An earlier
patch named the record after the Dreamcast build's `ds_memsample` class,
which is that port's own sound engine, not Miles.

Source: <https://github.com/gondur/jagged-alliance-2.5/blob/9503575b46c8587f73cdf40eeb2844f03b120d54/Build/Standard%20Gaming%20Platform/Mss.h>

- Original header SHA-256: `ba5f4b3c7c08dffa61e61e5a6e0317c7a0b3ac00017e0a385da4b901efd41510`
- Active header SHA-256: `ba5f4b3c7c08dffa61e61e5a6e0317c7a0b3ac00017e0a385da4b901efd41510`
- Runtime: `build/vendor/runtime/MSS32.DLL`, version 5.0e
- Imported declarations: 31/31 exact decorated matches
- Original import library: unresolved; the retail IAT hints differ from the
  shipped DLL EAT hints
