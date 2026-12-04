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

Dispositions are recorded here as they are worked.
