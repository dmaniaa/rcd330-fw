#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
source "$ROOT_DIR/tools/guest_media.sh"
QEMU_BIN="$ROOT_DIR/qemu/build/qemu-system-arm"
QEMU_RH850_BIN="$ROOT_DIR/qemu/build/qemu-system-rh850"
QEMU_IMG_BIN="$ROOT_DIR/qemu/build/qemu-img"
GUI_BIN="$ROOT_DIR/build/gui/rcd330_gui"
VIP_PORT="${QEMU_VIP_PORT:-4444}"
VNC_PORT="${QEMU_VNC_PORT:-5900}"
SMP_CPUS="${QEMU_SMP:-1}"
if ! [[ "$VNC_PORT" =~ ^[0-9]+$ ]] || (( VNC_PORT < 5900 )); then
    echo "Error: QEMU_VNC_PORT must be an integer >= 5900 (got: $VNC_PORT)" >&2
    exit 1
fi
VNC_DISPLAY=$((VNC_PORT - 5900))
FW_SRC=""
FW_EXPLICIT=0
CFW_DEFAULT=0
DRY_RUN=0
REBUILD=0
SD_IMG=""
PSS_IMG=""
USB_IMG=""
CODING_FILE=""
HEADLESS=0
MONITOR_SOCK=""
QMP_SOCK=""
CMD_SOCK=""
SNAP_IMG=""
HMI_SRC=""
PROFILE_ENV=()
VIP_IMAGE=""
VIP_IMAGE_EXPLICIT=0
VIP_DFLASH=""
VIP_DFLASH_EXPLICIT=0
VIP_GDB=""
BASE_ROOTFS=""
BASE_ROOTFS_SET=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --fw)
            if [[ $# -lt 2 ]]; then
                echo "Error: --fw requires a path argument" >&2
                exit 1
            fi
            FW_SRC="$2"
            FW_EXPLICIT=1
            shift 2
            ;;
        --fw=*)
            FW_SRC="${1#*=}"
            FW_EXPLICIT=1
            shift
            ;;
        --base-rootfs)
            if [[ $# -lt 2 ]]; then
                echo "Error: --base-rootfs requires a directory argument" >&2
                exit 1
            fi
            BASE_ROOTFS="$2"
            BASE_ROOTFS_SET=1
            shift 2
            ;;
        --base-rootfs=*)
            BASE_ROOTFS="${1#*=}"
            BASE_ROOTFS_SET=1
            shift
            ;;
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        --rebuild|--force)
            REBUILD=1
            shift
            ;;
        --coding-file)
            if [[ $# -lt 2 ]]; then
                echo "Error: --coding-file requires a path argument" >&2
                exit 1
            fi
            CODING_FILE="$2"
            shift 2
            ;;
        --coding-file=*)
            CODING_FILE="${1#*=}"
            shift
            ;;
        --sd)
            if [[ $# -lt 2 ]]; then
                echo "Error: --sd requires a path argument" >&2
                exit 1
            fi
            SD_IMG="$2"
            shift 2
            ;;
        --sd=*)
            SD_IMG="${1#*=}"
            shift
            ;;
        --pss-img)
            if [[ $# -lt 2 ]]; then
                echo "Error: --pss-img requires a path argument" >&2
                exit 1
            fi
            PSS_IMG="$2"
            shift 2
            ;;
        --pss-img=*)
            PSS_IMG="${1#*=}"
            shift
            ;;
        --usb)
            if [[ $# -lt 2 ]]; then
                echo "Error: --usb requires a path argument" >&2
                exit 1
            fi
            USB_IMG="$2"
            shift 2
            ;;
        --usb=*)
            USB_IMG="${1#*=}"
            shift
            ;;
        --headless)
            HEADLESS=1
            shift
            ;;
        --monitor)
            if [[ $# -lt 2 ]]; then
                echo "Error: --monitor requires a unix socket path" >&2
                exit 1
            fi
            MONITOR_SOCK="$2"
            shift 2
            ;;
        --monitor=*)
            MONITOR_SOCK="${1#*=}"
            shift
            ;;
        --qmp)
            if [[ $# -lt 2 ]]; then
                echo "Error: --qmp requires a unix socket path" >&2
                exit 1
            fi
            QMP_SOCK="$2"
            shift 2
            ;;
        --qmp=*)
            QMP_SOCK="${1#*=}"
            shift
            ;;
        --cmd-sock)
            if [[ $# -lt 2 ]]; then
                echo "Error: --cmd-sock requires a unix socket path" >&2
                exit 1
            fi
            CMD_SOCK="$2"
            shift 2
            ;;
        --cmd-sock=*)
            CMD_SOCK="${1#*=}"
            shift
            ;;
        --snapshot-img)
            if [[ $# -lt 2 ]]; then
                echo "Error: --snapshot-img requires a qcow2 path argument" >&2
                exit 1
            fi
            SNAP_IMG="$2"
            shift 2
            ;;
        --snapshot-img=*)
            SNAP_IMG="${1#*=}"
            shift
            ;;
        --smp)
            if [[ $# -lt 2 ]]; then
                echo "Error: --smp requires a CPU count (1 or 2)" >&2
                exit 1
            fi
            SMP_CPUS="$2"
            shift 2
            ;;
        --smp=*)
            SMP_CPUS="${1#*=}"
            shift
            ;;
        --hmi)
            if [[ $# -lt 2 ]]; then
                echo "Error: --hmi requires a path argument" >&2
                exit 1
            fi
            HMI_SRC="$2"
            shift 2
            ;;
        --hmi=*)
            HMI_SRC="${1#*=}"
            shift
            ;;
        --profile-env)
            if [[ $# -lt 2 ]]; then
                echo "Error: --profile-env requires a KEY=VAL argument" >&2
                exit 1
            fi
            PROFILE_ENV+=("$2")
            shift 2
            ;;
        --profile-env=*)
            PROFILE_ENV+=("${1#*=}")
            shift
            ;;
        --vip-image)
            if [[ $# -lt 2 ]]; then
                echo "Error: --vip-image requires a path argument" >&2
                exit 1
            fi
            VIP_IMAGE="$2"
            VIP_IMAGE_EXPLICIT=1
            shift 2
            ;;
        --vip-image=*)
            VIP_IMAGE="${1#*=}"
            VIP_IMAGE_EXPLICIT=1
            shift
            ;;
        --vip-dflash)
            if [[ $# -lt 2 ]]; then
                echo "Error: --vip-dflash requires a path argument" >&2
                exit 1
            fi
            VIP_DFLASH="$2"
            VIP_DFLASH_EXPLICIT=1
            shift 2
            ;;
        --vip-dflash=*)
            VIP_DFLASH="${1#*=}"
            VIP_DFLASH_EXPLICIT=1
            shift
            ;;
        --vip-gdb)
            if [[ $# -lt 2 ]]; then
                echo "Error: --vip-gdb requires a TCP port argument" >&2
                exit 1
            fi
            VIP_GDB="$2"
            shift 2
            ;;
        --vip-gdb=*)
            VIP_GDB="${1#*=}"
            shift
            ;;
        -*)
            echo "Unknown option: $1" >&2
            echo "Usage: $0 [<firmware.tar>] [--fw <firmware.tar>] [--base-rootfs <dir>] [--coding-file <path>] [--dry-run] [--rebuild] [--sd <sd_img>] [--pss-img <pss_img>] [--usb <usb_img>] [--headless] [--monitor <unix-socket>] [--qmp <unix-socket>] [--cmd-sock <unix-socket>] [--snapshot-img <qcow2>] [--smp <1|2>] [--hmi <path>] [--profile-env KEY=VAL]... [--vip-image <path>] [--vip-dflash <path>] [--vip-gdb <port>]" >&2
            exit 1
            ;;
        *)
            if [[ -z "$FW_SRC" ]]; then
                FW_SRC="$1"
                FW_EXPLICIT=1
                shift
            else
                echo "Unexpected argument: $1" >&2
                exit 1
            fi
            ;;
    esac
done

if [[ "$SMP_CPUS" != "1" && "$SMP_CPUS" != "2" ]]; then
    echo "Error: --smp / QEMU_SMP must be 1 or 2 for i.MX6DL (got: $SMP_CPUS)" >&2
    exit 1
fi

if [[ "$BASE_ROOTFS_SET" -eq 1 ]]; then
    if [[ -z "$BASE_ROOTFS" ]] || [[ ! -f "$BASE_ROOTFS/usr/local/qte4.7.4/lib/libQtCore.so.4.7.4" ]]; then
        echo "Error: --base-rootfs missing usr/local/qte4.7.4/lib/libQtCore.so.4.7.4 (got: $BASE_ROOTFS)" >&2
        exit 1
    fi
fi

BASE_ROOTFS_ABS=""
if [[ -n "$BASE_ROOTFS" ]]; then
    BASE_ROOTFS_ABS="$(cd "$BASE_ROOTFS" && pwd -P)"
fi

if [[ "$FW_EXPLICIT" -eq 0 ]]; then
    if [[ -n "$HMI_SRC" ]]; then
        # Running just the HMI in the emulator layers QEMU shims + --hmi on top
        # of the shim-free CFW rootfs.
        FW_SRC="$ROOT_DIR/build/cfw/rcd330-cfw-5624_VW_PQ_ROW.tar"
        CFW_DEFAULT=1
        if [[ "$DRY_RUN" -eq 0 ]] && \
           [[ "$REBUILD" -eq 1 || ! -f "$FW_SRC" || "$ROOT_DIR/tools/build_cfw_rootfs.py" -nt "$FW_SRC" ]]; then
            echo "Building shim-free CFW rootfs ($FW_SRC)..."
            python3 "$ROOT_DIR/tools/build_cfw_rootfs.py"
        fi
    else
        FW_SRC="$ROOT_DIR/original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
    fi
fi

FW_PROBE_TAR="$FW_SRC"
if [[ "$CFW_DEFAULT" -eq 1 && "$DRY_RUN" -eq 1 && ! -f "$FW_SRC" ]]; then
    # Keep --dry-run side-effect-free when build/cfw/*.tar has not been built yet:
    # probe VIP metadata against its 5624 base archive (identical vipImage.bin).
    FW_PROBE_TAR="$ROOT_DIR/original-fw/std_plus_pss-6.5inch_5624_VW_PQ_ROW.tar"
fi

if [[ ! -f "$FW_PROBE_TAR" || "$FW_SRC" != *.tar ]]; then
    echo "Error: firmware source must be an existing .tar archive (got: $FW_SRC)" >&2
    exit 1
fi

FW_BASE="$(basename "$FW_SRC" .tar)"
if [[ "$CFW_DEFAULT" -eq 1 ]]; then
    FW_ID="$FW_BASE"
else
    FW_DIR_ABS="$(cd "$(dirname "$FW_SRC")" && pwd -P)"
    if [[ "$FW_DIR_ABS" == "$ROOT_DIR/original-fw" || "$FW_DIR_ABS" == "$ROOT_DIR/build/cfw" ]]; then
        FW_ID="$FW_BASE"
    else
        PATH_HASH="$(printf '%s' "$FW_DIR_ABS/$FW_BASE.tar" | cksum | awk '{print $1}')"
        FW_ID="${FW_BASE}_${PATH_HASH}"
    fi
fi
if [[ -n "$BASE_ROOTFS" ]]; then
    FW_ID="${FW_ID}_base"
fi

CACHE_DIR="$ROOT_DIR/build/cache/$FW_ID"
ZIMAGE="$CACHE_DIR/zImage"
STOCK_ROOTFS="$CACHE_DIR/rootfs.cpio.gz"
CACHE_VIP_IMAGE="$CACHE_DIR/vipImage.bin"
ROOTFS="$STOCK_ROOTFS"
VARIANT_ARGS=()
if [[ -n "$HMI_SRC" ]]; then
    VARIANT_ARGS+=(--hmi "$HMI_SRC")
fi
for kv in ${PROFILE_ENV[@]+"${PROFILE_ENV[@]}"}; do
    VARIANT_ARGS+=(--profile-env "$kv")
done
if [[ ${#VARIANT_ARGS[@]} -gt 0 ]]; then
    # build_rootfs.sh writes the variant next to (never over) the stock cpio.
    ROOTFS="$CACHE_DIR/rootfs_hmi.cpio.gz"
fi
if [[ -z "$CODING_FILE" ]]; then
    CODING_FILE="$ROOT_DIR/build/coding/${FW_ID}.json"
fi

VIP_CODING_JSON="$(python3 "$ROOT_DIR/tools/rcd330_coding.py" load --coding-file "$CODING_FILE" --fw-id "$FW_ID")"
CODING_PLATFORM="$(python3 -c 'import json, sys; print(json.loads(sys.argv[1])["config"]["platform"])' "$VIP_CODING_JSON")"

tar_has_vip() {
    tar -tf "$1" 2>/dev/null | grep -Eq '^(\./)?vipImage\.bin$'
}

resolve_platform_vip() {
    # When --vip-image was not given explicitly, ensure the RH850 vipImage.bin
    # matches CODING_PLATFORM (PQ vs MQB are distinct RH850 firmware builds;
    # a PQ VIP always reports platform=1 via IPCL 0x0E:0x02).
    if [[ "$VIP_IMAGE_EXPLICIT" -eq 1 ]]; then
        return 0
    fi
    local dry_arg=()
    if [[ "$DRY_RUN" -eq 1 ]]; then
        dry_arg=(--dry-run)
    fi
    local res
    if ! res="$(python3 "$ROOT_DIR/tools/rcd330_coding.py" resolve-vip \
        --platform "$CODING_PLATFORM" \
        --default-vip "$VIP_IMAGE" \
        --fw-tar "$FW_PROBE_TAR" \
        --repo-root "$ROOT_DIR" \
        ${dry_arg[@]+"${dry_arg[@]}"})"; then
        exit 1
    fi
    local resolved overridden def_plat
    resolved="$(python3 -c 'import json, sys; print(json.loads(sys.argv[1])["vip_image"])' "$res")"
    overridden="$(python3 -c 'import json, sys; print(1 if json.loads(sys.argv[1]).get("overridden") else 0)' "$res")"
    def_plat="$(python3 -c 'import json, sys; print(json.loads(sys.argv[1]).get("default_platform", ""))' "$res")"
    if [[ "$overridden" -eq 1 ]]; then
        VIP_IMAGE="$resolved"
        if [[ "$VIP_DFLASH_EXPLICIT" -eq 0 ]]; then
            local plat_lower
            plat_lower="$(printf '%s' "$CODING_PLATFORM" | tr '[:upper:]' '[:lower:]')"
            VIP_DFLASH="$CACHE_DIR/vip_dflash_${plat_lower}.bin"
        fi
        if [[ "$DRY_RUN" -eq 0 ]]; then
            echo "Coding selects ${CODING_PLATFORM}, but ${FW_ID} bundles a ${def_plat} RH850 vipImage.bin; using ${CODING_PLATFORM} VIP: ${VIP_IMAGE}"
        fi
    fi
}

if [[ -n "$PSS_IMG" && -d "$PSS_IMG" ]]; then
    echo "Error: --pss-img must be a file path, got directory: $PSS_IMG" >&2
    exit 1
fi
if [[ -n "$SNAP_IMG" && -d "$SNAP_IMG" ]]; then
    echo "Error: --snapshot-img must be a file path, got directory: $SNAP_IMG" >&2
    exit 1
fi

if [[ -n "$VIP_IMAGE" && ! -f "$VIP_IMAGE" ]]; then
    echo "Error: --vip-image must be an existing file (got: $VIP_IMAGE)" >&2
    exit 1
fi
if [[ -n "$VIP_GDB" ]] && ( ! [[ "$VIP_GDB" =~ ^[0-9]+$ ]] || (( VIP_GDB < 1 || VIP_GDB > 65535 )) ); then
    echo "Error: --vip-gdb must be an integer port 1..65535 (got: $VIP_GDB)" >&2
    exit 1
fi

if [[ "$DRY_RUN" -eq 0 ]]; then
    NEED_STAGE=0
    if [[ "$REBUILD" -eq 1 || ! -f "$ZIMAGE" || ! -f "$STOCK_ROOTFS" ]] || guest_media_changed; then
        NEED_STAGE=1
    elif [[ -z "$VIP_IMAGE" && ! -f "$CACHE_VIP_IMAGE" ]] && tar_has_vip "$FW_SRC"; then
        NEED_STAGE=1
    elif [[ -n "$BASE_ROOTFS_ABS" ]] && \
         [[ ! -f "$CACHE_DIR/.base_rootfs" || "$(cat "$CACHE_DIR/.base_rootfs" 2>/dev/null || true)" != "$BASE_ROOTFS_ABS" ]]; then
        NEED_STAGE=1
    elif [[ -z "$BASE_ROOTFS_ABS" && -e "$CACHE_DIR/.base_rootfs" ]]; then
        NEED_STAGE=1
    else
        for dep in \
            "$FW_SRC" \
            "$CODING_FILE" \
            "$ROOT_DIR/tools/rcd330_coding.py" \
            "$ROOT_DIR/tools/build_rootfs.sh" \
            "$ROOT_DIR/tools/guest_media.sh" \
            "$FACTORY_BASE_CPIO" \
            "$ROOT_DIR/tools/build_shims.sh" \
            "$ROOT_DIR/tools/arm_gl/gl_fb_shim.c" \
            "$ROOT_DIR/tools/arm_gl/gl_fb_shim.ver" \
            "$ROOT_DIR/tools/arm_hal_shim/hal_gpio_shim.c" \
            "$ROOT_DIR/tools/arm_hal_shim/hal_gpio_shim.ver" \
            "$ROOT_DIR/tools/arm_init/init.c" \
            "$ROOT_DIR/tools/prebuilt/libEGL.so.1" \
            "$ROOT_DIR/tools/prebuilt/libhal_gpio_shim.so" \
            "$ROOT_DIR/tools/prebuilt/init"; do
            if [[ -e "$dep" ]] && [[ "$dep" -nt "$STOCK_ROOTFS" ]]; then
                NEED_STAGE=1
                break
            fi
        done
        if [[ "$NEED_STAGE" -eq 0 && -n "$BASE_ROOTFS" ]] && \
           [[ "$BASE_ROOTFS/usr/local/qte4.7.4/lib/libQtCore.so.4.7.4" -nt "$STOCK_ROOTFS" ]]; then
            NEED_STAGE=1
        fi
    fi

    if [[ "$NEED_STAGE" -eq 1 ]]; then
        echo "Staging firmware $FW_ID from $FW_SRC..."
        BUILD_ARGS=(--fw "$FW_SRC" --coding-file "$CODING_FILE")
        if [[ -n "$BASE_ROOTFS" ]]; then
            BUILD_ARGS+=(--base-rootfs "$BASE_ROOTFS")
        fi
        if [[ "$REBUILD" -eq 1 ]]; then
            BUILD_ARGS+=(--force)
        fi
        "$ROOT_DIR/tools/build_rootfs.sh" "${BUILD_ARGS[@]}"
    fi

    if [[ -z "$VIP_IMAGE" && -f "$CACHE_VIP_IMAGE" ]]; then
        VIP_IMAGE="$CACHE_VIP_IMAGE"
    fi
    if [[ -z "$VIP_IMAGE" ]]; then
        echo "Error: RH850 vipImage.bin is required (not found in $FW_SRC and --vip-image not provided)" >&2
        exit 1
    fi
    resolve_platform_vip
    if [[ -z "$VIP_DFLASH" ]]; then
        VIP_DFLASH="$CACHE_DIR/vip_dflash.bin"
    fi

    if [[ -n "$PSS_IMG" && ! -e "$PSS_IMG" ]]; then
        echo "Creating 33 MiB persistent FAT32 /pss image ($PSS_IMG)..."
        python3 "$ROOT_DIR/tools/pss_fat32.py" "$PSS_IMG"
    fi

    NEED_QEMU_BUILD=0
    if [[ ! -x "$QEMU_BIN" ]] || ! "$QEMU_BIN" --version >/dev/null 2>&1 || \
       [[ ! -x "$QEMU_RH850_BIN" ]] || ! "$QEMU_RH850_BIN" --version >/dev/null 2>&1 || \
       ( [[ -n "$SNAP_IMG" ]] && [[ ! -e "$SNAP_IMG" ]] && [[ ! -x "$QEMU_IMG_BIN" ]] ); then
        NEED_QEMU_BUILD=1
    fi
    if [[ "$NEED_QEMU_BUILD" -eq 1 ]]; then
        echo "Building QEMU (qemu-system-arm + qemu-system-rh850)..."
        "$ROOT_DIR/tools/build_qemu.sh"
    fi

    if [[ -n "$SNAP_IMG" && ! -e "$SNAP_IMG" ]]; then
        mkdir -p "$(dirname "$SNAP_IMG")"
        echo "Creating 16 MiB qcow2 VMState snapshot image ($SNAP_IMG)..."
        "$QEMU_IMG_BIN" create -f qcow2 "$SNAP_IMG" 16M >/dev/null
    fi

    if [[ ${#VARIANT_ARGS[@]} -gt 0 ]]; then
        VARIANT_BUILD_ARGS=(--fw "$FW_SRC" --coding-file "$CODING_FILE")
        if [[ -n "$BASE_ROOTFS" ]]; then
            VARIANT_BUILD_ARGS+=(--base-rootfs "$BASE_ROOTFS")
        fi
        "$ROOT_DIR/tools/build_rootfs.sh" "${VARIANT_BUILD_ARGS[@]}" "${VARIANT_ARGS[@]}"
    fi

    NEED_GUI_BUILD=0
    if [[ "$HEADLESS" -eq 1 ]]; then
        NEED_GUI_BUILD=0
    elif [[ "$REBUILD" -eq 1 ]] || [[ ! -x "$GUI_BIN" ]]; then
        NEED_GUI_BUILD=1
    elif [[ -n "$(find "$ROOT_DIR/tools/rcd330_gui" -type f -newer "$GUI_BIN" -print -quit 2>/dev/null)" ]] || \
         [[ "$ROOT_DIR/tools/build_gui.sh" -nt "$GUI_BIN" ]]; then
        NEED_GUI_BUILD=1
    fi

    if [[ "$NEED_GUI_BUILD" -eq 1 ]]; then
        echo "Building native RCD 330 Qt6 GUI ($GUI_BIN)..."
        "$ROOT_DIR/tools/build_gui.sh"
    fi
else
    if [[ -z "$VIP_IMAGE" ]]; then
        if [[ -f "$CACHE_VIP_IMAGE" ]] || tar_has_vip "$FW_PROBE_TAR"; then
            VIP_IMAGE="$CACHE_VIP_IMAGE"
        fi
    fi
    if [[ -z "$VIP_IMAGE" ]]; then
        echo "Error: RH850 vipImage.bin is required (not found in $FW_SRC and --vip-image not provided)" >&2
        exit 1
    fi
    resolve_platform_vip
    if [[ -z "$VIP_DFLASH" ]]; then
        VIP_DFLASH="$CACHE_DIR/vip_dflash.bin"
    fi
fi

QEMU_CMD=(
    "$QEMU_BIN"
    -M rcd330
    -smp "$SMP_CPUS"
    -kernel "$ZIMAGE"
    -initrd "$ROOTFS"
)

if [[ -n "$SD_IMG" ]]; then
    QEMU_CMD+=(-drive "if=sd,index=0,file=$SD_IMG,format=raw")
fi
if [[ -n "$SNAP_IMG" ]]; then
    QEMU_CMD+=(-drive "if=none,id=vmstate,file=$SNAP_IMG,format=qcow2,node-name=vmstate-node")
fi

KERNEL_APPEND="console=ttymxc0,115200 lpj=1000000 rdinit=/sbin/init"
if [[ -n "$PSS_IMG" ]]; then
    KERNEL_APPEND="$KERNEL_APPEND rcd330.pss=1"
    QEMU_CMD+=(
        -drive "if=none,id=pssimg,file=$PSS_IMG,format=raw"
        -device "usb-bot,id=usbbot,bus=usb-bus.0"
    )
    if [[ -n "$USB_IMG" ]]; then
        QEMU_CMD+=(
            -drive "if=none,id=usbstick,file=$USB_IMG,format=raw"
            -device "scsi-hd,bus=usbbot.0,lun=0,drive=usbstick,scsi_version=2"
            -device "scsi-hd,bus=usbbot.0,lun=1,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2"
        )
    else
        QEMU_CMD+=(
            -device "scsi-hd,bus=usbbot.0,lun=0,drive=pssimg,vendor=RCD330,product=PSS_STORAGE,scsi_version=2"
        )
    fi
elif [[ -n "$USB_IMG" ]]; then
    QEMU_CMD+=(
        -drive "if=none,id=usbstick,file=$USB_IMG,format=raw"
        -device "usb-storage,drive=usbstick,bus=usb-bus.0"
    )
fi

QEMU_CMD+=(
    -append "$KERNEL_APPEND"
    -display none
)
if [[ "$HEADLESS" -eq 0 ]]; then
    QEMU_CMD+=(-vnc "127.0.0.1:${VNC_DISPLAY}")
fi
QEMU_CMD+=(
    -serial stdio
)
if [[ -n "$CMD_SOCK" ]]; then
    QEMU_CMD+=(-serial "unix:${CMD_SOCK},server,nowait")
fi
QEMU_CMD+=(
    -chardev "socket,id=vipctl,host=127.0.0.1,port=${VIP_PORT},server=on,wait=off"
    -global rcd330-vip.chardev=vipctl
)
VIP_CODING_GLOBALS="$(python3 -c '
import json, sys
cfg = json.loads(sys.argv[1])["config"]
plat = 1 if cfg["platform"] == "PQ" else 2
brand = 1 if cfg["brand"] == "SKODA" else 2
can_speed = 1 if cfg["can_speed"] == "HS" else 2
coding_hex = cfg["coding_hex"]
veh = (bytes.fromhex(coding_hex)[6] & 0x3F) if plat == 1 else int(cfg["vehicle_mqb"])
speakers = int(cfg["speakers"])
eng_mode = 1 if cfg.get("eng_mode") else 0
part_num = cfg["part_number"] if cfg["part_number"].strip() else "6RD035187B "
args = [
    f"rcd330-vip.platform={plat}",
    f"rcd330-vip.brand={brand}",
    f"rcd330-vip.vehicle={veh}",
    f"rcd330-vip.can-speed={can_speed}",
    f"rcd330-vip.speakers={speakers}",
    f"rcd330-vip.eng-mode={eng_mode}",
    f"rcd330-vip.part-num={part_num}",
    f"rcd330-vip.coding-hex={coding_hex}",
]
print("\n".join(args))
' "$VIP_CODING_JSON")"
while IFS= read -r vip_arg; do
    QEMU_CMD+=(-global "$vip_arg")
done <<< "$VIP_CODING_GLOBALS"
if [[ -n "$MONITOR_SOCK" ]]; then
    QEMU_CMD+=(-monitor "unix:${MONITOR_SOCK},server,nowait")
fi
if [[ -n "$QMP_SOCK" ]]; then
    QEMU_CMD+=(-qmp "unix:${QMP_SOCK},server,nowait")
fi

# Keep Unix socket path short (< 104B macOS sun_path limit)
VIP_BRIDGE_SOCK="/tmp/rcd330_vip_$$.sock"
QEMU_CMD+=(
    -chardev "socket,id=vipbr,path=${VIP_BRIDGE_SOCK},server=on,wait=off"
    -global rcd330-vip.bridge-chr=vipbr
)
VIP_MACHINE="rh850-f1l"
if [[ -n "$VIP_DFLASH" ]]; then
    VIP_MACHINE="${VIP_MACHINE},dflash-file=${VIP_DFLASH//,/,,}"
fi
VIP_QEMU_CMD=(
    "$QEMU_RH850_BIN"
    -M "$VIP_MACHINE"
    -display none
    -serial none
    -monitor none
    -chardev "socket,id=vipbr,path=${VIP_BRIDGE_SOCK},reconnect-ms=100"
    -global rh850-f1l-csih-dmac.chardev=vipbr
    -kernel "$VIP_IMAGE"
)
if [[ -n "$VIP_GDB" ]]; then
    VIP_QEMU_CMD+=(-gdb "tcp::${VIP_GDB}" -S)
else
    VIP_QEMU_CMD+=(-S)
    QEMU_CMD+=(-global rcd330-vip.defer-vip-start=true)
fi

GUI_CMD=(
    "$GUI_BIN"
    --vip-host 127.0.0.1
    --vip-port "$VIP_PORT"
    --vnc-host 127.0.0.1
    --vnc-port "$VNC_PORT"
    --fw-name "$FW_ID"
    --coding-file "$CODING_FILE"
    --coding-script "$ROOT_DIR/tools/rcd330_coding.py"
)

if [[ "$DRY_RUN" -eq 1 ]]; then
    echo "FW_ID=$FW_ID"
    echo "ZIMAGE=$ZIMAGE"
    echo "ROOTFS=$ROOTFS"
    echo "VIP_IMAGE=$VIP_IMAGE"
    printf '%q ' "${QEMU_CMD[@]}"
    printf '\n'
    printf '%q ' "${VIP_QEMU_CMD[@]}"
    printf '\n'
    if [[ "$HEADLESS" -eq 0 ]]; then
        printf '%q ' "${GUI_CMD[@]}"
        printf '\n'
    fi
    exit 0
fi

QEMU_PID=""
VIP_QEMU_PID=""
CLEANED_UP=0
cleanup() {
    if [[ "$CLEANED_UP" -eq 1 ]]; then
        return 0
    fi
    CLEANED_UP=1
    if [[ -n "$VIP_QEMU_PID" ]] && kill -0 "$VIP_QEMU_PID" 2>/dev/null; then
        kill "$VIP_QEMU_PID" 2>/dev/null || true
        wait "$VIP_QEMU_PID" 2>/dev/null || true
    fi
    if [[ -n "$QEMU_PID" ]] && kill -0 "$QEMU_PID" 2>/dev/null; then
        kill "$QEMU_PID" 2>/dev/null || true
        wait "$QEMU_PID" 2>/dev/null || true
    fi
    if [[ -n "$VIP_BRIDGE_SOCK" && -e "$VIP_BRIDGE_SOCK" ]]; then
        rm -f "$VIP_BRIDGE_SOCK"
    fi
}

start_vip_qemu() {
    local i=0
    while [[ ! -S "$VIP_BRIDGE_SOCK" && $i -lt 60 ]]; do
        if ! kill -0 "$QEMU_PID" 2>/dev/null; then
            echo "Error: qemu-system-arm exited before creating $VIP_BRIDGE_SOCK" >&2
            return 1
        fi
        sleep 0.05
        i=$((i + 1))
    done
    if [[ ! -S "$VIP_BRIDGE_SOCK" ]]; then
        echo "Error: timed out waiting for $VIP_BRIDGE_SOCK" >&2
        return 1
    fi
    "${VIP_QEMU_CMD[@]}" &
    VIP_QEMU_PID=$!
    sleep 0.15
    if ! kill -0 "$VIP_QEMU_PID" 2>/dev/null; then
        echo "Error: qemu-system-rh850 exited immediately on startup" >&2
        return 1
    fi
}

if [[ "$HEADLESS" -eq 1 ]]; then
    echo "Starting headless dual-QEMU RCD 330 ($FW_ID + RH850 VIP $(basename "$VIP_IMAGE"), bridge ${VIP_BRIDGE_SOCK})..."
    trap cleanup EXIT INT TERM
    "${QEMU_CMD[@]}" <&0 &
    QEMU_PID=$!
    start_vip_qemu
    wait "$QEMU_PID"
    exit $?
fi

echo "Starting QEMU RCD 330 ($FW_ID)..."
echo "Co-simulating RH850 VIP ($(basename "$VIP_IMAGE")) via ${VIP_BRIDGE_SOCK}..."
echo "Launching native RCD 330 window (VNC 127.0.0.1:${VNC_PORT}, VIP 127.0.0.1:${VIP_PORT})..."
echo "Serial TTY (ttymxc0 / UART1) will appear below once kernel switches from earlyprintk (~5s)..."

trap cleanup EXIT INT TERM
"${QEMU_CMD[@]}" &
QEMU_PID=$!
start_vip_qemu

"${GUI_CMD[@]}" --qemu-pid "$QEMU_PID"
