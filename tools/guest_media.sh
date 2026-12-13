# Shared inputs for the Factory Base Layer and the QEMU runner's cache checks.
FACTORY_BASE_STAGE="$ROOT_DIR/build/factory_base_stage"
FACTORY_BASE_CPIO="$ROOT_DIR/build/factory_base.cpio.gz"
GUEST_MEDIA_DIR="$ROOT_DIR/original-fw/guest-codecs"
GST_PLUGIN_SCANNER="usr/libexec/gstreamer-0.10/gst-plugin-scanner"
GUEST_MEDIA_FILES=(
    usr/lib/lib_WMV789_dec_arm11_elinux.so.0.1.3
    usr/lib/lib_mp3_enc_arm12_elinux.so.2
    "$GST_PLUGIN_SCANNER"
)

guest_media_source() {
    local path="$1"
    if [[ "$path" == "$GST_PLUGIN_SCANNER" && ! -f "$GUEST_MEDIA_DIR/$path" ]]; then
        printf '%s\n' "$ROOT_DIR/extracted-fw/rcd360_pro2_skoda/rootfs/$path"
    else
        printf '%s\n' "$GUEST_MEDIA_DIR/$path"
    fi
}

guest_media_changed() {
    local path src staged
    for path in "${GUEST_MEDIA_FILES[@]}"; do
        src="$(guest_media_source "$path")"
        staged="$FACTORY_BASE_STAGE/$path"
        if [[ -f "$src" || -f "$staged" ]] && ! cmp -s "$src" "$staged"; then
            return 0
        fi
    done
    return 1
}
