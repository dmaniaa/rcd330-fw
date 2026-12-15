[← 5606 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/exlap/README.md)

# `opt/exlap` — VW EXLAP Vehicle Data Server (`5606_skoda` / `7.1.2.2`)

- **Target binary**: `opt/exlap` (`750,828` B vs. `5624` `751,740` B, Δ `-912` B, ARMv7-A ELF, SHA-256 `fe6b21a6c339ab42ab5294995d3025074049768a7f6ebe3fa6e09d14dace10c9`)
- **Decompilation results**. Ghidra wrote `1,975` functions out of `2,210` total. The total includes `235` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))
- **Full comparison**: [diff-5624-vs-5606.md](../../../../diff-5624-vs-5606.md)

## Behavioral Differences vs. `5624_vw`

- Compiled with an earlier 11-character obfuscator pass (`N11sYXXXX...E` vs. `5624`'s 13-character `N13sYYXY...E`; `−488` B `.text`).
