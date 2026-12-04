# SDK macros and constants written by hand

Win32, DirectX and C runtime code in the original used the SDK's macros and
named constants: `LOWORD`/`HIWORD`/`MAKELONG`, `GET_X_LPARAM`,
`HRESULT_CODE`, `DDERR_*`/`DSERR_*`/`DPERR_*` codes, `WM_*`, `VK_*`, `MB_*`
and `MF_*` flags. Their expansions written as numbers or as bit arithmetic
are debt. A macro that replaces its own expansion usually leaves the bytes
unchanged; each change is still compared under VC6.

Measured by `homm3 debt` (row `sdk`): `wParam`/`lParam` masked or shifted by
hand, `MAKELONG` shapes in message arguments, `HRESULT` codes masked,
`0x8876xxxx`/`0x8877xxxx`/`0x8878xxxx`/`0x8000xxxx`/`0x8007xxxx` numbers,
numeric message, key and `MessageBox` arguments. `homm3 debt --sites sdk`
lists them. Owner: lane D.

## Dispositions (2026-12-04)

The tree already spelled `WM_*`, `VK_*`, `MB_*`, `DDERR_*` and `DPERR_*`
names nearly everywhere; the census found six sites.

| Site | Before | After | Build |
| --- | --- | --- | --- |
| `inputmgr.cpp` `MouseMessageHandler` | `static_cast<short>(lParam)`, `static_cast<short>(static_cast<unsigned long>(lParam) >> 16)` | `static_cast<short>(LOWORD(lParam))`, `static_cast<short>(HIWORD(lParam))` | `inputmgr` 12/12 exact |
| `wingraph.cpp` `DDError` report | `iDDErr & 0xffff` | `HRESULT_CODE(iDDErr)` | `wingraph` 18/18 exact |
| `cmbtmgr.cpp` combat setup | `CheckMenuItem(hmnuApp, 0xb798, 0)` and two more | the `EAppMenuCommand` enumerators and `MF_UNCHECKED`, as `kb.cpp` spells them | `cmbtmgr` 85/85 exact |
| `dxplay.h` `EDPlaySendError`, `EDPlayReceiveError` | `0x80070057`, `0x88770096`, `0x887700be` | kept | see below |

`dxplay.h`'s three aliases of `DPERR_INVALIDPARAMS`, `DPERR_INVALIDPLAYER`
and `DPERR_NOMESSAGES` stay, with a kept row in `config/reviews/debt.tsv`.
Probes, each built over the header's 35 game includers:

- `remote.cpp` comparing `m_hRes != DPERR_NOMESSAGES` drops the global
  `PollRemote` (0x5546b0) from 100% to 0%: its inlined receive drain changes
  shape (31 blocks against retail's 14).
- `remote.cpp`'s send-error comparisons spelled `DPERR_INVALIDPLAYER` and
  `DPERR_INVALIDPARAMS` keep `remote` at 135/135, but leave the header's
  send pair unused, and removing that pair from `dxplay.h` lowers four exact
  functions in other units to 99.96-99.98%: `heroWindowManager::DoDialog`,
  `DoDialogDraw`, `DoQuickView` (winmgr) and
  `advManager::ReceiveHeroTownData` (events). Spelling the receive value as
  `= DPERR_NOMESSAGES` in the header has the same effect. With the header
  unchanged, all four stay exact; the use sites were left on the enum.

The census also counts menu-item calls with numeric command or flag
arguments (`menu number`), which found the `cmbtmgr.cpp` site.
