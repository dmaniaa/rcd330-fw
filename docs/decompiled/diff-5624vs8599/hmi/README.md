[← 8.5.9.9 Diff Index](../README.md) · [5624 Baseline](../../5624/hmi/README.md) · [RCD 780 (`8.5.9.7`) Baseline](../../diff-5624vs780/hmi/README.md)

# `opt/hmi` — Main Headunit UI Application (`8.5.9.9` CR222 Official Unpatched)

- **Target binary**: `opt/hmi` (`9,874,300` B vs. `5624` `9,832,364` B, `+41,936` B; vs. RCD 780 `8.5.9.7` `9,874,228` B, `+72` B; ARMv7-A ELF, SHA-256 `ba1f60ceafd3374dac073a22b9f8e18cbb2febd016627ac09ca9b0b8b8259238`)
- **Decompilation results**. Ghidra wrote `9,604` functions out of `10,089` total. The total includes `484` external functions. Failures: `1` (`_INIT_3` @ `0x11658`).
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))
- **Full comparison**: [diff-5624-vs-8599.md](../../../diff-5624-vs-8599.md)

## Exact Differences vs. RCD 780 (`8.5.9.7` CR222)

Across all `9,010` `.ARM.exidx` functions, **`8.5.9.9` differs in C++ code from `8.5.9.7` in exactly one 6-line bugfix inside `control_logic/subsystem/bt/vbtproxy.cpp`** (`+68` B `.text`, `0` non-relocation diffs outside `0xbf800..0xd8000`):

1. **Bluetooth Connect-Complete Popup Dismissal (`VBTProxy::RecieveVmfMsg` [`0xcbf90`](functions/0xcbf90.c) vs. `780` `0xcbf98`, `+76` B)**:
   - Adds `case 0x5f:` (`VMF(0x20, 0x5f)`, emitted by `opt/bt`'s `SendConnectCompleteVmfNotify` on BT connect completion):
     ```c
     case 0x5f:
       uVar6 = FUN_000525a8();             // VPopupManager::getInstance()
       iVar8 = FUN_00050224(uVar6, 0x57);  // IsPopup/PageActive(0x57 = vmirrorlinksetup)
       if (iVar8 == 1) {
         uVar6 = FUN_000525a8();
         FUN_00053dbc(uVar6, 0x57);        // Dismiss/Hide(0x57)
       }
       break;
     ```
   - Shifts subsequent `printlog` source line numbers in `vbtproxy.cpp` by `+6` lines (`0x13b5 → 0x13bb`, `0x171f → 0x1725`, `0x232f → 0x2335`, `0x3134 → 0x313a`), causing `-4` B immediate-encoding shrinkage in `IsPinCodeRequired` ([`0xc4348`](functions/0xc4348.c)) and `AndroidAutoConnectNotify` ([`0xca62c`](functions/0xca62c.c)).
2. **Clean Official Unpatched `.rodata` (No Aftermarket German Overlay)**:
   - Restores the stock `Português (BR)` entry at `VA 0x3d0b64`, the stock Qt `SLOT` string `1OnBtnLangBRAZILClicked(...)` at `VA 0x426254` (leaving `1OnBtnLangChineseClicked(...)` only at `VA 0x426178`), stock `img_togglelanguage_br_ovg.bin` (`2,905` unique `_ovg.bin` references vs. `2,904` in RCD 780), and `0` custom `U+FFxx` German ligature glyphs (vs. `253` in RCD 780).

## Inherited `CR222 8.5.9.x` Differences vs. `5624_vw`

Shares all official `CR222 8.5.9.7` HMI changes documented in [diff-5624vs780/hmi/README.md](../../diff-5624vs780/hmi/README.md) (shifted by `+0x44` after `0xcbf90` and `+0x48` in `.rodata` / `.data` / `.bss`):
- Software update `"Signature Error"` handling (`VUpdatePage`), Rear Traffic Alert (`VBAPProxy::onSetRTAActive`, `VCarPdcSetupPage`, OPS RTA overlays), FPA Snow/Race modes & Climate-on-FPA coordination, touchscreen Driver/Co-driver climate temperature +/- controls, `{5, 1}` PHONE+RADIO composite key, MQB `CR222` car silhouettes, and split GP/ROW App-Connect info screens.
- This version lacks `5624_vw` (`8.8.9.1`) later PQ/ROW additions (`VBTProxy::OnBTSetMailBoxCmd`, `VDiagProxy::DiagThresholdHighNotify` `case 0x1b`, and `uc_aa_limit_speed`).
