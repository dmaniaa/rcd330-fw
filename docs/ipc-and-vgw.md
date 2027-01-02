# IPC (`opt/vmf`) & Vehicle Gateway (`opt/vgw`) Protocol

All infotainment services use the Visteon Message Framework (**VMF**) daemon (`opt/vmf`) through `libvmf_client.so`. They can also use `libvmf_trace.so`. Vehicle CAN traffic never reaches Linux directly. It passes through the **Renesas RH850 VIP MCU** over SPI IPCL (`libHAL.so.1.0.0`, `/dev/spidev0.0` + `/dev/v850srq` + GPIO 83). The SPI IPCL connection ends at `opt/vgw`.

---

## 1. VMF Wire Framing (`VBaseProxy::PackMsg` @ [`0x5fe68`](decompiled/5624/hmi/functions/0x5fe68.c))

Every VMF packet starts with a fixed **26-byte (`0x1A`) header** followed immediately by payload bytes (up to `0x4B4` payload bytes in a `0x4D0`-byte buffer):

| Offset | Size | Type | Value / Meaning |
|---:|---:|---|---|
| `0x00` | 1 | `uint8_t` | `0x02` (constant frame start byte) |
| `0x01..0x13` | 19 | `uint8_t[19]` | Zero / internal `libvmf_client.so` routing metadata |
| `0x14` (20) | 1 | `uint8_t` | **Group ID** (e.g. `0x8F`, `0x8D`, `0x8E`, `0x7C`, `0xA2`, `0x3F`, `0x70`) |
| `0x15` (21) | 1 | `uint8_t` | **Sub / Event ID** (command/notification code within group) |
| `0x16..0x17` | 2 | `uint16_t` | Zero / reserved |
| `0x18` (24) | 2 | `uint16_t` LE | **Payload length** (`len`) |
| `0x1A` (26) | `len` | `uint8_t[]` | Payload buffer |

Inside `opt/hmi`, `VBaseProxy::PackMsg` ([`0x5fe68`](decompiled/5624/hmi/functions/0x5fe68.c)) accepts an internal 4-byte prefix `[grp, sub, len_hi, len_lo]` followed by `len` payload bytes, converts the big-endian length `(buf[2] << 8) | buf[3]` into little-endian `*(uint16_t*)(pkt + 0x18)`, copies `buf + 4` to `pkt + 0x1a`, and transmits via `VmfThread::send` ([`0x606e8`](decompiled/5624/hmi/functions/0x606e8.c) -> `nw_vmf_send`).

Stock quirks found while recreating `src/hmi/service/vmf/` and `src/hmi/service/utility/vbaseproxy.cpp`:
- `PackMsg` starts with `memset(pkt, 0, 0x4d0)`. When it rejects a buffer (NULL, under 4 bytes, length over `0x4b4`, or length not `len - 4`), `SendVmfMsg` ([`0x5ff4c`](decompiled/5624/hmi/functions/0x5ff4c.c)) still sends that all-zero packet, and `nw_vmf_send` forwards it as a basic packet to group `0`. The recreation does not send it.
- `VmfThread::run` (`0x60688`, not in the decompiled set) loops on `nw_vmf_receive(handle, buf, 0x1008)` into a zeroed `0x1008`-byte stack buffer and dispatches only when the return value is `> 0`. The third argument is the buffer size (libvmf_client rejects packets with `len + 0x1a` above it), not a timeout. So received payloads can be up to `0xfee` bytes, more than the `0x4b4` TX limit.
- `VmfThread::Connect` ([`0x60428`](decompiled/5624/hmi/functions/0x60428.c)) tries `nw_vmf_connect("", 0, 0, 100, 0xfe0)` 10 times with `QThread::msleep(2)` between attempts, then `nw_vmf_register_msg_group` with all groups the proxies registered. If either step fails, `VmfThread::start` ([`0x604b8`](decompiled/5624/hmi/functions/0x604b8.c)) aborts the process via `__assert_fail`. `VmfThread` has no `Q_OBJECT`: its vtable `0x3f5958` uses the `QThread` meta-object entries.

For CLI testing on the target or inside QEMU, [`opt/tools/vmf_send`](decompiled/5624/vmf/vmf_send) and [`opt/tools/vmf_rcv`](decompiled/5624/vmf/vmf_rcv) inject and monitor decimal VMF packets (`vmf_send <dec_group> <dec_sub> [dec_byte0 ...]`).

---

## 2. `opt/vgw` VMF <-> SPI IPCL Bridge ([docs/decompiled/5624/vgw/pseudocode/](decompiled/5624/vgw/pseudocode))

`opt/vgw` registers with `opt/vmf` using `libvmf_client.so` and runs three threads:
1. **Main VMF RX Thread**: Subscribes to VMF groups **`[0x8f, 0x8d, 0x7c]`**, looks up `(vmf_grp, vmf_sub)` in a **44-entry TX routing table** ([`0x8b78`](decompiled/5624/vgw/pseudocode/functions/0x8b78.c)..[`0xa320`](decompiled/5624/vgw/pseudocode/functions/0xa320.c)), translates the header, and calls `spi_ipcl_write` in `libHAL.so.1.0.0`.
2. **SPI IPCL RX Thread**: Reads frames via `spi_ipcl_read` (`0x14880`) from the Renesas RH850 VIP MCU, maps `(ipcl_grp, ipcl_sub)` through a **36-entry RX routing table**, and publishes VMF events back onto the bus for `opt/hmi`, `opt/pwr_agent`, and `opt/diag`.
3. **Power Thread (`0x8e`)**: Dedicated fast-path forwarding `(0x8e, 0xd9) -> (0x8f, 0xfe, len=4)` power management handshakes.

### Dual-QEMU transport

The [ARM bridge](../qemu/hw/misc/rcd330_vip.c) rejects vehicle commands when the RH850 socket is closed. An `OK` reply means local acceptance. It does not confirm that the firmware applied the command.

Stock `libHAL` installs the SIGIO handler at `0x1439c`. The handler at `0x13dd4` checks all five ACK bytes (`00 05 01 23 48`). The bridge retains the outgoing frame until that ACK arrives. Each SPI wait has a 250 ms watchdog. After a timeout, the next service request starts a new data exchange. The automatic boot sequence waits for the first successful exchange.

PQ coding also requires `PA_INFO_HOST_START_COMPLETE` (IPCL `01:03`, command `04`). The bridge waits for its ACK before sending automatic PQ coding. On 5624, `pa_host_start_complete` at `0x14ee8` sets bit 1 at `0xFEDEA22F`. The EOL coding handler at `0x25a68` checks this bit through `0x149f2`. The home screen can appear before the flag changes. The earlier CarIf request `0C:01 57` does not set the flag.

The [RH850 bridge](../qemu/hw/rh850/f1l_csih_dmac.c) sends one CAN frame per guest millisecond. It retries the oldest frame when the RSCAN FIFO is full. It warns if all 320 pending slots fill. The [UART model](../qemu/hw/rh850/f1l_periph.c) holds each byte until the firmware reads LURDR at channel offset `0x26` (5624 ISR helper `0x1a77a`). The EOL parser at `0x26110` checks frame length and checksum.

### PSS health checks on 5624

The PSS service requests a 4 KiB VMF worker stack at `0x9854`. OSAL passes the stack size to pthreads at `0x15b88`. In the previous Zig ARM build, inlining the flash erase buffer made `shim_open_impl` use 4,384 bytes and `ioctl` use 4,200 bytes. A guest trace showed SIGSEGV in `strncmp` with the stack pointer inside the guard page. The [HAL shim](../tools/arm_hal_shim/hal_gpio_shim.c) now keeps the erase buffer in read-only storage.

The `pwr_agent` client table at `0x1b630` identifies client 2 as `./pss` (VMF group `0x8c`). PSS handles the `0xd9` health request at `0x9a78`. After ten missed responses, `pa_app_health_monitor_periodic_handler` (`0xcdcc`) sends `02 <counter> 03 <state>` through VMF `0x8f:03`. In a failed boot, CAN transmission stopped after this report while the SPI link continued to exchange ACKs. Check the guest process list for a defunct `pss` if the serial log reports `pwr client 2 didn't response 10 times`.

### SPI IPCL Frame Wire Format (`libHAL.so.1.0.0`)
Each VIP -> SoC IPCL frame transferred over `/dev/spidev0.0` (with chip-select / handshake on GPIO 83 and interrupt notifications on `/dev/v850srq`) has the structure:
```text
[total_hi, total_lo, sub_len_hi, sub_len_lo, ipcl_grp, ipcl_sub, payload[0..plen-1], crc16_hi, crc16_lo]
```
where `sub_len = 4 + plen`, `total = 2 + sub_len + 2 = 8 + plen`, and `crc16` is CRC-16/CCITT-FALSE (`init = 0xFFFF`, `poly = 0x1021`) over the preceding `6 + plen` bytes.

---

## 3. Complete VMF Group ID & Inter-Service Routing Matrix

Derived from `VBaseProxy::RegisterVmfGroup` ([`0x5fdd4`](decompiled/5624/hmi/functions/0x5fdd4.c)) and `VBaseProxy::SendVmfMsg` ([`0x5ff4c`](decompiled/5624/hmi/functions/0x5ff4c.c)) across all 18 `opt/hmi` subsystem proxies and peer services:

| VMF Group (Hex / Dec) | Direction | Producer -> Consumer | Purpose |
|---|---|---|---|
| `0x0B` (`11`) | `HMI -> pwr_agent` | `VPowerProxy` -> `opt/pwr_agent` | HMI power state acknowledgments, backlight, user power requests |
| `0x0C` (`12`), `0x0D` (`13`), `0x0E` (`14`) | `pwr_agent -> HMI` | `opt/pwr_agent` -> `VPowerProxy` | Power mode notifications, `PA_OUT_DEV_STS` (`0x0C:0x04` `CL_S`/`CL_15`), `PA_OUT_STARTUP_INFO` (`0x0C:0x0E`), `PA_OUT_HOST_STATUS` (`0x0C:0x0F`, AllGo/MirrorLink ready) |
| `0x10` (`16`) | `vgw -> pwr_agent` | `opt/vgw` -> `opt/pwr_agent` | VIP power state (`0x10:0x01`), clamp status (`0x10:0x03`), network RTC (`0x10:0x06`) |
| `0x1E` (`30`), `0x22` (`34`) | `HMI -> bt` | `VBTProxy` -> `opt/bt` | Bluetooth dial, answer/hangup, pairing, phonebook sync, A2DP transport commands |
| `0x1F` (`31`), `0x20` (`32`), `0x26` (`38`), `0x27` (`39`) | `bt -> HMI` | `opt/bt` -> `VBTProxy`, `VMediaProxy`, `VAndroidAutoProxy` | Bluetooth connection state, HFP call status, phonebook/call logs, A2DP metadata |
| `0x28` (`40`), `0x29` (`41`) | `HMI -> media` | `VMediaProxy` -> `opt/media` | Media play/pause/seek/folder browse/source selection commands |
| `0x2A` (`42`) | `media -> HMI` | `opt/media` -> `VMediaProxy` | Media track metadata, playback progress, USB/SD/AUX device status |
| `0x3C` (`60`), `0x3E` (`62`), `0x47` (`71`) | `HMI -> audio_proc` | `VAudioProxy`, `VMirrorLinkProxy` -> `opt/audio_proc` | Audio channel switch, volume/mute request, bass/mid/treble EQ, fader/balance |
| `0x3D` (`61`), `0x3F` (`63`), `0x45` (`69`) | `audio_proc -> HMI` | `opt/audio_proc` -> `VAudioProxy`, `VCarLifeProxy`, `VMirrorLinkProxy` | Primary volume status (`0x3F:0x00`), mute status, active audio focus/channel grant |
| `0x6E` (`110`), `0x74` (`116`) | `vgw/pwr -> HMI` | `opt/vgw`, `opt/pwr_agent` -> `VPowerProxy` | VIP audio mode status (`0x74:0x01`), power/wake notifications |
| `0x6F` (`111`) | `vgw -> HMI` | `opt/vgw` -> `VAMFMProxy`, `VServiceProxy` | AM/FM tuner status (`0x3d`/`0x3e`, freq + RDS PS), `0x48`-byte preset matrix (`0x3f`), station list (`0x40`), seek mode (`0x43`), band limits (`0x44`) (see §5) |
| `0x70` (`112`), `0x7B` (`123`), `0xA2` (`162`) | `vgw -> HMI` | `opt/vgw` -> `VBAPProxy`, `VSystemTimeCalendarProxy` | CAN/BAP vehicle telemetry (speed, RPM, exterior temp, reverse gear, doors, OPS, MFA, climate) |
| `0x71` (`113`) | `HMI -> services` | `VSubsystemProxy`, `VMediaProxy` -> services | Current tuner band (`0x71:0x09`) & audio source (`0x71:0x0A`) broadcast |
| `0x72` (`114`) / `0x8C` (`140`) | `pss <-> HMI` | `opt/pss` <-> `VPSSProxy`, `VAppConnectProxy` | Read/write persistent `/pss1` & `/pss2` blocks (`0x8C` request, `0x72` response) |
| `0x73` (`115`), `0xA1` (`161`) / `0xA0` (`160`) | `diag <-> HMI` | `opt/diag`, `opt/diag_eol` <-> `VDiagProxy`, `VBAPProxy` | UDS / EOL diagnostic requests, DTC logging, coding & adaptation responses |
| `0x81` (`129`), `0xC2` (`194`), `0xC3` (`195`) | `carplay_App <-> HMI` | `opt/carplay_App` <-> `VCarPlayProxy` | Apple CarPlay screen resource requests, touch/key forwarding, audio focus, ducking |
| `0x83` (`131`), `0xC7` (`199`) | `carlife_daemon <-> HMI` | `opt/carlife_daemon` <-> `VCarLifeProxy` | Baidu CarLife session lifecycle, video/audio focus, touch forwarding |
| `0x82` (`130`), `0x8D` (`141`), `0xC8` (`200`), `0xC9` (`201`) | `connect_mgr <-> HMI` | `opt/connect_mgr` <-> `VAppConnectProxy`, `VCarPlayProxy`, `VAndroidAutoProxy`, `VCarLifeProxy`, `VMirrorLinkProxy` | USB device enumeration, HMI MirrorLink trigger (`0x82:0x01`, `opt/connect_mgr` `0xc9a0`), role switching (`usbroleswitch`), active projection protocol selection |
| `0x8E` (`142`) | `pwr_agent -> vgw` | `opt/pwr_agent` -> `opt/vgw` | Fast-path power clamp / standby handshake (`0x8E:0xD9` -> IPCL `0x8F:0xFE`) |
| `0x8F` (`143`) | `HMI/services -> vgw` | `opt/hmi`, `opt/pwr_agent`, `opt/sysupdate` -> `opt/vgw` | Outbound commands to Renesas RH850 VIP MCU over SPI IPCL (`0x8F:0x03` watchdog, `0x8F:0x19` update reset, `0x8F:0x22` tuner, `0x8F:0x24` BAP/clock, `0x8F:0x27` VIP audio, `0x8F:0x2E` USB/backlight, `0x8F:0x30` BAP extra) |
| `0xBD` (`189`) / `0xBE` (`190`) | `HMI <-> sysupdate` | `VServiceProxy` <-> `opt/sysupdate` | Software update discovery, confirmation, progress, and version validation |
| `0xC4` (`196`), `0xD2` (`210`) / `0xA4` (`164`) | `MirrorLink <-> HMI` | `libmlc_iface.so` <-> `VMirrorLinkProxy` | MirrorLink UPnP/VNC session state, app listing, drive-lock popups |
| `0xDC` (`220`) / `0xDD` (`221`) | `AAP_Application <-> HMI` | `opt/AndroidAuto/bin/AAP_Application` <-> `VAndroidAutoProxy` | Android Auto video/audio focus, touch/key input (`0xDD`), status notifications (`0xDC`) |

---

## 4. Key Verified VMF <-> SPI IPCL Messages

| Direction | VMF `(Group, Sub)` | IPCL `(Group, Sub)` | Purpose |
|---|---|---|---|
| `pwr_agent -> VIP` | `(0x8F, 0x01)` | `(0x01, 0x01)` | Initial power agent startup handshake |
| `pwr_agent -> VIP` | `(0x8F, 0x03)` | `(0x01, 0x03)` | Watchdog keepalive `[0x02, seq++, 0x01, vipEnabled]`, start complete `[0x04]`, shutdown complete `[0x05]` |
| `sysupdate -> VIP` | `(0x8F, 0x19)` | `(0x0B, 0x02)` | 1-byte status; `1` disables watchdog and hard-resets SoC |
| `audio_proc <-> VIP` | `(0x8F, 0x1F)` / `(0x50, 0x02)` | `(0x03, 0x00)` / `(0x03, 0x02)` | VIP DSP commands (`0x18` PSS read, `0x16` DSP run, `0x00` source connect, `0x01` mute, `0x02` volume, `0x17` PSS write) & ACKs (`+0x40`) |
| `diag <-> VIP` | `(0x8F, 0x21)` / `(0xA5, 0x02)` | `(0x07, 0x00)` / `(0x07, 0x01)` | UDS/KWP2000 diagnostic sync (`actionId=1` speakers, `actionId=5` Long Coding, `actionId=6` KWP info, `actionId=7` Ch 50 EngMode) |
| `HMI -> VIP` (`VAMFMProxy`) | `(0x8F, 0x22)` | `(0x05, 0x01)` | AM/FM tuner control: status, seek, scan, step, presets, auto-store, station list, band, seek mode, reset (see §5) |
| `HMI -> VIP` (`VBAPProxy`) | `(0x8F, 0x24)` | `(0x0C, 0x01)` | BAP HMI startup (`0x57` -> ACK `0x69`), BAP HMI exit (`0x72` -> ACK `0x6B`), vehicle settings, OPS/RVC popup control (`0x49`), climate, MFA reset, and cluster clock/time sync; PQ single-call `0x6F` via `LSG 0x31`; on MQB also BAP Telephone `LSG 0x28` opcodes `0x5D..0x79` (see [cluster-integration.md](cluster-integration.md)) |
| `bt -> VIP` | `(0x8F, 0x26)` | `(0x0C, 0x05)` | Direct `opt/bt` ([`0xdaa8`](decompiled/5624/services/bt/functions/0xdaa8.c)) BAP feed; enters the same VIP `IPCL 0x0C` switch as `0x0C:0x01` (MQB VIP handles `0x53`, `0x5E`, `0x5F`, `0x62`, `0x6C`, `0x6D`; see [cluster-integration.md](cluster-integration.md) §4.3) |
| `exlap -> VIP` | `(0x8F, 0x2F)` | `(0x0C, 0x07)` | EXLAP / CarIf version query (`[0x00]` -> reply on `IPCL 0x0C:0x08`) |
| `HMI <-> VIP` (`VAudioProxy` / `VPowerProxy`) | `(0x8F, 0x27)` / `(0x74, 0x01)` | `(0x08, 0x03)` / `(0x08, 0x02)` | Audio mode save/get (`0x01`/`0x02` -> `0x81`), backlight (`0x04`/`0x05`), battery voltage query (`0x13` -> `0x8B` `[0x8B, hw_state, volt_dV_hi, volt_dV_lo]` displayed as `%u.%u V` in ETM), hardware eCall mute notification (`0x90`, `0`=inactive, `1`=eCall), volume knob (`0x8C`), SWC keys (`0x83`) |
| `pwr_agent <-> VIP` | `(0x8F, 0x2B)` / `(0x10, 0x05)` | `(0x0E, 0x01)` / `(0x0E, 0x02)` | VRM platform/brand/vehicle/part-number (`0x01` -> `0x02`, 17 B) & HW part/version/serial (`0x03` -> `0x04`, 29 B) |
| `HMI -> VIP` (`VPowerProxy`) | `(0x8F, 0x2E)` | `(0x01, 0x0C)` | USB power reset, display power control |
| `Power -> VIP` | `(0x8E, 0xD9)` | `(0x8F, 0xFE)` | Power clamp / standby handshake (`len = 4`) |
| `VIP -> pwr_agent` | `(0x10, 0x01)` | `(0x01, 0x01)` | Power handshake `[1]` and power state `[3, mode, reason, acc]` (`2=STANDBY`, `3=RUN`, `6=TEMP_ON`, `7=OFF_USER`) |
| `VIP -> pwr_agent -> HMI` | `(0x10, 0x03)` -> `(0x0C, 0x04)` / `(0x0C, 0x05)` | `(0x01, 0x03)` | `[4, hw_state, volt_cV_hi, volt_cV_lo, 0, 0]` (`PA_OUT_BATT_STS`, `0x0C:0x05`); `[5, b0, b1, b2, b3]` (`PA_OUT_DEV_STS`, `0x0C:0x04`): `b0 & 3` = `m_ucACCStatus` (`CL_S`), `(b0 >> 2) & 3` = `m_ucIgnitionStatus` (`CL_15`) |
| `VIP -> pwr_agent` | `(0x10, 0x06)` | `(0x06, 0x07)` | Network RTC clock `[year-2000, month, day, hour, min, sec, fmt]` |
| `VIP -> HMI` (`VBAPProxy`) | `(0xA2, 0x00)` | `(0x06, 0x00)` | Vehicle speed (BE `uint16` in `0.01 km/h`) & RPM (BE `uint16`) |
| `VIP -> HMI` (`VBAPProxy`) | `(0xA2, 0x02)` | `(0x06, 0x03)` | PDC / APS active status flag (`VBAPProxy::GetApsActiveSts()` at `vbap+0x230`, `vipImage.bin` `0x2d6e4` `_vnim_app_send_pdc_to_host`) |
| `VIP -> HMI` (`VBAPProxy`) | `(0xA2, 0x03)` | `(0x06, 0x04)` | Clamp states `[CL_S (0/1), CL_15 (0/1), CL_50 (0/1)]` (`vipImage.bin` `0x2d29c` `_vnim_app_send_Clamp_to_host` -> `vbap+0x231..0x233`: `GetClampStateS`/`15`/`50`, read by ETM `VETMSwCarMainPage` `0x23cc20`) |
| `VIP -> HMI` (`VBAPProxy`) | `(0xA2, 0x05)` | `(0x06, 0x06)` | `[0]` PQ ambient light sensor (`0..253`, `254`=hold, `255`=fault), `[1]` PQ ext temp (`(C + 50) * 2`), `[2]` temp unit (`0`=°C/`1`=°F), `[3]` PQ temp invalid (`0`/`1`) / MQB `CL_58d` (`0..100`), `[4]` MQB `CL_58s` (`0..100`), `[5]` night mode (`0`/`1` -> CarPlay/AA/MirrorLink), `[6]` RHD (`0`/`1`) (`vipImage.bin` `0x2d554`) |
| `VIP -> HMI` (`VBAPProxy`) | `(0xA2, 0x06)` | `(0x06, 0x08)` | 38 B car/BEM info (`vipImage.bin` `0x2d360` -> `VBAPProxy` `0xb71f4`): `[0..1]` CAN language, `[2]` BEM Stage 1 low-battery warning (popup `0x6B` "Attention: 12V battery low..."), `[3]` BEM Stage 2 critical shutdown (popup `0x64` "12V battery almost drained..."), `[5]` trunk open, `[6]` reverse gear, `[7..37]` CAN/BAP stack versions (PQ `V03.70.03` / `V03.05.01`; MQB `5532` / `8.5.9.9` `V02.02.00` / `V02.00.06` @ `0x742a5` / `0xa62a5`) |
| `VIP -> HMI` (`VBAPProxy`) | `(0xA2, 0x09)` | `(0x06, 0x0C)` | Net-to-HMI status: `[1, sc_state]` (`MSG_NET2AP_HMI_SC_STATE`, `0`=Safe Code unlocked, `1`=locked), `[2, deliver]` (`MSG_NET2AP_HMI_DELIVER_STATE`), `[3, odo_b2..0]` (odometer), `[4, fl, fr, rl, rr, trunk, hood]` (doors) |
| `VIP -> HMI` (`VBAPProxy`) | `(0x70, 0x01)` | `(0x0C, 0x02)` | BAP OPS distances (`0x01..0x04`), sensor count (`0x0C`), `CarIfPopupCmd_Acknowledge` (`0x4B`), MQB temp (`0x55`), Car Menu adaptation (`0x70`, 60 B on MQB), and on MQB the cluster Telephone commands (`0x62..0x66`, `0x6C`, `0x6D`, `0x6F`, `0x71..0x73`) |
| `VIP -> HMI` (`VBAPProxy`) | `(0x34, 0x01)` | `(0x0C, 0x04)` | BAP Climatronic status |
| `VIP -> exlap` | `(0xC6, 0x00)` | `(0x0C, 0x08)` | Raw CAN vehicle telemetry from virtual LSGs `0x89`/`0x8A` to `opt/exlap` ([`0xd4e4`](decompiled/5624/services/exlap/functions/0xd4e4.c)) |
| `VIP -> bt` | `(0x1E, 0x01)` | `(0x0C, 0x06)` | Routed by `opt/vgw` to `opt/bt` ([`0x11970`](decompiled/5624/services/bt/functions/0x11970.c)), but never emitted by any decompiled PQ or MQB VIP; cluster call actions go via `0x0C:0x02` -> `VBAPProxy` instead |
| `audio_proc -> HMI` (`VAudioProxy`) | `(0x3F, 0x01)` | — | `AUDIO_AM_PRIMARY_VOLUME_STATUS` 6 B `[0x00, v_act, v_ent, v_phone, v_ring, v_sds]` (`0..30`) & `AUDIO_AM_HMI_MUTE_STATUS` 5 B `[0x04, active, ent, phone, ring]` |

---

### PQ emulator controls (5624 VW)

The emulator supplies three host notifications for explicit controls. The RH850 continues to process the physical inputs.

- `ECALL` drives P8_1 and sends `08:02 [90, state]`. The VIP updates the pin at `0x166d6` but ignores query `0x19` at `0x11aa6`.
- `SAFECODE` sends `06:0C [01, state]`. The stock HMI checks the region at `0xb9970`. CAN `0x651` carries system information.
- `REV` updates CAN `0x470` and GPIO44. With RVC coding enabled, the emulator sends `0C:02 [4B, 02, mode, flag]` as in VIP `0x2ffae`. Mode 3 opens the camera. Mode 0 closes it. The emulator has no analog video source.

`BATT` rounds the ADC count up because VIP `0x16124` and `0x1638e` truncate voltage twice. CAN `0x571` byte 0 uses 0.05 V steps above 5 V. Select **CL_S (ACC)** to test the low-voltage warning.

## 5. AM/FM Tuner Protocol (`IPCL 0x05:0x01` <-> `0x05:0x00` / `VMF 0x8F:0x22` <-> `0x6F:0x00`)

We checked the tuner behavior against these functions in `5624_vw`.

- `opt/hmi` `VAMFMProxy` ([`0xae28c`](decompiled/5624/hmi/functions/0xae28c.c))
- `VTunerData` ([`0x199278`](decompiled/5624/hmi/functions/0x199278.c))
- `VTunerMainPage` ([`0x121ad8`](decompiled/5624/hmi/functions/0x121ad8.c), [`0x12226c`](decompiled/5624/hmi/functions/0x12226c.c), [`0x1232e4`](decompiled/5624/hmi/functions/0x1232e4.c))
- `VTunerStationList` ([`0x16d160`](decompiled/5624/hmi/functions/0x16d160.c))
- Volume-permit check ([`0x4aed0`](decompiled/5624/hmi/functions/0x4aed0.c))
- RH850 `vipImage.bin` ([`0x3185e`](decompiled/5624/vip/functions/0x3185e.c), [`0x31af8`](decompiled/5624/vip/functions/0x31af8.c), [`0x32126`](decompiled/5624/vip/functions/0x32126.c), [`0x34adc`](decompiled/5624/vip/functions/0x34adc.c), [`0x366b0`](decompiled/5624/vip/functions/0x366b0.c)).

### VIP -> HMI Notifications (`IPCL 0x05:0x00` -> `VMF 0x6F:0x00`)

| Item | Total Payload Len | Layout & Semantics |
|---|---:|---|
| `0x3b` | `0x19` (`25` B) | `[0x3b, monitor[24]]` — ETM tuner monitor block ([`0x31674`](decompiled/5624/vip/functions/0x31674.c), PS stripped on EU/ROW in `VAMFMProxy`) |
| `0x3d` | `0x0f` (`15` B) | Current tuner status `[0x3d, freq_lo, freq_hi, ps[8], band, active_preset, state, 0x00]` ([`0x3185e`](decompiled/5624/vip/functions/0x3185e.c)) |
| `0x3e` | `0x02` (`2` B) | `MSG_TUNER_BAND_CHANGED` `[0x3e, 1 = FM \| 2 = AM]` (vipImage [`0x320dc`](decompiled/5624/vip/functions/0x320dc.c)). `VControlTask` [`0x3098c`](decompiled/5624/hmi/functions/0x3098c.c) switches the audio source to FM when `pData[1] == 1`, else AM. `VAMFMProxy` [`0xae28c`](decompiled/5624/hmi/functions/0xae28c.c) copies 14 bytes as if it were the `0x3d` record and sets `+0x4a` to `1` when byte 11 (status band) is `< 3`. Dual-QEMU (`qemu-system-rh850` running `vipImage.bin`) emits this exact 2-byte form. |
| `0x3f` | `0x49` (`73` B) | **Preset matrix block** (`0x48` / 72 bytes copied to `VTunerData+0x1a` by [`0x199278`](decompiled/5624/hmi/functions/0x199278.c), rendered by [`0x1232e4`](decompiled/5624/hmi/functions/0x1232e4.c)): `uint16_t` LE `[36]` = **6 sub-banks (`0..2` FM1..FM3, `3..5` AM1..AM3) × 6 words**. In each 6-word sub-bank, word `0` is unused (`0x0000`) and words `1..5` hold the 5 visible preset slots. **Empty-slot rule**: `0x1232e4`, `VTunerStorePresetPage` ([`0x179444`](decompiled/5624/hmi/functions/0x179444.c)), and `VTunerDeletePresetPage` ([`0x17a1d8`](decompiled/5624/hmi/functions/0x17a1d8.c)) format any word `< 0x2a30` (FM) or `< 20000` (AM) (`0x0000` renders `"0.0 MHz"`!). Stock VIP writes empty sentinels `> max_freq`: `0x3200` (`12800`) for FM and `0xa0ab` (`41131`) for AM ([`0x32126`](decompiled/5624/vip/functions/0x32126.c), [`0x33e56`](decompiled/5624/vip/functions/0x33e56.c), [`0x35856`](decompiled/5624/vip/functions/0x35856.c)). |
| `0x40` | `stock / RH850: 14 + 12*n` (up to `0x1b2`)<br>`legacy HLE: 2 + 12*n` | Station list `[0x40, list_band (1=FM, 2=AM), ...]` ([`0x31af8`](decompiled/5624/vip/functions/0x31af8.c), [`0xae28c`](decompiled/5624/hmi/functions/0xae28c.c), [`0x16d160`](decompiled/5624/hmi/functions/0x16d160.c)). **Stock / RH850 VIP wire format** precedes entries with a **12-byte header record** at `param_2 + 0xc` (`[active_idx, count, flags, status_byte, ..., pkt_num (1\|2)]`) followed at `param_2 + 0x18` by 12-byte station entries `[freq_lo, freq_hi, flags, ps[8], sig_or_0]` (`pkt_num=1` carries up to 35 stations; `pkt_num=2` carries overflow stations `36..60`). |
| `0x42` | `0x21` (`33` B) | `[0x42, para[32]]` — parameter block copied to `VAMFMProxy+0x17..0x36` |
| `0x43` | `2` B | `[0x43, seek_mode]` (`0x00`=all, `0x07`/`0x08` seek modes; stored in `VAMFMProxy+0x3a`) |
| `0x44` | `11` B | `[0x44, fm_min_10k_le16, fm_max_10k_le16, am_min_le16, am_max_le16, fm_step_10k, am_step]` ([`0x365d6`](decompiled/5624/vip/functions/0x365d6.c)) |

- **No RadioText (RT) Carrier in `5624_vw`**: Neither `vipImage.bin` nor `VAMFMProxy` ([`0xae28c`](decompiled/5624/hmi/functions/0xae28c.c)) has a RadioText field or IPCL message. `VTunerMainPageImpl_::UpdateStationInfo` ([`0x12226c`](decompiled/5624/hmi/functions/0x12226c.c)) writes only the **8-byte RDS PS string** (`param_1 + 0x56`, from `0x3d[3..10]`) into `m_pRadioText` when `VAppConnectProxy::GetRegionMode() != 2` (EU/ROW; region `2` puts PS in `m_pStationName`), and clears `m_pRadioText` to `""` on AM (`band >= 3`) or empty PS.
- **`0x3d` Status Byte Layout & State Machine**:
  - `freq` (`[1..2]` LE16): `10 kHz` units on FM (`band < 3`, e.g. `9580` = `95.8 MHz`), `1 kHz` units on AM (`band >= 3`, e.g. `999` = `999 kHz`).
  - `band` (`[11]`): `0..2` = `FM1..FM3`, `3..5` = `AM1..AM3`.
  - `active_preset` (`[12]` / `0x5f`): `1..5` within active sub-bank when tuned to a stored preset, `0` otherwise.
  - `state` (`[13]` / `VAMFMProxy+0x14` via [`0xaf304`](decompiled/5624/hmi/functions/0xaf304.c)):
    - `0x00`: Idle / pre-init
    - `0x01`: Tuned / running (`0x121ad8` stops seek-recovery `QTimer` when leaving `2..5` -> `1`; `0x4aed0` allows volume)
    - `0x02` / `0x03`: Seek Up / Seek Down (`0x37 00 02` / `0x37 01 02`; [`0x11d920`](decompiled/5624/hmi/functions/0x11d920.c) returns seeking=true)
    - `0x04` / `0x05`: Manual Repeat Seek Up / Down (`0x38 00 07` / `0x38 01 07`, [`0x35efc`](decompiled/5624/vip/functions/0x35efc.c))
    - `0x06` / `0x07`: Scan Up / Scan Down (`0x40 00 00` / `0x40 01 00`, [`0x11d988`](decompiled/5624/hmi/functions/0x11d988.c))
    - `0x08`: Scan dwell pause on locked station (~5 s timer before next hop, `vipImage.bin` [`0x34adc`](decompiled/5624/vip/functions/0x34adc.c))
    - `0x09`: AutoStore in progress (`0x3e 00 04`, [`0x35c98`](decompiled/5624/vip/functions/0x35c98.c); `0x16d160` drops station lists and `0x3185e` suppresses `0x3d` while `0x09`)
    - `0x0c` / `0x0d`: InitAutoStore FM / AM (`0x3f 00 00`, [`0x35de4`](decompiled/5624/vip/functions/0x35de4.c); `VAMFMProxy` [`0xae28c`](decompiled/5624/hmi/functions/0xae28c.c) **drop rule**: drops incoming `0x3d` when both cached `+0x14` and incoming `param_4[0xd]` are in `{0x0c, 0x0d}`, and preserves old `band` when state is `0x09`, `0x0c`, or `0x0d`; transitioning `0x0c`/`0x0d` -> `1` triggers `VAMFMNotifyFilter` [`0xaaad8`](decompiled/5624/hmi/functions/0xaaad8.c) to close popup `0x78` / screen `0xdd`)
    - `0x0e` / `0x0f`: Tuner sleep / off

### HMI -> VIP Commands (`IPCL 0x05:0x01`, `VAMFMProxy` [`0xad104`](decompiled/5624/hmi/functions/0xad104.c)..[`0xaf298`](decompiled/5624/hmi/functions/0xaf298.c))

| Item | Payload (`05:01`) | Operation |
|---|---|---|
| `0x30` | `30 <band>` | Switch band (`0..2` FM1..3, `3..5` AM1..3) -> `0x3e`, `0x3d`, `0x3f`, `0x40` |
| `0x31` | `31` | Refresh station list -> `0x40` |
| `0x33` / `0x34` | `33 <x> ff` / `34 <0a..0f> 00` | Sub-band / list band selection (`0x0a..0x0f` -> bands `0..5`) |
| `0x35` / `0x36` | `35 <slot 1..15> ff` / `36 <slot 1..15> ff` | Store current freq into preset / recall preset -> `0x3d` (+ `0x3f` on store) |
| `0x37` | `37 <dir\|steps<<1> 01` / `37 <00\|01> 02` / `37 <02\|03> 00` | Manual step / Seek Up|Dn / SeekStop|SeekCancel |
| `0x38` | `38 <00\|01> 07` | ManualRepeatSeekUp / Down until `0x37 02/03 00` |
| `0x3a` / `0x3b` / `0x3c` | `3a 00 00` / `3b 00 00` / `3c <band> 00` | StationlistBack / ETM monitor (`0x3b`) / GetStationList (`0x40`) |
| `0x3d` | `3d` | GetCurrentInfo -> `0x3d` |
| `0x3e` / `0x3f` | `3e <00 04\|02 00>` / `3f <00\|02> 00` | AutoStore (`OnAutoStoreCancelOpera` `3e 02 00`) / InitAutoStore (`OnInitAutoStoreCancelOpera` `3f 02 00`) -> `0x40` + `0x3f` + `0x3d` |
| `0x40` | `40 <00\|01\|04\|06> 00` | ScanUp / ScanDown / ScanStop / ScanCancel |
| `0x47` / `0x48` / `0x4e` | `47 <m> 00` / `48 <00\|07\|08> 00` / `4e 00 00` | SetSortingSTL (`0x00`/`0x09`/`0x0a`), SetSeekmode, GetSeekmode (`-> 0x43`) |
| `0x49` / `0x4a` / `0x4d` | `49 00 00` / `4a <slot 1..15> 00` / `4d <arg> <slot>` | DeletePresetAll / DeletePreset / StationlistStorePreset (`-> 0x3f`, `0x3d`) |
| `0x4b` / `0x4c` | `4b <00\|01> 00` / `4c <idx> <mode>` | StationOrPresetNext|Prev / StationlistTune (`-> 0x3d`) |
| `0x4f` / `0x50` / `0x5f` / `0x64` / `0x65` | `4f` / `50 00 00` / `5f 00 00` / `64 <32B>` / `65 <f_hi> <f_lo>` | BandLimits (`-> 0x44`), FactoryReset (`-> 0x3f`, `0x3d`), ParaSet (`-> 0x42`), SetFrequency (`-> 0x3d`) |

---

Full route tables and raw SPI reader/writer implementations are preserved in [`docs/decompiled/5624/vgw/pseudocode/functions/`](decompiled/5624/vgw/pseudocode/functions) and [`docs/decompiled/5624/hal_osal/libHAL/functions/0x1439c.c`](decompiled/5624/hal_osal/libHAL/functions/0x1439c.c). For the official `SW5515` (`7.4.8.2`) VMF group/event catalog (`619` documented interfaces, including additional service groups `0x23`, `0x25`, `0xC1`, `0xCA`, `0xCB`) and `vmf_send` integration-test payloads, see [r340-analysis/ipc-vmf-and-interfaces.md](r340-analysis/ipc-vmf-and-interfaces.md) and [r340-analysis/catalogs/vmf_interfaces.tsv](r340-analysis/catalogs/vmf_interfaces.tsv).

## 6. Media protocol between `opt/media` and `VMediaProxy`

The tables list payload bytes after the VMF header in §1. Numbers with a
`0x` prefix are hexadecimal. Each named byte is one octet unless shown as
a range. Daemon device IDs are CD (0), USB (1), SD (2), and iPod (3).
The corresponding device availability bits are `0x01`, `0x02`, `0x04`,
and `0x08`. `VAudioProxy::IsCurrentMediaSource` (`0x4ae04`) pairs devices
0, 1, 2, and 3 with audio channels 3 (CD), 5 (USB), 7 (SD), and 6 (iPod).
Stock evidence: `OnBtnDropdownSourceSDClicked` (`0x3013ec`) unmounts device
2; `OnBtnDropdownSourceUSBiPodClicked` (`0x3014a4`) and
`VMediaSetup::OnBtnDropdownUsbClicked` (`0xa7000`) unmount device 1, or
device 3 while bit `0x08` is set; the receive handler logs the device 2 name
record as `m_sd_device_name` and shares one name record between the USB
stick and the iPod on the same port; device 3, channel 6, and bit `0x08`
carry the iAP state.

### HMI to media daemon

| Group:sub | Payload | Command |
|---|---|---|
| `0x28:0x00` | `0x17 0x2a 1 item` | Request a media status item |
| `0x29:0x00` | `0x01 0 0` | Eject |
| `0x29:0x00` | `0x02 0 0` | Force eject |
| `0x29:0x00` | `0x03 index context flag` | Play |
| `0x29:0x00` | `0x04 index context` | Pause |
| `0x29:0x00` | `0x04 index context release` | iPod long-release pause |
| `0x29:0x00` | `0x05 0 0` / `0x06 0 0` | Fast forward / rewind |
| `0x29:0x00` | `0x07 index 0` / `0x08 index 0` | Previous / next |
| `0x29:0x00` | `0x0b 0 0` | Load or eject |
| `0x29:0x00` | `0x0c mode index` / `0x0d mode index` | Shuffle / repeat |
| `0x29:0x00` | `0x0e device index` | Play browse selection |
| `0x29:0x00` | `0x0f a b c index` / `0x10 a b c index` | Browse shuffle / repeat |
| `0x29:0x00` | `0x11 device a b` / `0x16 device a b` | Start browse / browse back |
| `0x29:0x00` | `0x12 device row_hi row_lo type index flag` | Enter browse item |
| `0x29:0x00` | `0x13 device start_hi start_lo count` | Request a browse window, up to 20 entries |
| `0x29:0x00` | `0x19 device 0` | Unmount |
| `0x29:0x00` | `0x1a hours_hi hours_lo minutes_hi minutes_lo seconds index` | Seek |
| `0x29:0x00` | `0x20 scope` | Set whether mix and repeat include subfolders |
| `0x29:0x00` | `0x23 language` | Notify language |
| `0x29:0x00` | `0x2a 0 0 0` | USB reset |
| `0x2a:0x02` | `0x16 0x03` | iPod loading popup closed |
| `0x71:0x01` | `mode` | HMI play-mode status |
| `0x71:0x0a` | `audio_source` | Current HMI audio channel, sent after the connection request |
| `0x71:0x0d` | `status` | App connection status |

The `index` field above is the play-time sequence byte (`m_ballacheIndex`).
The daemon's Previous handler selects the previous track only when elapsed
time is below three seconds. At three seconds or later it restarts the
current track. [Daemon skip handler](decompiled/5624/services/media/functions/0x2bee4.c)
The [wire vector tests](../src/hmi/tests/test_media_cmd.cpp) cover the
[command builders](../src/hmi/control_logic/subsystem/media/media_cmd.cpp).

### Media daemon to HMI

Notifications on `0x2a:0x02` start with an item byte. Offsets below count
from that byte.

| Item | Fields |
|---|---|
| `0x00` | Device availability mask at byte 1 |
| `0x05` | Big-endian track number at bytes 1–2 and device at byte 3 |
| `0x0b` | Big-endian elapsed (position) minutes at 1–2 and seconds at 3. Big-endian total minutes at 4–5 and seconds at 6 (written by the daemon's [`media_spt_analyze_total_time`](decompiled/5624/services/media/functions/0x12c7c.c)). Playing flag, device ID, and sequence byte at 7–9. The HMI drops a reply whose total is non-zero and whose sequence byte differs from a pending `m_ballacheIndex`. |
| `0x0d` / `0x0e` | Play mode / auto mode at byte 1 and device at byte 2 |
| `0x0f` | Device at byte 1. Four big-endian lengths at 2–9 for title, album, artist, and genre. Text starts at byte 14. |
| `0x10` | Device at byte 1. Big-endian file and folder lengths at 2–5. The file name starts at byte 8 and the folder name follows it. |
| `0x11` | Browse path record of `0xa8` bytes starting at byte 1 |
| `0x12` | Little-endian device ID at 1–4, total entry count at 5–6, window start at 7–8, and entry count at 17. Records of `0xa8` bytes start at `0x29`. |
| `0x16` / `0x17` | Ready to activate / removed. Device ID at byte 1. |
| `0x1a` / `0x1b` | Error type / mount mode. Device ID and status at bytes 1–2. |
| `0x1f` | Subfolder scope at byte 1 |
| `0x23` | SD mount path (device 2). Byte 2 counts path bytes from offset 3. |
| `0x24` | Device name. Device ID at byte 1, big-endian byte count at 2–3 and name at offset 5 (up to 127 bytes). |
| `0x31` | iPod browse and seek locks at bytes 1–2 |
| `0x36` | iPod same-file flag at byte 1 |

The archive includes the [daemon reply builder](decompiled/5624/services/media/functions/0x16248.c)
and the [stock HMI receive handler](decompiled/5624/hmi/functions/0xd9360.c).
The recreated decoder bounds text reads and limits browse windows to whole
records present in the reply. Media page dispatch uses `DISPLAY_MSG` type 8.

On safe removal, a device-mask notification that clears the requested
device completes the wait with popup `0x1d`. Timeout shows `0x21`. Both
use common screen `0x00`. Toggling the subfolder checkbox sends
`AUTO_MODE_SCOPE`, then the stock PSS write to block `0x4f` (group `0x8c`,
sub `0x01`, length 8, payload `72 4f 00 00 00 00 01 v` with boolean `v`).
On `WS_RUNNING` the HMI reads block `0x4f` to restore the saved scope.

## 7. Phone and Bluetooth protocol between `opt/bt` and `VBTProxy`

`VBTProxy::Init` subscribes to `0x20`, `0x1f`, `0x27` and `0x26`.
The proxy validates and caches records, queues call and source changes to
the control task and forwards page updates as type 9 `DISPLAY_MSG` records.
The stock getter at `0xc32e0` reads call count. `0xc32d0` reads radio power.
[Stock receiver](decompiled/5624/hmi/functions/0xcb140.c) ·
[Recreated decoder](../src/hmi/control_logic/subsystem/bt/bt_state.cpp)

### Bluetooth daemon to HMI

Offsets count from the first byte after the VMF header. The decoder accepts
the following sub-IDs in groups `0x1f` and `0x20`. Byte order is little-endian
for the multi-byte fields below. Bluetooth addresses are opaque 8-byte fields.

| Sub | Payload length | Fields |
|---|---:|---|
| `02` | `0x90` | Discovery result. Services at 0, search index at 2 (0–29), address at 4, name length at `0x0f` and name at `0x10`. |
| `03`, `05`, `3c` | 1, `0x90`, `0x90` | Search ended, passkey (32-bit at 0), pairing result (32-bit at 0). |
| `06` | `0x62c` | Five paired-device slots, each `0x13c` bytes. ID at 0, address at 4, name length at `0x0c`, name at `0x0d`, services at `0x8e`. ID zero is unused. |
| `07`, `08` | `0x8c` | Profile connect and disconnect. 32-bit result at 0. Connect has active services at 6, ID at 8, name length at 9 and name at 10. Disconnect has remaining services at 8 and ID at 10. The paired table maps IDs to addresses. |
| `09`, `0a` | `0xf8`, ≥3 | Call state and mode at 1–2, number length at 4 and number at 5, call ID and count at `0x24` and `0x25`. Name slots start with a byte count at `0x30`, `0x72` and `0xb4`. State 5 is incoming, state 6 is waiting. The timer identifies a call by byte 0 and carries 16-bit seconds at 1. |
| `0b`, `0d`, `74`, `72` | `0xf3`, 1, 1, 0 | AVRCP metadata uses three 81-byte slots in title, artist, album order. Each starts with a length byte. Player flags, stream status and command completion are independent indications. |
| `15`, `16`, `3e` | ≥1, ≥1, ≥2 | Radio off/on, then readiness code (16-bit, 0 means ready). |
| `1a`, `1b`, `4c`, `4d` | 1 each | Repeat and shuffle modes (one-based on the wire), then supported-mode bitmasks. |
| `1c`, `25`, `27`, `47` | 1 each | In-band ring, signal, battery and private audio. |
| `1e`, `28` | 4 each | Elapsed and total playing time, in milliseconds. |
| `20`, `21` | `0xc84`, `0xc64` | Contacts count at 1, up to 8 rows of `0x190` from offset 4. In each row, index at 0, name at 2, number count at `0xc5`, numbers at `0xd0 + i × 0x28`. History count at 0, up to 12 rows of `0x108` from offset 4. Each row has index at 0, name at 2, number at `0xd0`. |
| `38`, `39`, `41`, `43`, `44` | 1 each, except `43` | Contact sort, ringtone, discoverability, friendly name and voice-dial state. Friendly name has result and byte count at 0–1, followed by the name. |
| `3a`, `3b` | `0x2b0`, `0x2d4` | Four favorite records of `0xac` bytes. Occupancy and slot are at 0–1, names at 2 and `0x43`, number at `0x8c`. Saved profiles have a count at 0 and up to five `0x90`-byte records from offset 4 with a LE32 ID and name. |
| `4b` | `0x10` | Remote service lookup. 32-bit result at 0, 16-bit service mask at 4 and address at 8. |
| `52`, `53`, `55`, `56`, `5c` | 8, 1, 4, ≥6, 1 | Playing UID, AVRCP state, history totals (bytes 1–3), contact total (16-bit at 4) and browse connection state. |

Groups `0x26` and `0x27` carry the short control replies. Sub-ID `03` uses
byte 0 to distinguish pairing from searching. Sub-IDs `07` and `08` mark
search stopped and started in the recreated state. AVRCP browsing also
consumes `0e` (player list), `0f` and `82` (legacy and indexed entry windows),
`2e` (32-bit total), `5b` (path), `6f` and `70` (follow mode) and `85`
(32-bit playing index). Browse windows contain six or eight `0x114`-byte
entries from offset 4. Each includes an 8-byte UID, a type at 8 and
charset and name length at 10 and 12. The legacy window begins at the
index at `0x67c`. The indexed window stores its start and count at
`0x8a4` and `0x8a8`. [Browse decoder](../src/hmi/control_logic/subsystem/bt/bt_browse.cpp)

### HMI to Bluetooth daemon

These are group `0x22` payloads, with lengths from the stock HMI senders.
The engineering catalog also lists
`0x1e:0x78` for the daemon's PIM thread and `0x1e:0x7e` and `0x1e:0x7f`
for SMS notification control. The Phone and Media routes below use `0x22`.
[Daemon dispatcher](decompiled/5624/services/bt/functions/0xb504.c) ·
[Engineering interface catalog](r340-analysis/catalogs/vmf_interfaces.tsv)

| Sub | Payload and action |
|---|---|
| `01`, `02` | `00`, radio on/off |
| `03`–`05` | Empty. Start, stop or query discovery. |
| `06`, `07` | Search index byte. Select or pair the discovered device. |
| `08` | 12 bytes. BE16 selected service, BE16 support mask, raw address. Select `0002` for HFP and `0004` for audio. Audio-picker eligibility uses paired services `& 0x0c`. |
| `0a` | Number byte count followed by the digits |
| `0c`–`0e`, `11` | Hang up, answer and reject use empty payloads. Audio transfer uses 0 for hands-free and 1 for private. |
| `0f`, `1a`, `1b` | Discoverable flag byte. SSP accept and reject are empty. |
| `12`–`19` | Empty. Play, pause, previous, next, FF press, RW press, FF release and RW release. |
| `22`, `23`, `24`, `26` | `[02,mode]` repeat, `[03,mode]` shuffle. Ringtone preview index uses one byte. Paired count and list requests are empty. |
| `25`, `29`, `4d` | Empty. Start voice dialing, swap calls, stop voice dialing. |
| `27`, `28` | History `[type,first,last]`. Contacts BE16 first, BE16 last, direction byte. |
| `2a`, `2b` | Empty. Hold and answer a waiting call or reject the waiting call. |
| `35`, `36`, `37`, `3e` | Single-byte sync, sort and ringtone options. Friendly-name byte count followed by its UTF-8 bytes. |
| `38`, `39`, `3a`, `3b` | Delete favorite by slot or all favorites. Delete profile by LE32 device ID or all other profiles. All-delete payloads are empty. |
| `3c`, `43` | Enable A2DP with `[01]`. Add a contact favorite with slot, prefixed first and last names, phone type and prefixed number. |
| `1e`, `82`, `84` | Browse root and reset use a 12-byte record with operation 3 or 5 at offset 8. A window request sends LE32 first and count. |
| `1f`, `4b`, `85` | Browse navigation uses 10 bytes `[1,UID,0]` for entry and `[0,zero UID,levels]` for ascent. Play sends the 8-byte UID. Scroll position uses a `0x146`-byte record with LE32 index and an optional entry. |

The faceplate PHONE key selects the view and can select ring audio.
On the supported steering-wheel path, VIP `0x74:0x01 [83,5e]` answers
state 5 or hangs up states 1–4. `[83,9e]` rejects state 5 or transfers
audio in states 1–2. HFP telephone-audio transitions report to the VIP
on `0x8f:0x27 [08,state]`. The separate emergency-call path reads
`0x74:0x01 [90,value]` on platform 1 in region 2 and drives popup slot
`0xa4`. Its mute blocks Play and FF/RW press. Previous and Next still
send while leaving the mute in effect. The power-handover notice uses
`0x6e:0x01` when timestamp bytes 1–4 are nonzero, ACC is on, ignition is
off and an HFP call is active. [Stock steering handler](decompiled/5624/hmi/functions/0x576b0.c) ·
[Stock power receiver](decompiled/5624/hmi/functions/0x5bab4.c)

### Sound settings and source selection (5624 VW)

The [audio proxy](../src/hmi/control_logic/subsystem/audio/vaudioproxy.cpp) registers for connection group `0x3d` and audio status group `0x3f`. The selector is the **first payload byte**, independent of the VMF sub-ID. The display task queues type 6 messages containing group, sub-ID and payload. The separate two-byte mute notification is `01 mute`.

Stock PQ and MQB captures using `/opt/tools/vmf_rcv 60 61 62 63` show the following payloads. VMF pads short requests to four bytes on the receiving side.

| Group | Payload (hex) | Meaning |
|---|---|---|
| 3c | c2 3d 02 00 | Connect tuner source 2. Removal uses c3 or c4. |
| 3d | c0 03 02 00 00 | Source connection state. Selector c1 reports the build result. |
| 3e | 02 3f 01 00 | Start maximum switch-on volume preview. Operation 00 ends it. |
| 3e | 02 3f 04 0f | Set maximum switch-on volume to 15. |
| 3e | 0e 3f 04 0a | Set bass to 10, one step above centre. |
| 3e | 15 3f 00 00 | Touch feedback tone. |
| 3f | 02 0e 00 00 | Maximum switch-on volume status, 14. |

The [portable encoder and decoders](../src/hmi/control_logic/subsystem/proxy_decoders.cpp) distinguish absolute adjustments (operation 4), relative adjustments (2 and 3), single-value settings and queries. The [queue](../src/hmi/control_logic/subsystem/audio/audio_queue.cpp) models current and previous sources for the 17 registered IDs. Phone modes 9, 14 and 17 consult the underlying source. Queue removal and tuner fallback are exercised by [host tests](../src/hmi/tests/test_audio_queue.cpp).

The [Sound scenario](../tools/tests/test_hmi_sound.py) compares all group 0x3c and 0x3e requests in order, including repeated slider values. With touch tones off, PQ sent 35 requests. Earlier PQ and MQB captures with touch tones on included 36 additional requests for selector 0x15. The recreated HMI matched each stock sequence byte-for-byte.

### System Setup persistence in 5624

The HMI requests block `0x4b` with `8c 00 00 06 72 4b 00 00 00 14`.
The `72:c9` reply contains the block, status, client tag, four-byte big-endian size and 20 data bytes.
The [receiver](decompiled/5624/hmi/functions/0x1c5a90.c) uses status 0 for success and statuses 2, 3 and 5–9 for defaults.
The recreation retries status 10 every 200 ms, up to 50 times.
The [writer](decompiled/5624/hmi/functions/0x1c3b18.c) sends `8c 01 00 1b 72 4b 00 00 00 00 14` plus 20 bytes.
The recreation preserves the client tag and unedited opaque fields. It keeps edits local until a complete successful read.
The `72:ca` acknowledgment reports failure for statuses 1, 3 and 5–9. It does not restore fields.
The display task receives message type `0x13` with group, sub-ID and payload through `0x633a4` and `0x64278`.

| Reply offset | Write offset | Field and stock behavior |
|---|---|---|
| 7 | 11 | Screen-off timer enable at display +0x35. Stock skips this byte on restore. Writes use the current setting. |
| 8 | 12 | Brightness 0–4, default 2. Restore and edits send `8f:27 07 value` to the VIP. |
| 9 | 13 | Touch tone, Boolean, default 1. |
| 10 | 14 | Clock display, Boolean, default 1. Restore and edits send `8f:27 14 value`. |
| 11 | 15 | Region 0–4 or 255. Setup object `0x1ffc10` stores the fallback at +5. Use 1 outside region mode 2. In mode 2 use 255 on platform 1 and 0 otherwise. |
| 12 | 16 | Keyboard layout, Boolean, default 1. |
| 13–14 | 17–18 | Boolean flags at setters `0xc2acc` and `0x50b80`. Both default to 1 after read failure. |
| 15–18 | 19–22 | Four BAP bytes, setters `0xb1f64`, `0xb1f74`, `0xb1f6c`, `0xb1f5c`. |
| 19–21 | 23–25 | Three bytes passed to `0x4cc40`. |
| 22–23 | 26–27 | Setup active and App-Connect flags. Stock inverts the second flag on both read and write. |
| 24–26 | 28–30 | Stock writes zeros. The recreation preserves these bytes. |

Stock treats nonzero Boolean values as true. EE sets byte 22 on entry and clears it on exit. Explicit resets also change flags 13 and 23.
A successful restore does not write block `0x4b`. Each user edit writes the current block.
Stock also calls its setters after failed reads. The recreation avoids those writes because the remaining data is unknown.

Block `0x56` holds three additional keyboard flags. In region mode 2, a successful read invokes [the setter](decompiled/5624/hmi/functions/0x5076c.c) three times.
Each call writes `8c 01 00 0a 72 56 00 00 00 00 03` and all three flags.
On server readiness (`d2:05`), the HMI requests block `0x60` and applies the cached state.
On the activation row, the HMI sends `c4:05` to stop the server. It sends `c4:04` to start the server.
The server reports disabled on `d2:03` and enabled on `d2:01`. The HMI then writes the reported value.
During startup the server requests an address on `d2:00`. Without a projection session the HMI sends `c4:08 00 00` before the write.

Block `0x60` holds one Exlap byte. Only 1 enables Exlap. Read failure selects 1.
The [normalization write](decompiled/5624/hmi/functions/0x1c4204.c) sends `8c 01 00 08 72 60 00 00 00 00 01 value`.
Stock suppresses normalization when display +0xe0 equals 1 and region mode equals 2. Phase 3f owns the remaining display-mode condition.

### Language selection and Bluetooth names on 5624 VW

Screen `0xed` stores the region in block `0x4b`. Region `0xff` selects Automatic on PQ.
Explicit regions use the same numbers as the UI language slots.
[SetLanguage](decompiled/5624/hmi/functions/0x508f0.c) updates IGDT and sends `{0x0e, 2, 1, slot}` through `0x500b8` and `0x65454`.
Group 1 refreshes the Setup labels at `0x154078` and the Tuner text.
IGDT uses VWThesis MQB Light or Regular and uses FZHT_GB18030 for Chinese glyphs.

| Slot | Locale | Media payload on `29:00` | MQB payload on `8f:24` | Keyboard index in `0x56` |
|---|---|---|---|---|
| 0 | en_US | `23 00` | `19 02` | — |
| 1 | zh_CN | `23 01` | `19 17` | — |
| 2 | pt_BR | `23 02` | `19 1a` | 1 |
| 3 | ru_RU | `23 03` | `19 10` | 2 |
| 4 | es_MX | `23 04` | `19 14` | 0 |

[Media](decompiled/5624/hmi/functions/0xd6f34.c) sends the resolved slot when it requests a language update.
PQ sends no BAP language command. MQB sends codes for slots 2–4 only in region mode 2.
In Automatic mode, [the BAP receiver](decompiled/5624/hmi/functions/0xb9970.c) checks `a2:06` byte 0 for validity 1.
In mode 2, byte 1 selects Russian for `0d`, Portuguese for `06` or `15`, Spanish for `05` or `13`, and English otherwise.
Other modes accept changes only for `02` (English) and `09` (Chinese).
An unchanged slot or invalid report causes no update. Country changes preserve region `0xff`.

Mode 2 lists English, Spanish, Portuguese and Russian. Other modes list Chinese and English.
PQ adds Automatic at the top. Selecting Spanish, Portuguese or Russian enables the corresponding keyboard immediately.
Screen `0xe9` disables the active language row. Opening the page does not write the flags.
The keyboard layout remains a separate Boolean in block `0x4b`.

At startup, [the HMI](decompiled/5624/hmi/functions/0x1c3700.c) requests the saved Bluetooth name with `8c 00 00 06 72 0b 00 00 00 28`.
A valid nonempty name goes to Bluetooth as `22:3e`, followed by a byte count and the name.
An empty or failed read also writes the default to block `0x0b` as 40 zero-padded bytes.
[The default](decompiled/5624/hmi/functions/0x1c3794.c) is `Rádio VW` for Portuguese, `Устp. VW` for Russian and `VW Radio` otherwise.
The Russian label uses a Latin `p`. Platform subtype 1 uses `Skoda Radio`.

The [language callback](decompiled/5624/hmi/functions/0x167884.c) uses the reported Bluetooth name length, normally 128, and updates block `0x0b`.
The Chinese callback skips this operation. The recreation preserves custom names without rewriting them.
It zero-fills the 128-byte field because the stock sender copies at most 60 bytes into a shorter buffer.

MQB [Diag_Provide_Coding](decompiled/5624/services/diag/functions/0x13660.c) sends `a1:0e a0 1e brand`.
[The diagnostic receiver](decompiled/5624/hmi/functions/0x1fe10c.c) clears block `0x0b` before it attempts to install the boot logo.
The recreation returns the observed QEMU failure response `a0 1e 00 01 01` without attempting a flash write.
This coding message can clear a restored name independently of a factory reset.

### Factory settings on screen EB

The [confirmation handler](decompiled/5624/hmi/functions/0x1c796c.c) closes the popup before it dispatches the selected row.
The recreation clears the pending selection first. Cancel and repeated confirmations send no reset.
The row numbers include the section headers at 0 and 2.

| Row | Confirmed command sequence for a disconnected unit |
|---|---|
| 3 Radio | Use the tuner reset at `0xaf070`. Send `8f:22 50 00 00`, then query seek mode. |
| 4 Media | Send `71:04` without payload. |
| 5 Sound | Send `3e:00 16 00`, then enable touch tone in block `0x4b`. |
| 6 System | Enable Exlap with `c4:04`. Restore clock display, region, keyboard and brightness. Clear block `0x56` in region mode 2. |
| 7 Phone | Send `71:07`, set reply byte 13 to 1, clear the 40-byte block `0x0b`, then send `22:3e 08` and the eight bytes of `VW Radio`. |
| 8 App-Connect | Set reply byte 23 to 0. Clear ten 72-byte preference records in block `0x5b`. Send ten empty 51-byte records to `82:09`, then enable Exlap. |

[Reset all](decompiled/5624/hmi/functions/0x31764.c) runs Radio, Media, Sound and System first.
It clears the two names before the phone command, enables Exlap and clears the preference records twice.
Region mode 2 also writes `01 01 00` to block `0x61` before the second preference reset.
The final write replaces the 64-byte vehicle ID in block `0x62`.
Use disposable emulator storage to test this sequence.
The recreation omits projection teardown, optional BAP time synchronization and some internal notifications.
A successful send does not confirm that the service saved the reset.
The recreation requires a complete block `0x4b` before it starts a reset that changes this block.
This guard prevents a partial reset after a failed read.

### Setup time and units messages

The HMI sends group `8f`, sub-ID `24`. The time payload is `0a HH MM`. The date payload is `09 YH YL MM DD` with a big-endian year.
The format payload is `48 date-format 12-hour-flag`. The date format codes are 0 for day first, 1 for month first and 2 for year first.
Unit selectors are 2 for temperature, 3 for distance and speed together, 4 for pressure, 5 for volume and 6 for consumption.
Group `70`, sub-ID `01` returns the date, time and format under selectors `0d`, `0e` and `0f`. Unit replies use selectors `16` through `1a`.
The [host vectors](../src/hmi/tests/test_time.cpp) check calendar command bytes. The live editor tests compare six unit requests and ten calendar requests.

### Car adaptation delivery

The stock [diagnostic receiver](decompiled/5624/hmi/functions/0x1fe10c.c) passes A1:0F directly to [the adaptation decoder](decompiled/5624/hmi/functions/0x1fd628.c).
It checks screens 17 and EE separately after decoding. The [BAP receiver](decompiled/5624/hmi/functions/0xb9970.c) checks 70:01 selector 70, skips one byte, calls the same decoder and emits the parameterless signal at 0x3afd70.

The last byte read is at offset 0x2F. A complete decode needs at least 48 bytes after any selector.
Byte 2 bits 0 through 3 go to separate diagnostic object offsets 0x14, 0x2E, 0x48 and 0x62.
Time and Units use bit 0 of payload offsets 0x14 and 0x17. The 24-byte Setup fixture covers these two fields only.
The stock decoder checks the pointer but takes no length argument. The receiver must validate the length before calling it.

For 70:01 selector 0A, the payload is `0A index status detail`. The [receiver](decompiled/5624/hmi/functions/0xb9970.c) requires four bytes and an index below 0x91.
The [getter](decompiled/5624/hmi/functions/0xb691c.c) returns the two bytes at `VBAPProxy + 0x2D4 + 2 * index`.
The [Vehicle settings reader](decompiled/5624/hmi/functions/0x2ead24.c) copies indices 2E, 2D, 7B and 81 to offsets E1, E3, E5 and E7 respectively when their branches apply.
The [parking callback](decompiled/5624/hmi/functions/0x2eb900.c) tests those four status bytes separately from diagnostic coding.

#### MQB full-system trace with the 5532 VIP

The [Car test](../tools/tests/test_hmi_car.py) records `EVT CAR` at IPCL 0C:02 and reads VMF 70:01 independently.
The [stock dispatch](decompiled/5624/hmi/functions/0xb9970.c) reads big-endian fields. Offsets and minimum lengths include the selector.
The minimum covers the reads in this dispatch only.

| Selector | Minimum bytes | Stock fields | Observed result |
|---|---:|---|---|
| 53 | 7 | Range at 1–2, second word at 3–4, flags at 5–6 | `53 02 80 00 00 00 00` displayed 640 km |
| 55 | 5 | Temperature at 1–2, unit at 3, validity at 4 | `55 01 18 00 01` displayed 28.0°C |
| 56 | 19 | Consumption at 1–2, distance at 7–10, minutes at 11–14, speed at 15–16 | `CAR_TRIP 0 1250 95 780 64` displayed 125 km, 1:35 h, 78 km/h and 6.4 l/100km |

The 56 packet had 22 bytes. The last three bytes were `01 01 01` on both IPCL and VMF.
For the transport control `HOSTCMD 0c 01 23 01`, the VIP returned `30 01`. The VMF receiver printed `30 01 00 00`.
The two extra zeros belong to the receiver output. The transport control does not prove that the HMI sent a command.

The separate fresh boot reported `0A index 00 00` for all four parking indices. The earlier menu run did not capture those initial reports.

Selectors 1B and 1D need five bytes. Byte 1 is the status and byte 2 is the unit.
The unsigned big-endian word at offset 3 gives hundreds of distance units.
Selectors 1C and 1E need four bytes. Byte 1 is the status and the word at offset 2 gives days.
The simulator returned `1B 02 00 00 78`, `1C 02 01 2C`, `1D 02 00 00 F0` and `1E 02 02 58` for 12000, 300, 24000 and 600 respectively.
Selectors 57 and 58 use the same 19-byte layout as 56 and update separate memories.

#### Car display notifications

The [BAP receiver](decompiled/5624/hmi/functions/0xb9970.c) calls [0x640D0](decompiled/5624/hmi/functions/0x640d0.c) with the original group, sub-ID, payload and length.
This sender sets display type 10. The length includes two bytes for the group and sub-ID and saturates at 0xFFF.
The [display slot](decompiled/5624/hmi/functions/0x64d74.c) handles the queued message.

Selector 70 also emits [signal 0x1F](decompiled/5624/hmi/functions/0x3afd70.c) without a payload.
[Display initialization](decompiled/5624/hmi/functions/0x65238.c) connects `SigForceShowCarSetuppage()` to `OnForceShowCarSetupPage()` with a queued connection.
[Qt method 0x4E](decompiled/5624/hmi/functions/0x3afd84.c) calls [0x66138](decompiled/5624/hmi/functions/0x66138.c), which refreshes 17 only if the page exists.
The [ten boot queries](decompiled/5624/hmi/functions/0xb70b0.c) use the existing order `40 5C 58 59 5A 5B 3C 3D 3E 3F`.

[Startup](decompiled/5624/hmi/functions/0xb2270.c) sends `57` on 8F:24.
[Shutdown](decompiled/5624/hmi/functions/0xb2310.c) sends `72` on the same route.
The [control timer](decompiled/5624/hmi/functions/0x35624.c) repeats the request every 200 ms until 70:01 reports selector `69` or `6B`.
[Network startup](decompiled/5624/hmi/functions/0xb9854.c) uses a separate 8F:30 request with payload `01`.

On MQB, selecting miles sends `03 01 00 00` on 8F:24. The simulator returns `17 01 00` on IPCL 0C:02.
The VMF receiver reports `17 01 00 00` on 70:01.
Selecting Fahrenheit sends `02 01 00 00`. IPCL returns `16 01` and `55 02 BA 01 01`.
VMF reports `16 01 00 00` and `55 02 BA 01 01`.
The transport control `HOSTCMD 0c 01 23 01` returns `30 01` independently of the HMI.

#### Phase 3f Car, Climate, Personalization, OPS & Power wire notes

- **MQB Personalization CAN gate (`0x16A9540A`):** In the `5532` MQB VIP (`docs/decompiled/diff-5624vs5532/vip/functions/0x518e8.c` and `0x3c7e0.c`), CAN ID `0x16A9540A` byte 3 (`bits 0..1`) controls Personalization availability and is forwarded over `IPCL 0x06:0x0C` (`[5, val]`) → `VMF 0xA2:0x09` into `VBAPProxy`.
- **Units FSG vs. Time & Date FSG (`0x70:0x01` selector `0x0A`):** `VSystemSetupMainPage::OnBtnUnitsClicked` (`0x155594`) checks FSG indices `0x49..0x4D` (not `0x45..0x48`, which belong to Time & Date) alongside `VDiagProxy` adaptation offset `0x17` bits 0–3 (`+0x1f`, `+0x38`, `+0x52`, `+0x6c`).
- **Ignition (`KL_15`) & OPS/Climate overlays (`VMF 0x0C:0x04`):** Loss of `KL_15` dismisses active OPS (`0x1A`) and climate overlays and suppresses further OPS activation until ignition is restored.
- **`VPowerProxy` `pwr_agent` query commands (`VMF 0x0B:0x03`, `0x59f34..0x5a1bc`):** `opt/hmi` queries `pwr_agent` for current power/VRM/coding/feature states during `HandleModeChange()` and `WS_RUNNING` via 6 dedicated `0x0B:0x03` builders. In `src/hmi/`, the `0x0C:0x0D` coding broadcast at `WS_RUNNING` is intentionally omitted (`DEVIATION`) to avoid spurious coding-change notifications.

#### Phase 3g Popup arbitration, SafeCode, BEM/thermal & BT/Phone popup wire notes

- **Popup metadata table (`VA 0x00967a68`, 180 entries `0x00..0xB3`, stride `0x2C`) & 10-slot priority stack:** Each slot encodes priority (`+0x04`, lower value = higher priority), `allow_not_ready` (`+0x05`), `dismiss_on_higher` (`+0x08`), `wake_on_standby` (`+0x09`), `auto_ms` (`+0x0C`), `hold_ms` (`+0x10`), and `blocks_keys` (`+0x19`). `VDisplayProxy::ShowPopPage` (`0x00053d94`) / `CheckPopupToShow` (`0x00050ffc`) enforce standby wake/re-dim (`0x000512d0` → `VPowerProxy` `0x00056a00` backlight off), SafeCode region-2 lock gating (allowing only slots `0x6F`, `0x70`, `0x71`, `0xA8`), and hard-key blocking/consume (`0x00050b88`, `0x00051728`).
- **System / BEM / thermal / OPS & Climate error triggers:** Thermal warnings arrive on `VMF 0x0C:0x07` (`state == 3` → `0x69` high temp prio 20; display over-temp → `0x6D`, calling `0x00056a00` on auto-close). BEM battery low/shutdown arrives on `VMF 0xA2:0x06` (`warn1=1, warn2=0` → `0x6B` confirm prio 35; `warn2=1` → `0x64` shutdown alert prio 20, 5 s auto-close; PQ requires `KL_15 == 0`). OPS and Climate error popups (`0x66` / `0x65`) trigger from `VMF 0x70:0x01` selector `0x0A`.
- **SafeCode anti-theft wire protocol (`VMF 0xA2:0x09` & `0x72:0xC9`):** BAP `0xA2:0x09` `{1, 1}` locks SafeCode (`m_safecode_lock_state = 1`) and opens `VSystemSafecodeInputPage` (`0xE8` / slot `0xA8`) when App-Connect region mode is `2` (ROW). Persistent SafeCode PIN, remaining attempt counter, and assembly-line unlock count are read/written via PSS `0x72:0xC9` blocks `0x58`, `0x59`, and `0x5C`; `{1, 0}` unlocks and dismisses `0xDA`/`0xE8`.
- **BT / Phone / Voice popup wire notes:**
  - `VMF 0x1F:0x3D` (`0x94` bytes, remote service discovery): `status` at `+0x00`, `mode` at `+0x04` (`1` opens `0x58` `VProgressBTServReqPop`, `0` closes `0x58` and opens `0x36` `VAlertBondingServiceErrorPop` if `status != 0 && status != 0x0B`), `nameLen` at `+0x10`, `name` at `+0x11..` (copied to `m_remote_dev_name`, whereas `VProgressBTServReqPop` `0x0019d750` reads the selected-device struct `FUN_000c5974` at `VBTProxy + 0xACD8`).
  - `VMF 0x1F:0x05` (`0x90` bytes) opens external SSP confirmation `0x47` (`VBTExtReqPop`); `VMF 0x1F:0x48` opens `0x27` (`VPhoneDialFailedPop`); `0x1F:0x27`, `0x37`, `0x56`, `0x08` drive phone battery, contacts available/incomplete, and service-lost info banners (`0xC0..0xC3`); VIP PTT `0x74:0x01` `{0x83, 0x60}` with VR unsupported opens `0x8A` (`0xC7` `VVoiceDialNotSupported`); `0x1F:0x2A` `{1}` + `0x1F:0x44` `{0}` opens `0xA7` (`0xC6` `VVoiceDialError`).

#### Phase 3h Service/SWDL (`0xBD`/`0xBE`), ETM & Diag/EOL (`0xA0`/`0xA1`/`0x73`) wire notes

- **`VServiceProxy` (`opt/hmi` ↔ `opt/sysupdate`, `opt/vgw`):** Registers RX groups `{0xBE, 0x6F, 0x80}` (`0x0096c798`). TX builders in `proxy_decoders.cpp`: `0xBD:0x05` (`SendSWDownloadMode`, `0x002016f4`), **`0xBD:0x06`** (`SendSystemUpdateEntry`, verified in both `opt/hmi` `0x00201744` and `opt/sysupdate` `0x00018358`), `0xBD:0x07` (`SendReleasePackage`, `0x00201794`), `0xBD:0x08` (`SendUpdateStart`, `0x002017e4`), `0xBD:0x09` (`SendUpdateExit`, `0x00201828`), `0x8F:0x22` item `0x30` (`SendRadioMonitorType`, `0x0020186c`), and `0xC0:0x00/0x01` (`SendScreenShot`, `0x002018f4`, projection flag + path len capped at `0xFA`). RX `0xBE` payloads populate `VServiceData` SWDL info slots `0..2`, detail/abort text (`0xE2`/`0xE3`/`0xE4`), progress clear/percentage updates (via `VDisplayTask`), and `m_systeminfo_update_btn_send`.
- **`VDiagProxy` (`opt/hmi` ↔ `opt/diag`, `opt/diag_eol`):** Handles `0xA1` sub-IDs `0x01`, `0x09` (EOL touch block), `0x0A`, `0x0E..0x15`, `0x17`, `0x1A..0x1C` (coding, thresholds, region/brand, parking aid, version, MirrorLink country code, summer coding, MMI language mask, high-threshold notify, RVC byte) and `0x73` sub-IDs `0x02`/`0x03`/`0x0F` (PQ display test `0x25`), `0x13` (speakers), `0x14` (test status), `0x1A` (MQB display test `0x59` color/pattern), `0x1B`/`0x1C` (factory-reset status), and `0x1D` (BT diag screen `0x07`), responding on `0xA0:0x01` (`OnResponesToDIAG`). On MQB, `VDisplayTask::OnDiagTouchCheck` (`0x00064cf0`, `180000 ms` `m_touch_scan_timer`, `m_diag_touch_state` updated from `OnTouchEvent` `0x00065308`, and `m_eol_touch_check_pending` `0x00969970` consumed on `kDisplayMsgPower` `0x0C:0x06` in `SubsystemNotifyMsgSlot` `0x00064d74`) emits `0xA0:0x01 {0x00, 0x00, 0x7C, 0x00|0x01}`, matching stock `eol_28_exit` and `restored_setup_tap` verbatim.
- **ETM TX notes:** `VETMSwBtMainPage::Stop()` calls `VBTProxy::StopSearch()` (`0x000c0ea0`, VMF `0x22:0x04 {0x00, 0x00}`) while `m_inquiry_done == 0`; `VETMMainPage::OnBtnRestoreClicked()` sends the default `0x1A`-byte `EtmSettingData` block over `0x8F:0x22` item `0x32` (`VAMFMProxy::OnSendItem32Opera`, `0x000af200`).
