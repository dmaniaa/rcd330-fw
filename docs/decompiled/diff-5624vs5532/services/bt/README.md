[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/bt/README.md) · [RCD 780 Baseline](../../../diff-5624vs780/services/bt/README.md)

# `opt/bt` — Bluetooth Stack Service (`5532` / `5.7.9.2`)

- **Target binary**: `opt/bt` (`677,216` B vs. `5624` `680,932` B, `.text −2,676` B, `.rodata −816` B, ARMv7-A ELF)
- **Decompilation results**. Ghidra wrote `1,526` functions out of `1,682` total. The total includes `156` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw` & RCD 780 (`8.5.9.7`)

- This version already includes the USB iPod / BT A2DP conflict rejection (`tm_fun_core_media_name_info`, `tm_fun_core_media_remove`, `"Same device with Ipod"`, `"Ipod removed"`) and `tm_fun_core_get_healthMonitor_moduleState` seen in RCD 780.
- This version lacks `5624_vw`'s Voicemail / MailBox feature (`SetMailBox`/`GetMailBox`, `mailbox` column in `pb.db`).
- Also lacks RCD 780's later Nov 2018 additions (`pbdl_ProcessBecameEnd` combined local+SIM completion check, `PowerFlag` disconnecting reconnect guard, and AVRCP `followmodeflag`/`chgroot` guard).
