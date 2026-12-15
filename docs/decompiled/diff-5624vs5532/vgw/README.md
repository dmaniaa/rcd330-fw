[← 5532 Diff Index](../README.md) · [5624 Baseline](../../5624/vgw/README.md)

# `opt/vgw` — VIP Gateway Daemon (`5532` / `5.7.9.2`)

- **Target binary**: `opt/vgw` (`23,594` B, `0` B delta vs. `5624`, ARMv7-A ELF, SHA-256 `9497f656266d12991edf1dfa16ee83d883ac6aa2d92303ca610c9dff01130f55`)
- **Decompilation results**. Ghidra wrote `117` functions out of `146` total. The total includes `29` external functions. Failures: `0`.
- **Output**: [pseudocode/functions/](pseudocode/functions) ([decompile-index.json](pseudocode/decompile-index.json))

## Behavioral Differences vs. `5624_vw`

- **None (metadata-only rebuild)**: `.text` and `.rodata` are **100% byte-identical** to `5624_vw`; only 16 bytes in `.strtab`/`.symtab` differ (`__func__.6486` in `5532` vs. `__func__.6487` in `5624`).
