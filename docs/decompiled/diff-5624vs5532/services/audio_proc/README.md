[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/audio_proc/README.md)

# `opt/audio_proc` — Audio Master & DSP Router (`5532` / `5.7.9.2`)

- **Target binary**: `opt/audio_proc` (`168,628` B vs. `5624` `168,636` B, `.text −12` B, ARMv7-A ELF)
- **Decompilation results**. Ghidra wrote `693` functions out of `833` total. The total includes `140` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw`

- In `am_vmf_msg_get_source_group` ([`0x1a95c`](functions/0x1a95c.c)), `5532` explicitly maps CarPlay sources `0x0e`, `0x0f`, `0x10`, and `0x19` to VMF group `0x61` (`CARPLAY`), shifting subsequent `audio_vmf.c` line numbers by `+7` (`0x56 → 0x5d`, `0x6d → 0x74`). Lacks RCD 780's later MirrorLink ALSA/DSP teardown 2-bit synchronization barrier.
