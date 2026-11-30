[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/diag/README.md)

# `opt/diag` — Diagnostic & Coding Bridge (`5532` / `5.7.9.2`)

- **Target binary**: `opt/diag` (`70,328` B, `0` B delta vs. `5624`, `.text` 100% identical, **exact 1-byte `.rodata` diff**, ARMv7-A ELF)
- **Decompiled**: `148` written / `177` total / `29` external / `0` failed in [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw`

- **Exact 1-byte `.rodata` diff at file `0xccbc` (`VA 0x14cbc`)**: in the diagnostic dispatch table entry pointing to `Diag_Eng_Mode_Notify` ([`0xb1e8`](functions/0xb1e8.c)), the message/action ID byte is **`0x00`** in `5532` vs. **`0x18`** in `5624_vw` (leaving that Engineering Mode notification trigger unmapped).
