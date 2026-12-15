[← 5532 Diff Index](../../README.md) · [5624 Baseline](../../../5624/services/libCarPlayAudio/README.md)

# `opt/lib/libCarPlayAudio.so` — CarPlay ALSA Audio Plugin (`5532` / `5.7.9.2`)

- **Target binary**: `opt/lib/libCarPlayAudio.so` (`20,240` B vs. `5624` `20,160` B, `.text +48` B, `.rodata +30` B, ARMv7-A ELF)
- **Decompilation results**. Ghidra wrote `150` functions out of `212` total. The total includes `62` external functions. Failures: `0`.
- **Output**: [functions/](functions) ([decompile-index.json](decompile-index.json))

## Behavioral Differences vs. `5624_vw`

- Built from `/mnt/hgfs/RTCWorkSpace/dev/Audio_Lib_CD34_org/Audio/src/CarPlayPlatformAudioALSA.c` (vs. `5624`'s `/home/wangshi/Desktop/Audio_Lib/Audio/src/CarPlayPlatformAudioALSA.c`).
- Speech/Siri stream type `4` ([`0x116b8`](functions/0x116b8.c)) only accepts `8000` or `16000` Hz (lacks `5624`'s `24000` Hz wideband support).
- Output routing ([`0x12278`](functions/0x12278.c)) sends stream types `1`, `5`, and `6` to `pcm.carplay_defoutput` (whereas `5624` keeps type `6` on `pcm.carplay`) and retains a debug `printf("open device: %s\n", ...)`.
