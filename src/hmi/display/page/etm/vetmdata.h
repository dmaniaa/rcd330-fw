// File name is ours; stock name unknown. Class name is ours.
//
// ETM (engineering mode) setup store, stock singleton 0x00207dd4 (0x111c
// bytes, ctor 0x00207bfc). Only the word VAMFMProxy::RecieveVmfMsg reads
// for the 0x3b tuner monitor is ported; the rest (version strings, tuner
// special setup) is TODO(phase3h). Portable: no Qt.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMDATA_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMDATA_H

#include <stdint.h>

class VETMData {
public:
    static VETMData* Instance();

    // +0x00: 1 makes VAMFMProxy trim the 0x3b monitor PS; the ctor sets 2
    // and nothing in the ported HMI writes it. Name is ours.
    int GetTunerPsMode() const;

private:
    VETMData();

    int32_t m_tuner_ps_mode;  // +0x00 (2)
    // +0x04: the ctor sets 6 (TODO(phase3h), not kept).
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMDATA_H
