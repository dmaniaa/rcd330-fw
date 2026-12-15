[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/AAP_Application/README.md)

# `opt/AndroidAuto/bin/AAP_Application` — Android Auto Controller (`5532` / `5.7.9.2`)

- **Target binary**: `opt/AndroidAuto/bin/AAP_Application` (`152,576` B vs. `5624` `154,596` B, `.text −2,320` B, `.rodata −47` B, ARMv7-A ELF)
- **Decompilation results**. Ghidra wrote `199` functions out of `266` total. The total includes `67` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw`

- Built on `AAP_VERSION_5.2.3`, but represents an earlier revision than both `5624_vw` and RCD 780 (`8.5.9.7`):
  - Lacks `handleStandByMode` and `nToTimerEvent` (no standby-mode audio-focus `LOSS_TRANS`/`GAIN` or VR/Guidance stop handling).
  - Lacks `5624_vw`'s `status == 0x113` framing-error disconnect check and still uses earlier debug log strings (`"Audio FOCUS GAIN to MD !!!!!!"`, `"Audio resource NOT avail @@@@@@@@@"`).
