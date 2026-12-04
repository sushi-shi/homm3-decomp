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
| `dxplay.h` `EDPlaySendError`, `EDPlayReceiveError` | `0x80070057`, `0x88770096`, `0x887700be` | send pair: `DPERR_INVALIDPARAMS`, `DPERR_INVALIDPLAYER`; receive alias kept | see below |

`dxplay.h`'s three aliases of `DPERR_INVALIDPARAMS`, `DPERR_INVALIDPLAYER`
and `DPERR_NOMESSAGES` were first kept, with a row in
`config/reviews/debt.tsv`. Lane RF (2026-12-04) settled them, building the
header's 35 game includers:

- `remote.cpp`'s send-error comparisons spell `DPERR_INVALIDPLAYER` and
  `DPERR_INVALIDPARAMS`, and the send pair leaves `dxplay.h`. `remote` is
  identical. Removing the pair moves unchanged-token functions only
  (`army::do_attack(army*, int)` 100 -> 99.96, `oldmain`'s bytes; the
  earlier probe's winmgr and events dips are already present on the
  base tree), recorded in link-layout.md.
- The receive alias stays. Spelled `m_hRes != DPERR_NOMESSAGES`,
  `CDPlayHeroes::PollRemote` is unchanged but VC6 inlines it into the
  global `PollRemote` (0x5546b0, exact), where retail calls it out of line:
  the caller falls to 0% (real bytes, not a claim or label issue;
  `homm3 vc6 predict-inline` reports the over-inline). The enum's
  conversion is what keeps the member above VC6's single-call-site inline
  cost. `GetLastError() != DPERR_NOMESSAGES` keeps the caller exact but
  takes the member to 53.71% (its own callees stop inlining). The
  original spelling is not recovered.

The census also counts menu-item calls with numeric command or flag
arguments (`menu number`), which found the `cmbtmgr.cpp` site.
