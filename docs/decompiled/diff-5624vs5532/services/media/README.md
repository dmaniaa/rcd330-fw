[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/media/README.md) · [RCD 780 Baseline](../../../diff-5624vs780/services/media/README.md)

# `opt/media` — USB / SD / iPod Media Service (`5532` / `5.7.9.2`)

- **Target binary**: `opt/media` (`384,008` B, `0` B file delta vs. `5624`, `.text +496` B, `.rodata +28` B, ARMv7-A ELF)
- **Decompiled**: `1,157` written / `1,305` total / `148` external / `0` failed in [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw` & RCD 780 (`8.5.9.7`)

- Already incorporates RCD 780's USB iPod / Bluetooth A2DP conflict arbitration (`media_app_send_msg_to_BT` / `media_app_vmf_message_send_to_BT` replacing `5624`'s `media_app_vmf_message_send_to_spp`, sending iPod connect/remove messages to `opt/bt`).
- Differs from RCD 780 (`8.5.9.7`) in only one `−20` B call in [`0x1c828`](functions/0x1c828.c) (omits RCD 780's extra `FUN_X(3, 0, 3, 0x31)` call in the `DAT == 0x10` branch).
