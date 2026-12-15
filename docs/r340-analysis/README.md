# R340 / VW MIB2-G STD+ 6.5" (`SW5515` / `7.4.8.2`) Engineering Knowledge Base

These guides describe the technical contents of the **YanFeng Visteon** formal customer release package for **VW MIB2-G STD+ 6.5 inch** (also known as **R340** / **RCD 330 Noname `6RD 035 187 B`**, RoW variant).

- Customer SW **`5515`**
- Internal SW **`7.4.8.2`**
- Customer HW **`555`**
- RTC Project `AI EAGLE2` / Project ID `22914`
- Release date **2017-04-21**

The release bundle includes official engineering records in addition to the retail firmware archives.

- **Release records** — release notes, release readiness checklist and SOP1 defect list
- **Memory and timing** — AP and VIP ROM/RAM reports, startup benchmarks and Renesas RH850 linker maps for all three VIP variants and the bootloader
- **Source and build records** — Coverity and QAC static analysis reports, compiler warnings and source file lists
- **Tests** — VectorCAST unit test reports, 1,210 integration test cases and 9 functional test plans (~1,080 test cases)
- **USB firmware** — all three packages (`VW_MQB_ROW`, `VW_PQ_ROW_HS`, `VW_PQ_ROW_LS`)

---

## Key Discoveries

1. **`SW5515` (`7.4.8.2`) is 99.74% byte-identical to `5624_vw`:**
   - Across `3,443` regular files in `VW_PQ_ROW_LS.tar`, **`3,434` files are 100% byte-identical** to `5624_vw` — including all 29 non-HMI/non-BT core HOST binaries (`opt/vgw`, `opt/media`, `opt/audio_proc`, `opt/pwr_agent`, `opt/diag`, `opt/diag_eol`, `opt/pss`, `opt/connect_mgr`, `opt/camera`, `opt/exlap`, `opt/sysupdate`, `opt/vmf`, `opt/hal_init`, `libHAL`, `libOSAL`, `CarPlay_App`, etc.).
   - Only `opt/hmi` (`+3,024 B` `.text` adding `VW216` vehicle graphics + 47 `gresfiles` and a MirrorLink log), `opt/bt` (`+392 B` `.text` phonebook `slRemainNum` log), `AAP_Application`/`aap_service` (identical to `8599_cr222`), `libCarPlayAudio.so` (identical to `5532_280b`), `kernelImage`, `stdplus.ini`, `feature_config.ini`, and `vipImage.bin` differ.
   - Across the three `SW5515` variants (`MQB`, `PQ_HS`, `PQ_LS`), **every single user-space ELF binary is 100% byte-identical**; `PQ_HS` vs `PQ_LS` differ in only **2 files** (`vipImage.bin` and `opt/stdplus.ini`).
2. **Complete RH850 VIP Linker Symbol Maps (`18,323` symbols across 4 builds):**
   - The three VIP memory spreadsheets contain literal **Renesas Optimizing Linker (`V1.01.01`)** section & symbol maps for **Bootloader** (`270` symbols / `178` functions), **PQ_LS** (`4,734` symbols / `2,930` functions), **PQ_HS** (`4,582` symbols / `2,803` functions), and **MQB** (`8,737` symbols / `4,087` functions).
   - **102 / 178** bootloader functions match `5624_vw`'s `vipImage.bin` at the **exact same address and byte size**, and application functions follow the same `.obj` link order (shifted by `-0x0c` bytes at `0x106a0` and small piecewise deltas downstream), unlocking full symbol recovery for the otherwise stripped `vipImage.bin`.
3. **Complete Visteon HOST & VIP Source Trees and Function Catalogs:**
   - **1,881 HOST source files (`660,047` LOC)** and **10,760 mangled `ai-hmi-igdt-stdplus` C++ functions** mapped to their exact `.cpp`/`.h` source files (line count + cyclomatic complexity) from Coverity, plus **4,590 C functions** across 18 HOST services from QAC and **253 VIP source files (`116,748` LOC)** across 11 `ai-*.vip` repositories.
4. **Authoritative VMF / IPCL / BAP / UDS / Behavioral Specifications:**
   - **619 deduplicated VMF/IPC interfaces** (exact Group ID, Event ID, payload byte formats, and official C enum/message names) from the 1,210 integration test cases.
   - **162 UDS DID handler functions** (`fdiag_app_Read_*` / `Write_*`) with exact hex DIDs from `UTReport_DIAGNETWORK.html`, plus `0B3C`/`0B3D`/`0B5B` adaptation channel bit layouts and `Dia_Anp_*` IDs.
   - **Exact state machines & hardware thresholds**: 11 VIP power states, voltage thresholds (`0V–26V`, cranking `7V/55ms`, transport mode `0x651`), SAFE assembly-line unlock (`RRE` hold + `LRE` press, 50-count limit, 15-min lock), RVC/OPS PQ & MQB CAN triggers, boot timing budgets, and factory-reset defaults.

---

## Knowledge Base Contents

### Technical Guides

| Document | Scope |
|---|---|
| [release-and-build-system.md](release-and-build-system.md) | Release metadata, software PNs, middleware/SDK versions, AP & VIP toolchains, Jenkins/RTC CI structure, LOC deltas, readiness checklist, SOP1 fixes, and `7420_Y509` → `7482_5515` release history |
| [firmware-comparison.md](firmware-comparison.md) | Binary diff of `VW_MQB_ROW` vs `VW_PQ_ROW_HS` vs `VW_PQ_ROW_LS`, and full comparison against `5624_vw`, `5532_280b`, `5606_skoda`, and `8599_cr222` (MD5s, ELF section deltas, string diffs, kernel `uImage` headers) |
| [source-architecture-host.md](source-architecture-host.md) | Complete i.MX6 HOST repository layout (`ai-*-stdplus`), `ai-hmi-igdt-stdplus` directory/LOC breakdown, all 18 C services, SDK structure, and Coverity / QAC / GCC warning analysis |
| [vip-architecture-and-memory-maps.md](vip-architecture-and-memory-maps.md) | RH850/F1L VIP architecture, Bootloader + Application + RAM/NVM memory maps, `PQ_LS` vs `PQ_HS` vs `MQB` ROM/RAM budgets, `ai-*.vip` source tree, hardware drivers (`TDF8546`, `TEF663x`, `R_FCL`/`R_FDL`/`R_EEL`), and `5624_vw` symbol alignment |
| [ipc-vmf-and-interfaces.md](ipc-vmf-and-interfaces.md) | Complete VMF Group/Event ID protocol table across Media, Tuner, BT, Audio, MFL/SWC, Upgrade, Exlap, CarPlay, Android Auto, MirrorLink, AppConnect, Power Agent/IPCL, Diag, MQB BAP (`143/36`), ETM, STM, Screenshot, and VIP-internal C APIs |
| [diagnostics-coding-and-uds.md](diagnostics-coding-and-uds.md) | All 162 `fdiag_*` UDS DID handlers (`F1xx`, `01xx–2Bxx`, `0600`, adaptations `04FC–243F`, security access, Mode `0x23`), plus `0B3C`/`0B3D`/`0B5B` Car menu & BAP FSG adaptation channels |
| [behavioral-specs-and-qa.md](behavioral-specs-and-qa.md) | Startup timing budgets & AP DDR/NAND map, Power state machine & voltage windows, SAFE anti-theft & assembly-line unlock, RVC/OPS CAN triggers, Car/Climate/FPA/Personalization behaviors, AppConnect/CarPlay/AA/CM & BT architectures, and QA coverage summary |

### Machine-Readable Catalogs (`catalogs/`)

All catalogs are clean UTF-8 TSV files with normalized repo-relative source paths (build-host paths stripped):

| Catalog | Rows | Contents |
|---|---|---|
| [catalogs/host_source_files.tsv](catalogs/host_source_files.tsv) | 1,881 | HOST source files (`path`, `subsystem`, `loc`, `coverity_defects`, `issue_density`) |
| [catalogs/host_functions_hmi.tsv](catalogs/host_functions_hmi.tsv) | 10,760 | `ai-hmi-igdt-stdplus` functions (`mangled_symbol`, `source_file`, `line_count`, `ccm`, `coverity_defects`) |
| [catalogs/host_functions_services.tsv](catalogs/host_functions_services.tsv) | 7,202 | Non-HMI HOST service functions from QAC + Coverity (`source`, `function_name`, `source_file`, `line`, `line_count`, `complexity_cyc`, `extra`) |
| [catalogs/vip_source_files.tsv](catalogs/vip_source_files.tsv) | 253 | VIP source files from Coverity (`path`, `subsystem`, `loc`, `coverity_defects`, `issue_density`) |
| [catalogs/vip_object_memory.tsv](catalogs/vip_object_memory.tsv) | 221 | VIP `.obj` files with subsystem, component, reuse/code type, and `PQ_LS` / `PQ_HS` / `MQB` ROM & RAM bytes |
| [catalogs/vip_symbols_bootloader.tsv](catalogs/vip_symbols_bootloader.tsv) | 270 | VIP Bootloader Renesas linker symbols (`address`, `size_hex`, `size_dec`, `kind`, `scope`, `symbol`, `obj_file`, `section`) |
| [catalogs/vip_symbols_pq_ls.tsv](catalogs/vip_symbols_pq_ls.tsv) | 4,734 | VIP `PQ_LS` Application Renesas linker symbols (`2,930` functions, `1,691` data, `113` other) |
| [catalogs/vip_symbols_pq_hs.tsv](catalogs/vip_symbols_pq_hs.tsv) | 4,582 | VIP `PQ_HS` Application Renesas linker symbols (`2,803` functions, `1,666` data, `113` other) |
| [catalogs/vip_symbols_mqb.tsv](catalogs/vip_symbols_mqb.tsv) | 8,737 | VIP `MQB` Application Renesas linker symbols (`4,087` functions, `4,301` data, `349` other) |
| [catalogs/vmf_interfaces.tsv](catalogs/vmf_interfaces.tsv) | 619 | Deduplicated VMF/IPC interfaces from the Integration Test suite (`module`, `interface_name`, `variant`, `group_id`, `event_id`, `sample_payload`, `description`) |

---

## Cross-References to Existing Repository Documentation

- Core system architecture: [../architecture.md](../architecture.md)
- `opt/hmi` decompilation & internals: [../hmi-internals.md](../hmi-internals.md)
- VMF & VGW IPC routing: [../ipc-and-vgw.md](../ipc-and-vgw.md)
- VW Long Coding & adaptations: [../coding.md](../coding.md)
- Cluster / BAP integration: [../cluster-integration.md](../cluster-integration.md)
- Firmware packaging & update flow: [../firmware-packaging-and-update.md](../firmware-packaging-and-update.md)
- `5624_vw` VIP decompilation index: [../decompiled/5624/vip/README.md](../decompiled/5624/vip/README.md)
