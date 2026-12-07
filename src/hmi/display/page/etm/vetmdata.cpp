// File name is ours; stock name unknown.
#include "display/page/etm/vetmdata.h"

namespace {

VETMData* g_etmData = 0;  // 0x00a0d428

} // namespace

// TODO(phase3h): the two QStrings (+0x24, +0x28), the 0x1a-byte block at
// +0x08 and the rest of the 0x111c-byte store.
// 0x00207bfc VETMData::VETMData
VETMData::VETMData() : m_tuner_ps_mode(2) {}

// 0x00207dd4 VETMData::Instance
VETMData* VETMData::Instance() {
    if (g_etmData == 0) {
        g_etmData = new VETMData();
    }
    return g_etmData;
}

// 0x00207eb4 VETMData::GetTunerPsMode
// Name is ours.
int VETMData::GetTunerPsMode() const {
    return m_tuner_ps_mode;
}
