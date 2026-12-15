[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/sysupdate/README.md) · [RCD 780 Baseline](../../../diff-5624vs780/services/sysupdate/README.md)

# `opt/sysupdat` (Renamed `opt/sysupdate`) — Software Update Manager (`5532` / `5.7.9.2`)

- **Target binary**: `opt/sysupdat` (`724,208` B, `0` B file delta vs. `5624` `opt/sysupdate`, `.text −148` B, `.rodata −80` B, ARMv7-A ELF, SHA-256 `d2251f927d88181103eebe1a0f1fbb744e39f79778ed12ab7f828f9970a5e476`)
- **Decompilation results**. Ghidra wrote `2,265` functions out of `2,635` total. The total includes `370` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw` & Vendor Lock-In

- **Unsigned `"12-30-2014"` build (NO RSA-2048 `.sig` check)**: retains legacy `ReadVipImage()` 4-byte checksum and `std_plus-6.5inch-*BT_Firmware.tar` special case, unlike HAB-signed `780`/`8599` (`06-08-2017`).
- **Single code diff vs. `5624_vw`**: `HandleUsbInsertMsg` ([`0xfd14`](functions/0xfd14.c), `−168` B) omits `5624`'s `stdplus_debug_script.YFVE` auto-execution hook.
- **`rcd330plus.com` anti-reflash lock**: the vendor renamed `opt/sysupdate` → `opt/sysupdat` AND deleted `./sysupdate &` from `opt/launch.sh` (`2020-03-30`), disabling normal SD/USB software updates after flashing this package.
