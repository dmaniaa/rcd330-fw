[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/carlife_daemon/README.md) · [RCD 780 Baseline](../../../diff-5624vs780/services/carlife_daemon/README.md)

# `opt/carlife_daemon` — Baidu CarLife Daemon (`5532` / `5.7.9.2`)

- **Target binary**: `opt/carlife_daemon` (`285,928` B, `0` B file delta vs. `5624`, `.text −60` B, `.rodata 0` B, ARMv7-A ELF)
- **Decompilation results**. Ghidra wrote `1,098` functions out of `1,295` total. The total includes `197` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw` & RCD 780 (`8.5.9.7`)

- Already formats unknown MD message types in hex (`"Unknown Message type(%x) received from MD "`) like RCD 780 (vs. `%d` in `5624_vw`), but lacks RCD 780's later ALSA music `std::deque` drain on stop (`"Music audio buffer is not empty. Empty the buffer!!"`).
