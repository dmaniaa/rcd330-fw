# Shared inputs for the Factory Base Layer and the QEMU runner's cache checks.
FACTORY_BASE_STAGE="$ROOT_DIR/build/factory_base_stage"
FACTORY_BASE_CPIO="$ROOT_DIR/build/factory_base.cpio.gz"
GUEST_CODEC_DIR="$ROOT_DIR/original-fw/guest-codecs/usr/lib"
GUEST_CODECS=(
    lib_WMV789_dec_arm11_elinux.so.0.1.3
    lib_mp3_enc_arm12_elinux.so.2
)

guest_codecs_changed() {
    local codec src staged
    for codec in "${GUEST_CODECS[@]}"; do
        src="$GUEST_CODEC_DIR/$codec"
        staged="$FACTORY_BASE_STAGE/usr/lib/$codec"
        if [[ -f "$src" || -f "$staged" ]] && ! cmp -s "$src" "$staged"; then
            return 0
        fi
    done
    return 1
}
