# RCD 330 Vehicle Profiles, Sister-Car Cross-Checks & DSP Frequency Response (EQ)

This reference maps all **26 PQ vehicle codes** (`Long Coding Byte 6 = 0x01..0x1A`), their **ODIS Engineering project identifiers**, and **VW ↔ Škoda sister-car relationships**. It also lists **decoded NXP TEF663x 7-band parametric EQ curves**, **European VW & Škoda retrofit recommendations**, and **custom-firmware cross-linking addresses** (`vipImage.bin` + `opt/hmi`).

We checked all firmware details against the Ghidra 12.2 decompilation archives in [docs/decompiled/](decompiled/README.md) (`5624_vw`, `5606_skoda`, `5532_280b`, `8599_cr222`). We also checked them against VW Group ODIS Engineering project catalogs (`xdiag.by`), Chropynská Škoda BiW line specs, SAIC-VW supplier filings, and Indian Zauba import logs.

---

## 1. How Vehicle Identity & EQ Selection Work

| Firmware Family | Car Silhouette (`OPS` / `Fader`) | DSP 7-Band PEQ Selection | Auto-Detect via CAN? |
|---|---|---|---|
| **PQ VW (`5624_vw`)** | `opt/hmi` [`0x5ad80`](decompiled/5624/hmi/functions/0x5ad80.c) → [`0x5ab8c`](decompiled/5624/hmi/functions/0x5ab8c.c) (Byte 6 `0x01..0x1A`, gated by `VAppConnectProxy::GetRegionMode()` [`0x347498`](decompiled/5624/hmi/functions/0x347498.c); default `0x13` = `VW370` Golf 7) | `vipImage.bin` [`0x40560`](decompiled/5624/vip/functions/0x40560.c) looks up `(Byte 6, Byte 4)` in 5-row table `_adsp_cfg_table_data` (`0x590d0`) → 7-slot PEQ bank (`0x58223`, [`0x406c4`](decompiled/5624/vip/functions/0x406c4.c)). **Only `Byte 6 = 0x01..0x05` have entries; everything else is flat (`7`).** | **Yes (fallback)**: if `Byte 6 == 0x00`, VIP [`0x136ac`](decompiled/5624/vip/functions/0x136ac.c) matches CAN brand/class/derivative against table `0x55318` |
| **PQ Škoda (`5606_skoda`)** | `opt/hmi` [`0x5a354`](decompiled/diff-5624vs5606/hmi/functions/0x5a354.c) (same 26 codes, default `0x13` = `SK371` Octavia III) | `vipImage.bin` [`0x40372`](decompiled/diff-5624vs5606/vip/functions/0x40372.c) → 5-slot PEQ bank (`0x57e30`, [`0x404d6`](decompiled/diff-5624vs5606/vip/functions/0x404d6.c)). **No car EQ curves exist**: slots `0`, `1`, `4` are flat passthrough; slots `2`, `3` are voice-call EQ (see §4.2). | **Yes (fallback)** (same CAN table) |
| **MQB (`5532` / `8.5.9.9`)** | `vipImage.bin` [`0x2253e`](decompiled/diff-5624vs5532/vip/functions/0x2253e.c) matches 25-byte coding **Bytes 0–2** (not Byte 6) → VRM vehicle `0x32..0x52` | **No hardcoded car table** ([`0x19a8a`](decompiled/diff-5624vs5532/vip/functions/0x19a8a.c) / [`0x19b8c`](decompiled/diff-5624vs5532/vip/functions/0x19b8c.c)). Loads one car-specific 7-band PEQ dataset from internal RH850 **DataFlash** (blocks `0x43`/`0x44`, magic `0xDAAE`, flashed via ODIS/VCP); falls back to flat if empty. | **No** (coding + DataFlash only) |

> [!NOTE]
> **Byte 5 Myth:** Legacy PQ radio `.lbl` files (RCD 310/510/Swing/Bolero) label Long Coding Byte 5 as *"Frequency Response"*. On the RCD 330, both `5624_vw` ([`0x1f48a`](decompiled/5624/vip/functions/0x1f48a.c)) and `5606_skoda` ([`0x1f402`](decompiled/diff-5624vs5606/vip/functions/0x1f402.c)) strictly reject `Byte 5 != 0x00` with NRC `0x31` and never read it. See [coding.md](coding.md) §3.1.

---

## 2. VW Group Internal Project Code Grammar

Understanding VW Group's internal project naming makes cross-matching brands and body styles systematic:

- **Brand prefix:** `VW` = Volkswagen Passenger Cars, `SK` = Škoda, `VN` = Volkswagen Nutzfahrzeuge (Commercial Vehicles).
- **1st digit (vehicle segment):** `1` = A00 city car, `2` = A0 subcompact (Polo/Fabia/Gol/Fox), `3` = A compact (Golf/Jetta/Lavida/Santana/Octavia/Rapid/Yeti), `4` = B midsize (Passat/Superb/Amarok).
- **2nd digit (platform/generation family):** e.g. `25x` = PQ25 Polo/Vento/India Rapid, `35x` = PQ35 / A-Entry (`253` in CAN), `36x` = PQ35 Mk6 Jetta/Sagitar, `37x` = MQB Golf 7 / Octavia 3, `41x` = NMS Passat / Amarok, `46x` = PQ46 Passat/CC.
- **3rd digit (body style):**
  - `0` = Hatchback / 5-door (`VW250` Polo hatch, `VW350/1` Gran Santana, `SK350/3` Rapid Spaceback, `VW310/4` Gran Lavida, `VW320/5` C-Trek, `VW230` Gol)
  - `1` = Sedan / Notchback / Liftback (`VW251` Vento/Polo Sedan, `SK251` Rapid India, `VW351/1` New Santana, `SK351/1` Rapid China, `VW321/4` Lavida, `VW321/5` New Bora, `VW361` Jetta Mk6, `VW411` Passat NMS, `VW231` Voyage)
  - `2` = Station Wagon / Estate (`VW372`, `SK372`)
  - `3` = 4-Door Coupé (`VW463` Passat CC)
  - `6` = SUV / Crossover (`SK316` Yeti, `VW326`/`SK326`)
  - `7` = Pickup / MPV / Utility (`VN417` Amarok, `VW237` Saveiro)
  - `8` = Mini-MPV / High-roof wagon (`VW218` Suran / SpaceFox)
- **Suffix after `/` (6th character in `opt/hmi` [`0x5add4`](decompiled/5624/hmi/functions/0x5add4.c)):** ODIS derivative/generation index (e.g. `VW350/0` = Golf Mk5, whereas `VW350/1` = SAIC-VW Gran Santana).
- **Asset filename region tags** ([gresfiles_catalog_5624.json](decompiled/5624/hmi/gresfiles_catalog_5624.json)): `cs` = China **SAIC-VW**, `cn` = China **FAW-VW**, `in` = India, `la` = Latin America, `me` = Mexico/NAR, `kl` = long wheelbase (*Kurz/Lang*).

---

## 3. Complete PQ Vehicle Code Table (`Byte 6 = 0x01..0x1A`)

| B6 | Hex | ODIS Code (`0x5add4`) | CAN Fingerprint (`0x55318`) | HMI Region Gate (`0x5ab8c`) | Asset Tag | Vehicle & Market | `5624_vw` EQ (`0x590d0`) | `5606_skoda` EQ (`0x58978`) |
|---:|---:|---|---|---|---|---|---|---|
| 1 | `0x01` | `VW321/4` | `M0 3-2-1` | All | `cs` | **VW Lavida** (sedan, PQ34, China SAIC-VW) | **Profile 3** (`B4 == 4`) *(same as Profile 2)* | Slot 3 *(voice EQ bug, `B4 == 4`)* |
| 2 | `0x02` | `VW310/4` | `M0 3-1-3` | All | `cs` | **VW Gran Lavida / Cross Lavida** (hatch, PQ34, SAIC-VW) | **Profile 4** (`B4 == 4`) | Slot 4 *(flat)* |
| 3 | `0x03` | `VW351/1` | — | All | *(cs)* | **VW New Santana** (sedan, A-Entry PQ25+, SAIC-VW) | **Profile 1** (`B4 != 4`) | Slot 1 *(flat)* |
| 4 | `0x04` | `VW350/1` | `M0 2-5-3` | All | *(cs)* | **VW Gran Santana** (hatch, A-Entry PQ25+, SAIC-VW) | **Profile 0** (`B4 != 4`) | Slot 0 *(flat)* |
| 5 | `0x05` | `VW411/1` | `M0 4-1-1` | All | `cs` | **VW Passat NMS** (sedan, China SAIC-VW & NAR) | **Profile 2** (`B4 == 4`) | Slot 2 *(voice EQ bug, `B4 == 4`)* |
| 6 | `0x06` | `SK350/3` | `M3 2-5-3` | `!= 2` (CN + EU/ROW) | `cs` | **Škoda Rapid Spaceback** / *Xindong* (hatch, A-Entry, SAIC-Škoda) | Flat (`7`) | Flat (`5`) |
| 7 | `0x07` | `SK316/0` | — | `== 0` (CN only) | `cs_kl` | **Škoda Yeti LWB** (SUV, PQ35, China SAIC-Škoda) | Flat (`7`) | Flat (`5`) |
| 8 | `0x08` | `VW351/2` | — | `== 0` (CN only) | `cn` | **VW Jetta A2 NF** (sedan, A-Entry PQ25+, China FAW-VW) | Flat (`7`) | Flat (`5`) |
| 9 | `0x09` | `VW321/5` | — | `== 0` (CN only) | *(cn)* | **VW New Bora** (sedan, PQ34, China FAW-VW) | Flat (`7`) | Flat (`5`) |
| 10 | `0x0A` | `VW361/0` | `M0 3-6-1` | All | — | **VW Jetta Mk6 / Sagitar NF** (sedan, PQ35, CN/RU/NAR) | Flat (`7`) | Flat (`5`) |
| 11 | `0x0B` | `VW463/0` | `M0 4-6-4` | `== 0` (CN only) | `cn` *(5606)* | **VW Passat CC / Magotan CC** (B6/B7 4-door coupé, PQ46) | Flat (`7`) | Flat (`5`) |
| 12 | `0x0C` | `VW320/5` | `M0 3-2-2` | `== 0` (CN only) | *(cn)* | **VW C-Trek / New Bora hatch** (PQ34, China FAW-VW) | Flat (`7`) | Flat (`5`) |
| 13 | `0x0D` | `VW218/0` | `M0 2-1-8` | All | `la` | **VW Suran / SpaceFox** (mini-MPV, PQ24, Latin America) | Flat (`7`) | Flat (`5`) |
| 14 | `0x0E` | `VW210/3` | `M0 2-1-9` | All | *(la)* | **VW Fox** (hatch, PQ24, Latin America / EU) | Flat (`7`) | Flat (`5`) |
| 15 | `0x0F` | `VW250/0` | `M0 2-5-0` | All | `in` | **VW Polo Mk5 (6R/6C)** (hatch, PQ25, India/CN/EU/SA) | Flat (`7`) | Flat (`5`) |
| 16 | `0x10` | `VW251/0` | `M0 2-5-1` | All | — | **VW Vento / Polo Sedan** (sedan, PQ25, India / Russia) | Flat (`7`) | Flat (`5`) |
| 17 | `0x11` | `VW361/0` | — | All | — | **VW Jetta Mk6 / Sagitar NF** *(2nd regional slot of #10)* | Flat (`7`) | Flat (`5`) |
| 18 | `0x12` | `VN417/0` | `M0 8-1-7` | All | `la` | **VW Amarok** (pickup, Latin America / Global) | Flat (`7`) | Flat (`5`) |
| 19 | `0x13` | `VW370` / `SK371` | `M0 0-0-0` | All *(default)* | `cn` / `cs` | **Default silhouette:** **VW Golf Mk7** (`5624_vw`) / **Škoda Octavia Mk3** (`5606_skoda`) | Flat (`7`) | Flat (`5`) |
| 20 | `0x14` | `SK351/1` | `M3 3-5-1` | `!= 2` (CN + EU/ROW) | `cs` | **Škoda Rapid** / *Xinrui* (sedan, A-Entry PQ25+, SAIC-Škoda) | Flat (`7`) | Flat (`5`) |
| 21 | `0x15` | `SK260/0` | `M3 2-6-0` | `!= 2` (CN + EU/ROW) | `cs` | **Škoda Fabia Mk3 (NJ)** (hatch, PQ26, SAIC-Škoda / EU) | Flat (`7`) | Flat (`5`) |
| 22 | `0x16` | `SK251/0` | `M3 2-5-1` | `!= 2` (CN + EU/ROW) | `in` | **Škoda Rapid (India)** (sedan, PQ25 — rebadged VW Vento) | Flat (`7`) | Flat (`5`) |
| 23 | `0x17` | `VW251/2` | — | All | — | **VW Ameo** (sub-4m compact sedan, PQ25, India) | Flat (`7`) | Flat (`5`) |
| 24 | `0x18` | `VW230/1` | `M0 2-3-0` | All | — | **VW Gol** (G5/G6/G7 hatch, PQ24, Latin America) | Flat (`7`) | Flat (`5`) |
| 25 | `0x19` | `VW231/1` | `M0 2-3-1` | All | — | **VW Voyage** (sedan, PQ24, Latin America) | Flat (`7`) | Flat (`5`) |
| 26 | `0x1A` | `VW237/0` | `M0 2-3-7` | All | — | **VW Saveiro** (compact pickup, PQ24, Latin America) | Flat (`7`) | Flat (`5`) |

> [!IMPORTANT]
> **Why only `Byte 6 = 1..5` have EQ curves in `5624_vw`:** All five are **SAIC-VW (`cs`) factory PQ models** (`Lavida`, `Gran Lavida`, `New Santana`, `Gran Santana`, `Passat NMS`) that originally shipped from the Shanghai plant with part number `6RD 035 187` (`partIdx = 4` in VIP table `0x55218`). Also note the HMI `GetRegionMode()` gate (`0` = China, `1` = EU/ROW default, `2` = NAR): on EU/ROW units (`mode == 1`), `SK350`/`SK351`/`SK260`/`SK251` work natively, whereas `SK316` (Yeti), `VW351/2`, `VW321/5`, `VW463/0` (CC), and `VW320/5` fall back to `0x13` (`VW370` / `SK371`).

---

## 4. Sister-Car Cross-Checks (VW ↔ Škoda & Joint-Venture Twins)

Several vehicle codes in the table are direct mechanical and acoustic twins sharing the same platform, wheelbase, and even CAN identity bytes:

| Platform / Architecture | Volkswagen Codes | Škoda Codes | Shared Evidence & Notes |
|---|---|---|---|
| **A-Entry (PQ25+) Sedan / Liftback** (~2,603 mm WB) | `0x03` `VW351/1` (New Santana, SAIC-VW)<br>`0x08` `VW351/2` (Jetta A2 NF, FAW-VW) | `0x14` `SK351/1` (Rapid China)<br>*(EU twin: Rapid NH3 `SK351/3EU`, SEAT Toledo KG3)* | Direct sister cars built on the same A-Entry notchback/liftback architecture. `VW351/1` (**Profile 1**) is the closest factory EQ to any Rapid NH3 or Toledo KG3. |
| **A-Entry (PQ25+) Hatchback** (~2,603 mm WB) | `0x04` `VW350/1` (Gran Santana, SAIC-VW) | `0x06` `SK350/3` (Rapid Spaceback China)<br>*(EU twin: Rapid Spaceback NH1 `SK350/3EU`)* | **Verified in `vipImage.bin` `0x55318`:** `VW350/1` (`M0 2-5-3`) and `SK350/3` (`M3 2-5-3`) carry the **exact same `2-5-3` chassis fingerprint**, differing only by brand byte (`0` = VW vs `3` = Škoda). `VW350/1` (**Profile 0**) is the direct twin of Rapid Spaceback NH1. |
| **PQ25 Subcompact Sedan** (~2,552 mm WB) | `0x10` `VW251/0` (Vento / Polo Sedan)<br>`0x17` `VW251/2` (Ameo, truncated boot) | `0x16` `SK251/0` (Rapid India) | **Verified in `0x55318`:** `VW251/0` (`M0 2-5-1`) and `SK251/0` (`M3 2-5-1`) are the same Polo-derived sedan (India's Rapid is a rebadged Vento, *not* the European `SK351` Rapid). |
| **PQ25 / PQ26 Subcompact Hatch** (~2,470 mm WB) | `0x0F` `VW250/0` (Polo 6R/6C) | `0x15` `SK260/0` (Fabia Mk3 NJ)<br>*(also Fabia Mk2 5J PQ24/25, SEAT Ibiza 6J)* | Very similar small hatchback cabin volume and 4-door speaker geometry. |
| **PQ34 Long-Wheelbase Compact** (~2,610 mm WB) | `0x01` `VW321/4` (Lavida) ↔ `0x09` `VW321/5` (New Bora)<br>`0x02` `VW310/4` (Gran Lavida) ↔ `0x0C` `VW320/5` (C-Trek) | *(no Škoda PQ34 model in table; closest cabin to Octavia Mk2 `1Z`)* | SAIC-VW (`4`) and FAW-VW (`5`) sibling pairs: Lavida/New Bora are sedans, Gran Lavida/C-Trek are hatch/wagon derivatives. |
| **PQ35 Compact** (~2,578 mm WB) | `0x0A`/`0x11` `VW361/0` (Jetta Mk6)<br>*(EU siblings: Golf Mk5/6, Tiguan 5N, Touran 1T, Scirocco, Caddy 2K)* | `0x07` `SK316/0` (Yeti LWB)<br>*(EU siblings: Octavia Mk2 1Z, Yeti 5L)* | Closest stock EQ matches are `VW321/4` (**Profile 2/3**, sedan/SUV 8-spk) and `VW310/4` (**Profile 4**, hatch/wagon 8-spk). |
| **PQ46 / NMS Midsize** (~2,709–2,803 mm WB) | `0x05` `VW411/1` (Passat NMS)<br>`0x0B` `VW463/0` (Passat CC) | *(EU siblings: Superb Mk2 3T)* | `VW411/1` (**Profile 2**) is the direct midsize 8-speaker sedan reference. |

---

## 5. Decoded NXP TEF663x 7-Band PEQ Profiles (`5624_vw` vs `5606_skoda`)

### 5.1 Decoded `5624_vw` Frequency Response (`0x58223`, `fs = 48 kHz`)

In `5624_vw`, `FUN_ram_000406c4` ([`0x406c4`](decompiled/5624/vip/functions/0x406c4.c)) loads 232-byte (`0xE8`) entries from `0x58223`: `0x74` bytes Front + `0x74` bytes Rear (`0x38` B for Bands 1–4 parametric peaking filters + `0x3C` B for Bands 5–7 general biquads, in NXP TEF663x 12-bit split-word YMEM format at `fs = 48 kHz`). Delay (`0x5817b`), channel gain (`0x5813b`), and 5-band GEQ (`0x58963`) are identical/flat across all profiles — **the 7-band PEQ is the entire difference**.

| Profile | Source Car & Condition | Front = Rear? | `31.5 Hz` | `63 Hz` | `125 Hz` | `250 Hz` | `500 Hz` | `1 kHz` | `2 kHz` | `4 kHz` | `8 kHz` | `12.5 kHz` | `16 kHz` | Acoustic Character |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| **0** | `VW350/1` Gran Santana (`B4 != 4`) | Yes | −2.9 | −0.2 | −0.9 | −1.9 | −2.6 | −3.1 | −3.6 | −4.0 | −3.9 | −3.4 | −2.8 | **Warm / smooth hatchback tilt** — sub-bass protection (−4.4 dB @ 20 Hz), `+1.9 dB @ 60 Hz` midbass bump, cuts upper-mid/treble harshness (−3 to −4 dB above 1 kHz). Good for bright 4/6-speaker hatchbacks. |
| **1 (Front)** | `VW351/1` New Santana (`B4 != 4`) | **No!** | −1.2 | +0.6 | +0.3 | −0.9 | +0.4 | +1.8 | +0.8 | −0.6 | +1.0 | +1.7 | +1.7 | **Lively / bright front stage** — sub-bass cut (−4.2 dB @ 20 Hz), punchy `+3.5 dB @ 60 Hz`, mud cut (−1.6 dB @ 200 Hz), vocal lift (`+2.2 dB @ 980 Hz`), sibilance dip (−2.1 dB @ 4 kHz), airy treble (`+1.9 dB @ 12 kHz`). |
| **1 (Rear)** | `VW351/1` New Santana (`B4 != 4`) | **No!** | −1.2 | +0.5 | +0.1 | −1.5 | −1.8 | **−4.2** | **−7.3** | **−4.8** | −0.7 | +1.0 | +1.4 | **Deep rear midrange scoop (−10.2 dB biquad @ 2 kHz)** — pulls soundstage forward and tames whizzer-cone rear full-range speakers (no rear tweeters). |
| **2 & 3** | `VW411/1` Passat NMS & `VW321/4` Lavida (`B4 == 4`) | Yes *(2 == 3 byte-identical)* | −1.4 | −0.1 | +0.9 | +1.2 | +0.9 | +0.2 | −0.4 | −0.5 | −0.5 | −0.6 | −0.7 | **Near-neutral / gentle 8-speaker curve (±1.2 dB)** — mild sub-bass protection (−2.3 dB @ 25 Hz), subtle upper-bass warmth (+1 dB @ 125–500 Hz), very light treble polish (−0.5 dB). Best general-purpose 8-speaker profile. |
| **4** | `VW310/4` Gran Lavida (`B4 == 4`) | Yes | −2.4 | +0.9 | +1.0 | +0.5 | +0.4 | +0.2 | −0.6 | −1.3 | −1.6 | −1.6 | −1.5 | **Warm 8-speaker hatchback/wagon curve** — stronger sub-bass roll-off (−4.4 dB @ 22 Hz), fuller midbass (`+2.2 dB @ 60 Hz`), neutral mids, gently softened treble (−1.5 dB @ 4–16 kHz). |
| **7** | All other cars / opposite `B4` / AM / ext. amp | Yes | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | **Flat / unity-gain bypass** (often preferred with aftermarket speakers or external DSP). |

*(Slots `5` and `6` in `5624_vw` are voice/call speech-band filters used for BT HFP / CarPlay / Android Auto phone & Siri audio sources, not vehicle profiles.)*

### 5.2 Why `5606_skoda` Has No Car EQ Curves
In `5606_skoda/vipImage.bin`, the PEQ table at `0x57e30` ([`0x404d6`](decompiled/diff-5624vs5606/vip/functions/0x404d6.c)) was shrunk from 7 slots to 5:
- **Slots `0`, `1`, `4`:** All zeros + unity-gain bypass (`0x04` at band 5–7 `b0_H`) — completely **flat**.
- **Slots `2`, `3`:** Byte-identical to `5624_vw`'s **voice/call EQ** slots `5` and `6`!
- Because the 5-row vehicle lookup table at `0x58978` ([`0x40372`](decompiled/diff-5624vs5606/vip/functions/0x40372.c)) still maps `(Byte 6 = 0x05, Byte 4 = 4) → slot 2` and `(Byte 6 = 0x01, Byte 4 = 4) → slot 3`, coding `VW411` or `VW321` with `Byte 4 = 0x04` on stock `5606_skoda` **accidentally applies telephone voice EQ to FM & Media**.

---

## 6. European VW & Škoda Retrofit Matching Guide

Recommended mappings for popular European PQ-platform vehicles. **"Closest Stock Silhouette"** shows which `Byte 6` gives the best visual match on stock HMI (`5624_vw` vs `5606_skoda`); **"Best EQ Profile"** picks the best acoustic match among `5624_vw`'s 4 curves (plus flat `7`) based on platform, cabin volume, body style, and 6-speaker (`B4 != 4`, front tweeters only) vs. 8-speaker (`B4 == 4`, front + rear tweeters) trims.

### 6.1 Volkswagen (European PQ Models)

| European Model | Platform | Typical Speakers | Closest Silhouette (`5624_vw` B6) | Best EQ Profile (6-spk / no rear tw.) | Best EQ Profile (8-spk / 4 tw.) | Match Reasoning |
|---|---|---|---|---|---|---|
| **Golf Mk5 / Mk6** (3/5-door hatch, 1K/5K) | PQ35 | 4, 6, or 8 | `0x13` (`VW370` Golf 7 default) | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) *(or **2/3** for flatter treble)* | Compact hatchback cabin; Profile 4 gives controlled sub-bass (−4.4 dB @ 22 Hz) + slight treble tame for Mk5/6 door/A-pillar tweeters; Profile 2/3 if you want near-neutral. |
| **Golf Mk5 / Mk6 Variant** (estate) | PQ35 | 6 or 8 | `0x02` (`VW310/4` Gran Lavida) or `0x13` | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) | Longer open cargo volume matches Gran Lavida (`VW310/4`) acoustics well. |
| **Golf Plus** (5M) | PQ35 | 6 or 8 | `0x0D` (`VW218/0` SpaceFox) or `0x13` | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) | Taller hatchback/mini-MPV cabin; benefits from Profile 4's warm midbass and softened treble. |
| **Polo Mk5 (6R / 6C)** (hatch) | PQ25 | 4 or 6 | `0x0F` (`VW250/0` **exact Polo 6R!**) | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) *(if rear tw. retrofitted)* | `0x0F` is the exact factory Polo 6R silhouette; small PQ25 hatch cabin & bright stock speakers pair closely with Profile 0 (same PQ25-derived family). |
| **Jetta Mk5 (1K) / Mk6 (162)** | PQ35 | 6 or 8 | `0x0A` (`VW361/0` **exact Jetta Mk6!**) or `0x01` | **Profile 1** (`VW351/1`) | **Profile 2/3** (`VW411/1` / `VW321/4`) | Classic compact 3-box sedan; Profile 1 matches 6-speaker front-stage + rear full-range, Profile 2/3 matches 8-speaker sedans. |
| **Passat B6 / B7 (3C / 36)** (sedan) | PQ46 | 8 | `0x05` (`VW411/1` Passat NMS) | **Profile 1** (`VW351/1`) | **Profile 2/3** (`VW411/1` **direct match**) | Large midsize sedan cabin; Passat NMS (`VW411/1`, Profile 2) is the closest factory acoustic & silhouette match. |
| **Passat B6 / B7 Variant** (estate) | PQ46 | 8 | `0x05` (`VW411/1`) or `0x02` (`VW310/4`) | **Profile 0** (`VW350/1`) | **Profile 2/3** (`VW411/1`) or **Profile 4** | Profile 2/3 for neutral response; Profile 4 for slightly warmer midbass in the larger open estate cabin. |
| **Passat CC / VW CC (357 / 358)** | PQ46 | 8 | `0x0B` (`VW463/0` **exact CC**, *CN-gated!*) or `0x05` | — | **Profile 2/3** (`VW411/1`) | Same PQ46 chassis as Passat B6/B7 (`0x0B` needs region-gate patch on EU/ROW HMI, §7.3). |
| **Tiguan Mk1 (5N)** | PQ35 | 8 | `0x13` (`VW370`) *(no PQ VW SUV asset)* | **Profile 0** (`VW350/1`) | **Profile 2/3** (`VW411/1`) or **Profile 4** | Larger open SUV cabin; Profile 4 adds +1 dB midbass fill, Profile 2/3 keeps response neutral. |
| **Touran (1T1 / 1T2 / 1T3)** | PQ35 | 4, 6, or 8 | `0x0D` (`VW218/0` mini-MPV) or `0x13` | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) or **Profile 2/3** | Tall MPV cabin volume benefits from Profile 4's midbass warmth and mild treble roll-off. |
| **Scirocco Mk3 (1K8)** | PQ35 | 8 | `0x13` (`VW370`) | — | **Profile 4** (`VW310/4`) or **Profile 2/3** | Tight low-roof 3-door coupe cabin; Profile 4 tames reflections from the steep windshield/side glass. |
| **Beetle (A5 / 5C)** | PQ35 | 8 | `0x13` (`VW370`) | — | **Profile 4** (`VW310/4`) or **Profile 2/3** | Shares PQ35/Jetta Mk6 architecture with rounded hatchback cabin acoustics. |
| **Eos (1F)** | PQ35 | 8 | `0x05` or `0x13` | — | **Profile 2/3** (`VW411/1`) or **Flat (`7`)** | Convertible cabin acoustics vary roof-up vs. roof-down; neutral Profile 2/3 or flat works best. |
| **Caddy Mk3 (2K)** | PQ35 | 2, 4, or 6 | `0x0D` (`VW218/0`) or `0x13` | **Profile 0** (`VW350/1`) or **Profile 1** | **Profile 4** (`VW310/4`) | 2-speaker front-only vans benefit from Profile 1's front presence/bass lift (rear channels unused) or Profile 0 if harsh. |
| **Transporter T5.1 / T6 (7E/7H)** | T5 | 2, 4, or 6 | `0x12` (`VN417/0`) or `0x13` | **Profile 1** (`VW351/1`) or **Flat (`7`)** | **Profile 2/3** (`VW411/1`) | Large van cab with dash tweeters + low door woofers; Profile 1's `+3.5 dB @ 60 Hz` / vocal lift helps stock 4/6-spk vans. |
| **Sharan Mk2 (7N)** | PQ46 | 8 | `0x0D` (`VW218/0`) or `0x13` | — | **Profile 2/3** (`VW411/1`) or **Profile 4** | Large PQ46 MPV cabin; Profile 4's warm low end helps fill the 3-row volume. |
| **Amarok (2H)** | Ladder | 4 or 6 | `0x12` (`VN417/0` **exact Amarok!**) | **Profile 0** (`VW350/1`) or **Profile 1** | **Profile 2/3** (`VW411/1`) | `0x12` is the exact factory Amarok graphic; cab acoustics sit close to a compact sedan. |

### 6.2 Škoda (European PQ Models)

| European Model | Platform | Typical Speakers | Closest Silhouette (`5606_skoda` B6) | Closest Silhouette (`5624_vw` B6) | Best EQ Profile (6-spk / no rear tw.) | Best EQ Profile (8-spk / 4 tw.) | Match Reasoning |
|---|---|---|---|---|---|---|---|
| **Rapid Liftback (NH3)** | A-Entry (PQ25+) | 4 or 6 | `0x14` (`SK351/1` **exact Rapid sedan!**) | `0x14` (`SK351/1` works in EU/ROW!) or `0x03` | **Profile 1** (`VW351/1` **direct twin!**) | **Profile 2/3** (`VW321/4`) | `VW351/1` New Santana is the exact A-Entry sister car to Rapid NH3; Profile 1's rear midrange scoop is specifically voiced for front-tweeter + rear full-range A-Entry trims. |
| **Rapid Spaceback (NH1)** | A-Entry (PQ25+) | 4 or 6 | `0x06` (`SK350/3` **exact Spaceback!**) | `0x06` (`SK350/3` works in EU/ROW!) or `0x04` | **Profile 0** (`VW350/1` **direct twin!**) | **Profile 4** (`VW310/4`) | `VW350/1` Gran Santana shares the exact `2-5-3` CAN chassis ID with `SK350/3` Rapid Spaceback. |
| **Octavia Mk2 (1Z) Liftback** | PQ35 | 4 or 8 | `0x13` (`SK371` Octavia III default) | `0x01` (`VW321/4`) or `0x13` | **Profile 1** (`VW351/1`) | **Profile 2/3** (`VW411/1` / `VW321/4`) | PQ35 compact liftback with generous cabin volume; Profile 2/3 is the best 8-speaker match (`SK371` default graphic looks very close to 1Z). |
| **Octavia Mk2 (1Z) Combi** | PQ35 | 4 or 8 | `0x13` (`SK371`) or `0x06` (`SK350/3`) | `0x02` (`VW310/4` Gran Lavida) | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) or **Profile 2/3** | Open estate cargo bay mirrors Gran Lavida (`VW310/4`, Profile 4). |
| **Fabia Mk2 (5J)** (hatch) | PQ24/25 | 4 or 8 | `0x15` (`SK260/0` Fabia III) | `0x15` (`SK260/0`) or `0x0F` (`VW250/0`) | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) | Small subcompact hatchback; Profile 0 (6-spk) / Profile 4 (8-spk) prevent upper-mid shoutiness in the small cabin. |
| **Fabia Mk3 (NJ)** (hatch / Combi) | PQ26 | 4 or 6 | `0x15` (`SK260/0` **exact Fabia III!**) | `0x15` (`SK260/0` works in EU/ROW!) | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) | `0x15` is the exact factory Fabia III silhouette (note: MQB-electronics Fabia NJ uses a 280B/MQB unit rather than PQ). |
| **Yeti (5L)** | PQ35 | 4 or 8 | `0x07` (`SK316/0` **exact Yeti**, *CN-gated!*) or `0x13` | `0x07` (*CN-gated*) or `0x13` | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) or **Profile 2/3** | Boxy PQ35 crossover; Profile 4 gives warmer bass fill, Profile 2/3 is neutral. (`0x07` needs region-gate patch in EU/ROW, §7.3.) |
| **Superb Mk2 (3T)** (TwinDoor / Combi) | PQ46 | 8 | `0x13` (`SK371`) | `0x05` (`VW411/1` Passat NMS) | — | **Profile 2/3** (`VW411/1` **direct PQ46 sibling**) | Shares PQ46 midsize platform & cabin class with Passat B6/B7/NMS (`VW411/1`). |
| **Roomster (5J)** | PQ24/34 | 4 or 8 | `0x15` (`SK260/0`) | `0x0D` (`VW218/0` mini-MPV) | **Profile 0** (`VW350/1`) | **Profile 4** (`VW310/4`) | Tall MPV rear half + Fabia 5J front half; Profile 0 / Profile 4 match well. |

### 6.3 Front-Only 4-Speaker Setups (2 Front Woofers + 2 Front Tweeters)

Cars with only front component speakers and no rear speakers (common on base Polo 6R, Fabia, Rapid NH3/NH1, Golf, Caddy, and T5/T6 trims) use **`Byte 1 = 0x00`, `Byte 2 = 0x02`, `Byte 4 = 0x02`**:

- **HMI & diagnostics:** `Byte 2 = 0x02` hides the Fader control (Balance only) and limits speaker/tweeter load monitoring (`0x4356a` / `0x435b0`) to the front channels so missing rear speakers do not raise open-circuit DTCs.
- **Stock `5624_vw` EQ behavior:** [`0x40560`](decompiled/5624/vip/functions/0x40560.c) ignores `Byte 2` and only tests `Byte 4 != 4`. Because [`0x1f48a`](decompiled/5624/vip/functions/0x1f48a.c) enforces `Byte 4 <= 0x02` whenever `Byte 2 == 0x02`, a 4-speaker setup **always** uses the `B4 != 4` branch:
  - **`Byte 6 = 0x03` → Profile 1 (`VW351/1` New Santana):** Lively front-stage contour (`−4.2 dB @ 20 Hz`, `+3.5 dB @ 60 Hz`, `−1.6 dB @ 200 Hz`, `+2.2 dB @ 980 Hz`, `+1.7 dB @ 12–16 kHz`). Its `−7.3 dB @ 2 kHz` rear midrange scoop is unused on a 2-channel setup. Best for Rapid NH3, Jetta, Polo Sedan, Caddy/T5, or stock front speakers that sound dull/muddy.
  - **`Byte 6 = 0x04` → Profile 0 (`VW350/1` Gran Santana):** Warmer downward tilt (`−4.4 dB @ 20 Hz`, `+1.9 dB @ 60 Hz`, `−3 to −4 dB` above `1 kHz`). Best for Rapid Spaceback, Polo 6R, Fabia, Golf, or if front A-pillar tweeters sound harsh/bright.
  - **Any other `Byte 6` (`0x01`, `0x02`, `0x05..0x1A`) → Profile 7 (Flat):** Unity-gain bypass (best for aftermarket component speakers).
- **Custom firmware note:** Because **Profile 2** (`±1.2 dB` neutral) and **Profile 4** (warm hatch) have identical Front and Rear coefficients, placing `2` or `4` in the `eq_b4_ne4` column of `_adsp_cfg_table_data` (`0x590d0`) also makes them available to front-only 4-speaker setups.

> [!TIP]
> **External Amplifier (`Byte 1 = 0x02`):** Any car with factory Dynaudio, Fender, Beats, or Škoda Sound System (`Byte 1 = 0x02`) forces the RCD 330's internal TEF663x PEQ to **flat/bypass** (`DAT_ram_fedeb8bc == 1` in [`0x40560`](decompiled/5624/vip/functions/0x40560.c)), because the external amplifier handles all per-vehicle EQ and crossover filtering.

---

## 7. Custom Firmware Cross-Linking Blueprint

To let any `Byte 6` silhouette load its sister car's frequency response — for example, coding **`Byte 6 = 0x14` (`SK351` Rapid)** to display the Škoda Rapid silhouette *and* load **`VW351/1`'s Profile 1 PEQ** — here are the exact binary structures to patch.

### 7.1 Cross-Linking Inside `5624_vw/vipImage.bin`

In `5624_vw/vipImage.bin`, the vehicle → EQ mapping lives in two places:

1. **Lookup table `_adsp_cfg_table_data` at `0x590d0`** (currently **5 entries × 12 bytes = 60 bytes**):
   ```c
   struct adsp_cfg_entry {
       int32_t vehicle_id;       // Byte 6 value (1..26)
       uint8_t eq_b4_eq4[4];     // [0]=Media, [1]=FM, [2]=unused(7), [3]=unused(7) when Byte 4 == 4
       uint8_t eq_b4_ne4[4];     // [0]=Media, [1]=FM, [2]=unused(7), [3]=unused(7) when Byte 4 != 4
   };
   ```
   Stock contents at `0x590d0`:
   ```text
   [0] vid=0x04 (VW350/1)  b4==4: [7,7,7,7]  b4!=4: [0,0,7,7]
   [1] vid=0x03 (VW351/1)  b4==4: [7,7,7,7]  b4!=4: [1,1,7,7]
   [2] vid=0x05 (VW411/1)  b4==4: [2,2,7,7]  b4!=4: [7,7,7,7]
   [3] vid=0x01 (VW321/4)  b4==4: [3,3,7,7]  b4!=4: [7,7,7,7]
   [4] vid=0x02 (VW310/4)  b4==4: [4,4,7,7]  b4!=4: [7,7,7,7]
   ```
2. **Lookup loop in `FUN_ram_00040560`** ([`0x40560`](decompiled/5624/vip/functions/0x40560.c#L95-L99)):
   - Loops `bVar2 = 0 .. < 5` over `0x590d0`.
   - **Quick 5-slot remap (zero code relocation):** Because `Profile 2` (`VW411`) and `Profile 3` (`VW321`) are **byte-identical** in `0x58223`, you can immediately repurpose or overwrite entries in `0x590d0` (and populate both `eq_b4_eq4` and `eq_b4_ne4` in the same row so e.g. `SK351` `vid=0x14` loads `Profile 1` when `B4 != 4` *and* `Profile 2` when `B4 == 4`!).
   - **Full 26-car expansion:** Place a 26-entry table (`312` bytes, or a direct 27-byte×2 lookup `[vid][b4==4]`) in unused ROM padding at the end of `.rodata`, and patch the loop base pointer & count (`5 → 26`) in `0x40560` so every single `Byte 6` (`0x01..0x1A`) maps cleanly to its matched EQ profile (`0`, `1`, `2`, `4`, or `7`) for both 6-speaker (`B4 != 4`) and 8-speaker (`B4 == 4`) trims!

Example full-table cross-link mapping for `Byte 6 = 0x01..0x1A`:
```text
vid 0x01 (VW321 Lavida)          -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x02 (VW310 Gran Lavida)     -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x03 (VW351 New Santana)     -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x04 (VW350 Gran Santana)    -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x05 (VW411 Passat NMS)      -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x06 (SK350 Rapid Spaceback) -> b4!=4: Profile 0,  b4==4: Profile 4   # twin of VW350
vid 0x07 (SK316 Yeti)            -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x08 (VW351/2 Jetta CN)      -> b4!=4: Profile 1,  b4==4: Profile 2   # twin of VW351
vid 0x09 (VW321/5 New Bora)      -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x0A (VW361 Jetta Mk6)       -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x0B (VW463 Passat CC)       -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x0C (VW320/5 C-Trek)        -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x0D (VW218 SpaceFox/MPV)    -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x0E (VW210 Fox)             -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x0F (VW250 Polo 6R)         -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x10 (VW251 Vento/Polo Sed.) -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x11 (VW361 Jetta Mk6 alt)   -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x12 (VN417 Amarok)          -> b4!=4: Profile 0,  b4==4: Profile 2
vid 0x13 (VW370/SK371 Default)   -> b4!=4: Profile 7,  b4==4: Profile 7   # keep 0x13 flat as escape hatch!
vid 0x14 (SK351 Rapid Sedan)     -> b4!=4: Profile 1,  b4==4: Profile 2   # twin of VW351
vid 0x15 (SK260 Fabia Mk3)       -> b4!=4: Profile 0,  b4==4: Profile 4   # twin of VW250
vid 0x16 (SK251 Rapid India)     -> b4!=4: Profile 1,  b4==4: Profile 2   # twin of VW251
vid 0x17 (VW251/2 Ameo)          -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x18 (VW230 Gol)             -> b4!=4: Profile 0,  b4==4: Profile 4
vid 0x19 (VW231 Voyage)          -> b4!=4: Profile 1,  b4==4: Profile 2
vid 0x1A (VW237 Saveiro)         -> b4!=4: Profile 0,  b4==4: Profile 2
```
*(Keeping `0x13` — or a dedicated slot — mapped to `7` flat gives an easy way to A/B test or return to flat bypass via VCDS without re-flashing.)*

### 7.2 Transplanting the 4 Car Curves into `5606_skoda/vipImage.bin`
Because `5606_skoda`'s 5-slot PEQ bank (`0x57e30`, `5 × 232 = 1,160 B`) only holds 3 flat slots (`0, 1, 4`) + 2 voice slots (`2, 3`):
- **Option A (in-place, keeps 3 unique car curves + 2 voice curves, zero table relocation):** Overwrite flat slots `0`, `1`, `4` at `0x57e30` with `5624_vw`'s **Profile 0** (Gran Santana), **Profile 1** (New Santana), and **Profile 2** (Passat NMS / Lavida) — leaving voice slots `2` and `3` untouched! Then point `0x58978` to `{0, 1, 4, 5}` (never `2` or `3` for music!).
- **Option B (full 7-slot transplant):** Relocate a full 7-slot (`1,624 B`) PEQ table copied directly from `5624_vw` (`0x58223`) into free flash, update the base address and bounds check (`param_1 < 5` → `< 7`) in [`0x404d6`](decompiled/diff-5624vs5606/vip/functions/0x404d6.c) (plus [`0x4057c`](decompiled/diff-5624vs5606/vip/functions/0x4057c.c) delay & [`0x405f2`](decompiled/diff-5624vs5606/vip/functions/0x405f2.c) gain if `< 5`), and update voice-return indices (`2 → 5`, `3 → 6`, flat `5 → 7`) in [`0x40372`](decompiled/diff-5624vs5606/vip/functions/0x40372.c).

> [!CAUTION]
> Remember that `vipImage.bin` carries an application integrity checksum verified by the Stage 0/1 RH850 bootloader before jumping to `APP` (and `sysupdate` verifies tar/image metadata during update). Always test modified `vipImage.bin` images in dual-QEMU (`./tools/run_rcd330.sh --vip-image ...`) before flashing real hardware.

### 7.3 Unlocking Region-Gated Silhouettes in `opt/hmi`
On EU/ROW units (`VAppConnectProxy::GetRegionMode() == 1`), `opt/hmi` blocks these coding values.

- `Byte 6 = 0x07` (`SK316` Yeti)
- `0x08` (`VW351/2` Jetta CN)
- `0x09` (`VW321/5` Bora)
- `0x0B` (`VW463/0` Passat CC)
- `0x0C` (`VW320/5` C-Trek)

The HMI falls back to `0x13` in [`0x5ab8c`](decompiled/5624/hmi/functions/0x5ab8c.c) (and [`0x5add4`](decompiled/5624/hmi/functions/0x5add4.c) / `5606` [`0x5a354`](decompiled/diff-5624vs5606/hmi/functions/0x5a354.c)). Returning `param_2` directly in `0x5ab8c` (for `1..0x1a`) removes the region restriction. European Yeti and Passat CC owners can use their native `0x07` and `0x0B` graphics too.
