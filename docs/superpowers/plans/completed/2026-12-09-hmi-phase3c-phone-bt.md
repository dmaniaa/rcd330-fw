# Phase 3c implementation plan — Phone and Bluetooth

Target the 5624 VW HMI with the retail `opt/bt` daemon and the existing QEMU ALPS UART peripheral. Start from the [HMI design](../../specs/2026-11-24-hmi-recreation-design.md) and the [Phase 3b Media handoffs](2026-12-07-hmi-phase3b-media.md). Keep the C++98/QtCore ABI, stock VMF byte vectors and function origin tags. Use the existing decompilation archive.

### Task 1 — Establish stock traces and screen inventory

- [x] Follow the PHONE key, Media Setup Bluetooth row and BT audio picker through stock `VPageManager::ShowPage`. Record each reachable screen, popup, key handler, layer and source file. Start with Phone Main (`0x63`), dialpad (`0x06`), Bluetooth setup (`0x5d`), incoming HFP (`0x2f` → `0xb9`), BT power handover (`0x26` → `0x8f`) and emergency call (`0xa4` → `0x7a`).
- [x] Capture stock serial traces and screenshots with disconnected, connected, incoming-call, active-call and A2DP states. Use the existing peripheral fixture's `BT CONNECT`, `BT CALL` and `BT A2DP` commands. Record which indications actually reach the retail daemon and HMI.

#### Stock evidence for handoff

| Screen | IGDT layer | Constructor | Key handler | Stock source basename |
|---|---:|---|---|---|
| `0x05` Profile selection | 13 | `0x197d90` | `0x195d34` | `vbtprofileselectionpage.cpp` |
| `0x06` Dialpad | 11 | `0x8dc7c` | `0x8affc` | `vphonemaindialpage.cpp` |
| `0x07` Discovery | 12 | `0x96ddc` | `0x94710` | `vbtsearchresultpage.cpp` |
| `0x50` BT audio picker | 2 | `0x78a80` | `0x770fc` | `vmedia_bt_setup_device_selection.cpp` |
| `0x5d` Bluetooth Setup | 2 | `0xa2b90` | `0xa0750` | `vphonesetupbluetoothsetupmainpage.cpp` |
| `0x5e` Recents | 6 | `0x10a810` | `0xff144` | `vphonecallstackpage.cpp` |
| `0x5f` Recents loading | 6 | `0x2374b8` | `0x2366d0` | `vphonecallstackupdatepage.cpp` |
| `0x60` Contacts | 5 | `0xfa0e8` | `0xf6340` | `vphonecontactpage.cpp` |
| `0x61` Contacts loading | 5 | `0x2139a8` | `0x2139a0` | `vphonecontactupdatepage.cpp` |
| `0x62` Phone entry | 0 | `0x195c90` | `0x195c84` | `vphoneentrypage.cpp` |
| `0x63` Phone Main and active call | 0 | `0x824e0` | `0x7a430` | `vphonemainpage.cpp` |
| `0x64` Edit favorites | 3 | `0x1312a0` | `0x130430` | `veditfavoritepage.cpp` |
| `0x65` Internal ringtone | 3 | `0xed600` | `0xed13c` | `vphonesetupinternalringtonepage.cpp` |
| `0x66` Phone Setup | 1 | `0x9ef9c` | `0x9d48c` | `vphonesetuppage.cpp` |
| `0x67` Paired devices | 3 | `0x12e76c` | `0x12d180` | `vpaireddevicespage.cpp` |
| `0x68` Delete profile | 3 | `0x12c0c8` | `0x12b5f8` | `vprofiledeletepage.cpp` |
| `0x69` Profile settings | 2 | `0x99d1c` | `0x99848` | `vphonesetupprofilepage.cpp` |
| `0x6a` Phone selection | 2 | `0x199e18` | `0x1993b0` | `vphonesetupselection.cpp` |
| `0x6b` SMS | 1 | `0xf3084` | `0xee44c` | `vphonesmspage.cpp` |
| `0x6c` Voice dial | 14 | `0x1cc8c4` | `0x1cc7c8` | `vphonevoicedialpage.cpp` |
| `0x7a` Emergency call (slot `0xa4`) | 26 | `0x1aed4c` | `0x1aecd0` | `vphonecallextpop.cpp` |
| `0x7f` Media call notice (slot `0x1c`) | 18 | `0x249e38` | `0x249c1c` | `vmedia_btactivecall_pop.cpp` |
| `0x8f` BT power handover (slot `0x26`) | 18 | `0x18a4fc` | `0x189734` | `vphoneactivecallhandoverpop.cpp` |
| `0x92` Phone unavailable (slot `0x29`) | 18 | `0x184ba4` | `0x18459c` | `vphonenotinstalledpop.cpp` |
| `0xb9` Incoming call (slot `0x2f`) | 23 | `0x126214` | `0x126014` | `vincomingcallpop.cpp` |
| `0xf5` BT name editor | 10 | `0x1dca68` | `0x1daa20` | `vkeypad_textspellersetup.cpp` |

Screen IDs and constructors come from `VPageManager::ShowPage`. Read the layer at `0x4536a4 + screen * 16`. Read the key-table index at `0x452769 + screen * 3` and the handler pointer at `0x452a68 + index * 12`. PHONE hard-key states `4/6/8/10` take the phone path in `0x42570`. That path checks `0xc89f8` for Phone availability and enters logical page `4` in the idle case. Phone Main opens dialpad directly. Contacts and recents choose their loading pages through `0x200730` and `0x2009f8`. Phone Setup and Media Setup both reach BT Setup. BT Setup opens discovery, paired devices and the name editor. [Stock page switch](../../../decompiled/5624/hmi/functions/0x2c34c.c) · [PHONE handler](../../../decompiled/5624/hmi/functions/0x42570.c)

Stock PQ captures are under the ignored `build/hmi/phone/` directory (`stock-pq*.ppm`, `stock-pq-serial.log`, `stock-pq-search.log`). PHONE and Setup reached `0x63` and `0x66`. The control socket reported connected, incoming, active and idle states, while the Phone Main frames for those steps stayed pixel-identical. The HMI saw initial and final idle `0x1f/0x09` records, active-call time and private-mode indications, and A2DP stream/metadata indications `0x20/0x74` and `0x20/0x0b`. This capture has no successful profile-connect record or incoming/active `0x09` transition. Use those limits when setting live assertions and cover the missing transitions with host vectors until a fixture drives them through the daemon.

### Task 2 — Port the Bluetooth proxy and VMF contracts

- [x] Trace `VBTProxy::Init` (0xbf780) and its receiver (0xcb140) against the daemon for groups `0x20`, `0x1f`, `0x27` and `0x26`. Record sub-ID, direction, length, byte order and device identity for each consumed indication and each outbound command in groups `0x22` and `0x1e`.
- [x] Add host-tested decoders and exact TX vectors for power, discovery, paired devices, A2DP/AVRCP, contacts and call state. Test truncated records, empty lists, duplicate indications and disconnect during an active call. Replace the disconnected getters in `control_logic/subsystem/bt/vbtproxy.cpp` as their backing records become available.
- [x] Route notifications through the existing control/display queues. Verify the platform-2 availability predicate at 0xc89a8 against the PSS and coding inputs.

The portable `bt_state.{h,cpp}` and `test_bt_state.cpp` are the current implementation seam. Re-run the focused decoder tests from the current checkout and confirm CMake integration before relying on them. The stock receiver forwards through control at `0x31250` and display at `0x63f28` (display message type `9`). `0xc32e0` reads call count. `0xc32d0` reads radio on/off. Carry that distinction into the existing Media Setup busy gate. Both availability checks require coding bit 0. On platform 2, `0xc89a8` also requires the PSS check and the proxy flag at `+4`, while `0xc89f8` checks proxy flags `+4` and `+5`. [Stock receiver](../../../decompiled/5624/hmi/functions/0xcb140.c) · [BT availability](../../../decompiled/5624/hmi/functions/0xc89a8.c) · [Phone availability](../../../decompiled/5624/hmi/functions/0xc89f8.c)

- Paired list `0x1f/0x06` carries five `0x13c`-byte records. Per record, ID is at `+0`, raw address at `+4` (8 bytes), name length at `+0x0c`, name at `+0x0d` and little-endian service mask at `+0x8e`. Profile connect/disconnect `0x1f/0x07` and `0x1f/0x08` use `0x8c` bytes with different field offsets. `0x1f/0x09` carries `0xf8` bytes with call ID and count at `+0x24` and `+0x25`.
- Stock power TX is `0x22/0x01` or `0x22/0x02`, both with one zero byte. Dial is `0x22/0x0a` with `[number length, number bytes]`. Hangup, answer and reject use `0x22/0x0c–0x0e` with empty payloads. Discovery start/cancel/query use `0x22/0x03–0x05` with empty payloads. Search select and pair use `0x22/0x06–0x07` with a one-byte index. [Power sender](../../../decompiled/5624/hmi/functions/0xbf9c8.c) · [Dial sender](../../../decompiled/5624/hmi/functions/0xc105c.c) · [Daemon dispatcher](../../../decompiled/5624/services/bt/functions/0xb504.c)

### Task 3 — Phone pages and call controls

- [x] Port phone main and dialpad, then each inventoried contacts, recent-calls, setup and call page under its stock source path. Register page factories, key handlers and trace tags. Exercise incoming, answer, hangup and return to the interrupted page.
- [x] Compare call-control VMF bytes to stock for touch, faceplate and supported steering-wheel actions. Test delayed call notifications and disconnect while a phone page is visible.

All Phone, Bluetooth, Keypad, and Popup pages render through the stock IGDT scene-graph definitions and recreated stock controls (replacing an initial custom `IgdtPanel` placeholder during visual-parity remediation). Incoming HFP follows `0xcb140` → `0xcb0f4` → `0xcacf4`. Use the existing page stack for popup `0x2f` and test that closing it restores the interrupted page. Ordinary HFP uses the call-interrupt state at `VPowerProxy +0x8e`. The emergency-call screen is driven by the separate eCall mute byte `+0xa4`, from VIP `0x74/0x01 [0x90,value]` under the stock region and power guards. Test those paths independently. [Incoming popup decision](../../../decompiled/5624/hmi/functions/0xcacf4.c) · [VIP power receiver](../../../decompiled/5624/hmi/functions/0x5bab4.c)

### Task 4 — Close Phase 3b Bluetooth handoffs

- [x] Populate the paired audio picker (`0x50`), handle discovery/pairing outcomes and connect the setup row on `0x53` to `0x5d`. Drive a selected device back to the overview.
- [x] Port the BT branch of media metadata, transport, repeat/shuffle and active-call suppression. Compare the BT overview and call overlay during USB playback, during A2DP playback and after hangup. Close each `TODO(phase3c)` against a stock call site.

Picker eligibility uses paired service mask `& 0x0c`. Selecting a device for A2DP sends `0x22/0x08` with 12 bytes `[00 04, BE16 support mask, raw 8-byte address]`. Stock selects source channel `8` and inserts logical page `2` after A2DP connect success with the picker open. Media Setup already calls `PushPage(0x5d)` behind its guards.

AVRCP transport sends empty payloads on `0x22/0x12–0x19`, in order play, pause, previous, next, FF press, RW press, FF release and RW release. Repeat and shuffle use `0x22/0x22` with `[02,nextRepeat]` and `[03,nextShuffle]` from the advertised masks. Metadata `0x20/0x0b` has title, artist and album in three 81-byte slots (one length byte and up to 80 data bytes per slot). Treat the empty `0x20/0x72` command-complete indication separately from stream status and AVRCP player status. Check media gating by operation against stock. Emergency-call mute blocks play and FF/RW press, while next/previous still send and skip the unmute step. [Picker connect sender](../../../decompiled/5624/hmi/functions/0xbfb44.c) · [Metadata sender](../../../decompiled/5624/services/bt/functions/0x15d1c.c) · [Stock next command](../../../decompiled/5624/hmi/functions/0xd612c.c)

QEMU replay of valid guest VMF records exercises incoming and active HFP, Answer and End Call TX, release of the incoming overlay, and late disconnect with Phone visible. The same replay restores USB channel 5 and Bluetooth audio channel 8 after hangup in the PQ fixture. Actual ALPS daemon coverage is still limited to the captured indications above. The live AVRCP test checks retail metadata. Browse operations and unsupported fixture conditions use host vectors.

### Task 5 — Regression and close-out

- [x] Add phone/BT scenarios alongside the existing media suite. Verify screen transitions and match outbound command traces. Record host-only coverage for triggers the retail emulator cannot produce.
- [x] Regenerate and check `TRACE.json`. Run the cross-build ABI gate, host tests with assets, and offline Python discovery. Run phone/BT and media live tests sequentially under PQ and MQB coding, restore the default PQ rootfs, then run tuner, boot, interactive and parity suites.
- [x] Publish verified wire layouts, screen coverage, parity results and remaining handoffs in the protocol, HMI internals and source guides. Review the phase diff before archiving the plan.

#### Close-out verification (2026-12-13)

- `src/hmi/TRACE.json`: `1478/9580` functions, `48` data addresses (`gen_trace.py --check` passed).
- Cross-build ABI gate (`./tools/build_hmi.sh`): 14/14 passed; host tests (`./tools/build_hmi.sh --host-tests`): 20/20 passed; offline Python tests: 49/49 passed (24 QEMU skipped) + `test_plan1_tar_runner.py`: 5/5 passed.
- Sequential PQ live suites (`build/hmi/hmi` SHA-256 `bfd57b737b98147fa14173b2393089cfe10e64787bc8a229d3c4408b0fc90b84`): `tools.tests.test_hmi_phone` 4/4 passed; `tools.tests.test_hmi_media` 9/9 passed (`MediaBrowseParityQemuTest` 99.97%–100.00%, `MediaMainParityQemuTest` 99.97%–100.00%, `MediaPopupsParityQemuTest` 100.00%, `MediaSetupParityQemuTest` 99.97%–100.00%).
- Sequential MQB live suites (`RCD330_CODING_PROFILE=mqb`): `tools.tests.test_hmi_phone` 4/4 passed; `tools.tests.test_hmi_media` 9/9 passed (`MediaBrowseParityQemuTest` 99.97%–100.00%, `MediaMainParityQemuTest` 100.00%, `MediaPopupsParityQemuTest` 100.00%, `MediaSetupParityQemuTest` 100.00%).
- Restored default PQ rootfs (`./tools/build_rootfs.sh --force`) and verified regression suites on the identical binary (`test_hmi_tuner` + `test_hmi_boot` + `test_hmi_interactive` + `test_hmi_parity` 27/27 passed, plus post-restore `test_hmi_boot` + `test_hmi_interactive` re-run).
- Drafted [Phase 3d Sound plan](../2026-12-13-hmi-phase3d-sound.md).

#### Visual parity remediation (2026-12-14)

- Removed the non-compliant custom `IgdtPanel`/`PhonePage` shortcut (`phonepanel.{h,cpp}`, `IgdtSetPanel`/`DrawPanel`/`IgdtUpdatePanel`) and replaced all 28 Phone/Bluetooth/Keypad/Popup screens with real stock IGDT scene-graph pages and 11 recreated stock controls (`VCallInterActiveCtrl`, `VCallStackListButtonCtrl`, `VEditFavoriteButtonCtrl`, `VIgdtEditFieldCtrl`, `VKeyPadCtrl`, `VPairedDeviceButtonCtrl`, `VPhoneContactListButtonCtrl`, `VPhoneContactListCtrl`, `VSearchResultButtonCtrl`, `VWidthVariableButtonCtrl`, `VWithAssociateCtrl`).
- `src/hmi/TRACE.json`: `1,849/9,580` functions, `48` data addresses (`gen_trace.py --check` passed).
- Cross-build ABI gate (`./tools/build_hmi.sh`): 14/14 passed; host tests with full `_ovg.bin` sweep (`./tools/build_hmi.sh --host-tests`): 20/20 passed; offline Python tests: 49/49 passed (25 QEMU skipped).
- Live PQ `tools.tests.test_hmi_phone`: 5/5 passed — unmasked 800×480 pixel parity against stock `opt/hmi`: `01_phone_main_disc` 100.00%, `02_phone_setup` 100.00%, `03_bt_setup` 100.00%, `04_bt_name_speller` 100.00%, `05_paired_devices` 100.00%, `06_phone_main_conn` 100.00%, `07_dialpad` 99.99%, `08_incoming_call_main` 100.00%, `09_active_call` 100.00%.
- Live MQB `tools.tests.test_hmi_phone` (`RCD330_CODING_PROFILE=mqb`): 5/5 passed — unmasked 800×480 pixel parity against stock `opt/hmi`: `01_phone_main_disc` 99.67%, `02_phone_setup` 100.00%, `03_bt_setup` 100.00%, `04_bt_name_speller` 100.00%, `05_paired_devices` 100.00%, `06_phone_main_conn` 99.67%, `07_dialpad` 99.99%, `08_incoming_call_main` 99.67%, `09_active_call` 99.67% (100.00% Phone body parity; 1,259 px remainder on `0x63` is the Phase 3f MQB BAP status line).
