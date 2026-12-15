[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/pwr_agent/README.md)

# `opt/pwr_agent` — Power & Process Supervisor (`5532` / `5.7.9.2`)

- **Target binary**: `opt/pwr_agent` (`49,296` B vs. `5624` `49,316` B, `.text −20` B, ARMv7-A ELF)
- **Decompilation results**. Ghidra wrote `227` functions out of `303` total. The total includes `76` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw`

- Single 1-call delta in [`0xafe4`](functions/0xafe4.c): after VIP time sync calls `settimeofday()`, `5532` omits `5624`'s follow-up VMF notification `FUN_00010534(0x6e, 4, 1, 0)`. All other process supervision and power-group transitions are identical to `5624_vw`.
