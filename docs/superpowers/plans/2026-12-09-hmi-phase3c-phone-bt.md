# Phase 3c implementation plan — Phone and Bluetooth

Target the 5624 VW HMI with the retail `opt/bt` daemon and the existing QEMU ALPS UART peripheral. Start from the [HMI design](../specs/2026-11-24-hmi-recreation-design.md) and the [Phase 3b Media handoffs](completed/2026-12-07-hmi-phase3b-media.md). Keep the C++98/QtCore ABI, stock VMF byte vectors and function origin tags. Use the existing decompilation archive.

### Task 1 — Establish stock traces and screen inventory

- [ ] Follow the PHONE key, Media Setup Bluetooth row and BT audio picker through stock `VPageManager::ShowPage`. Record each reachable screen, popup, key handler, layer and source file. Start with Phone Main (`0x63`, constructor `0x824e0`), dialpad (`0x06`, `0x8dc7c`), Bluetooth setup (`0x5d`) and active-call handoff (`pop 0xa4`).
- [ ] Capture stock serial traces and screenshots with disconnected, connected, incoming-call, active-call and A2DP states. Use the existing peripheral fixture's `BT CONNECT`, `BT CALL` and `BT A2DP` commands. Record which indications actually reach the retail daemon and HMI.

### Task 2 — Port the Bluetooth proxy and VMF contracts

- [ ] Trace `VBTProxy::Init` (0xbf780) and its receiver (0xcb140) against the daemon for groups `0x20`, `0x1f`, `0x27` and `0x26`. Record sub-ID, direction, length, byte order and device identity for each consumed indication and each outbound command in groups `0x22` and `0x1e`.
- [ ] Add host-tested decoders and exact TX vectors for power, discovery, paired devices, A2DP/AVRCP, contacts and call state. Test truncated records, empty lists, duplicate indications and disconnect during an active call. Replace the disconnected getters in `control_logic/subsystem/bt/vbtproxy.cpp` as their backing records become available.
- [ ] Route notifications through the existing control/display queues. Verify the platform-2 availability predicate at 0xc89a8 against the PSS and coding inputs.

### Task 3 — Phone pages and call controls

- [ ] Port phone main and dialpad, then each inventoried contacts, recent-calls, setup and call page under its stock source path. Register page factories, key handlers and trace tags. Exercise incoming, answer, hangup and return to the interrupted page.
- [ ] Compare call-control VMF bytes to stock for touch, faceplate and supported steering-wheel actions. Test delayed call notifications and disconnect while a phone page is visible.

### Task 4 — Close Phase 3b Bluetooth handoffs

- [ ] Populate the paired audio picker (`0x50`), handle discovery/pairing outcomes and connect the setup row on `0x53` to `0x5d`. Drive a selected device back to the overview.
- [ ] Port the BT branch of media metadata, transport, repeat/shuffle and active-call suppression. Compare the BT overview and call overlay during USB playback, during A2DP playback and after hangup. Close each `TODO(phase3c)` against a stock call site.

### Task 5 — Regression and close-out

- [ ] Add phone/BT scenarios alongside the existing media suite. Verify screen transitions and match outbound command traces. Record host-only coverage for triggers the retail emulator cannot produce.
- [ ] Regenerate and check `TRACE.json`. Run the cross-build ABI gate, host tests with assets, and offline Python discovery. Run phone/BT and media live tests sequentially under PQ and MQB coding, restore the default PQ rootfs, then run tuner, boot, interactive and parity suites.
- [ ] Publish verified wire layouts, screen coverage, parity results and remaining handoffs in the protocol, HMI internals and source guides. Review the phase diff before archiving the plan.
