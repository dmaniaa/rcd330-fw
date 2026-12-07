// File name is ours; stock name unknown.
// Portable byte builders for the VAMFMProxy -> VIP tuner commands (group 0x6f
// payloads handed to VBaseProxy::SendMsg 0x0005ff4c). The vamfmproxy.cpp senders
// call these and send b[0..len); host tests pin every row to the decompiled
// stock sender.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AMFM_AMFM_CMD_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_AMFM_AMFM_CMD_H

#include <stdint.h>

// b = {0x8f, 0x22, 0x00, n, item, p1, p2}; len = 4 + n bytes are sent. len 0
// means send nothing.
struct AmfmCmd {
    uint8_t len;
    uint8_t b[7];
};

AmfmCmd AmfmCmdGetCurrentInfo();
AmfmCmd AmfmCmdTunerList();
AmfmCmd AmfmCmdGetStaionListInfo(uint8_t listType);
AmfmCmd AmfmCmdManualSeekUp();
AmfmCmd AmfmCmdManualSeekDn();
AmfmCmd AmfmCmdManualRepeatSeekUp();
AmfmCmd AmfmCmdManualRepeatSeekDn();
AmfmCmd AmfmCmdStep(int steps);
AmfmCmd AmfmCmdSeekUp();
AmfmCmd AmfmCmdSeekDn();
AmfmCmd AmfmCmdSeekStop();
AmfmCmd AmfmCmdSeekCancel();
// mode == 1 -> list type 2, anything else -> 1 (stock also stores that byte at
// proxy +0x4a, which GetStaionListInfo then sends).
AmfmCmd AmfmCmdStationListType(int mode);
// bandIdx = proxy +0x12; mode 2/3/other pick p1 per band group (see .cpp).
AmfmCmd AmfmCmdBandMode(uint8_t bandIdx, int mode);
AmfmCmd AmfmCmdPrestSet(int index);
AmfmCmd AmfmCmdPrestCall(int index);
AmfmCmd AmfmCmdScan();
AmfmCmd AmfmCmdScanStop();
AmfmCmd AmfmCmdScanCancle();
AmfmCmd AmfmCmdAutoStore();
AmfmCmd AmfmCmdAutoStoreCancel();
AmfmCmd AmfmCmdInitAutoStore();
AmfmCmd AmfmCmdInitAutoStoreCancel();
AmfmCmd AmfmCmdSetFrequency(uint16_t freq);
AmfmCmd AmfmCmdDeletePreset(int index);
AmfmCmd AmfmCmdDeletePresetAll();
AmfmCmd AmfmCmdSetSeekmode(int mode);
AmfmCmd AmfmCmdGetSeekmode();
AmfmCmd AmfmCmdSetSortingSTL(int mode);
AmfmCmd AmfmCmdStationList();
AmfmCmd AmfmCmdStationOrPresetNext();
AmfmCmd AmfmCmdStationOrPresetPrevious();
AmfmCmd AmfmCmdStationListParam(uint8_t p);
AmfmCmd AmfmCmdStationlistBack();
AmfmCmd AmfmCmdStationlistStorePreset(uint8_t band, int index);
AmfmCmd AmfmCmdParaSetStart();
AmfmCmd AmfmCmdFactroyReset();
AmfmCmd AmfmCmdBand(uint8_t band);
AmfmCmd AmfmCmdBandQuery31();
AmfmCmd AmfmCmdBandQuery4f();

#endif
