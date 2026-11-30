[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/carplay_App/README.md) · [RCD 780 Baseline](../../../diff-5624vs780/services/carplay_App/README.md)

# `opt/carplay_App` — Apple CarPlay Application Service (`5532` / `5.7.9.2`)

- **Target binary**: `opt/carplay_App` (`120,060` B vs. `5624` `116,508` B, `.text +1,272` B, `.rodata +696` B, ARMv7-A ELF)
- **Decompiled**: `228` written / `305` total / `77` external / `0` failed in [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw` & RCD 780 (`8.5.9.7`)

- Already includes RCD 780's nested video screen-borrow reference count (`i_ScreenBorrowCmdNestCnt`) and Bluetooth-ready Siri/Phone VMF handler (`HandleVmfMsgFromBT`), which are absent from `5624_vw`.
- Very close to RCD 780 (`120,060` B each, `228` functions each), differing primarily by omitting RCD 780's `"ignore CMD_HMI_PAUSE cmd while media not playing yet"` guard (`−1` line in `CPA_Interface.c`, `−7` lines in `CPA_StateMachine.c`).
