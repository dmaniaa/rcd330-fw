[← Decompiled Firmware Index](../../README.md)

# `opt/tools/vmf_rcv` — VMF Packet Monitor CLI Tool (`5624_vw`)

- **Target binary**: `opt/tools/vmf_rcv` (`7,555` bytes, ARMv7-A Linux ELF, SHA-256 `f271915bf25ea805dd519c52535b5d80abbed17137100d90ebc1063fbab64252`)
- **Decompilation results**. Ghidra wrote `37` functions out of `51` total. The total includes `14` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))
- **Technical references**: [ipc-and-vgw.md](../../../../ipc-and-vgw.md)

## Overview

Use this command-line debugging tool in the retail firmware to subscribe to one or more VMF group IDs and dump received packets in decimal to stdout.

### Usage
```sh
/opt/tools/vmf_rcv <dec_group1> [dec_group2 ...]
```
Connects as client `"test_receive"` (`nw_vmf_connect`), registers all specified decimal group IDs (`nw_vmf_register_msg_group`), and loops on `nw_vmf_receive`, printing `group id`, `message id`, and decimal payload bytes.

## Key Functions

- [`0x8758`](functions/0x8758.c) — `main`: hands CLI arguments to `vmf_receive_msg`.
- [`0x87bc`](functions/0x87bc.c) — `vmf_receive_msg`: parses group IDs, connects to `opt/vmf`, registers groups, and prints received VMF frames.
