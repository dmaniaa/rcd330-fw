// Stock source: display/page/car/vcarsetupdata.cpp
#include "display/page/car/vcarsetupdata.h"

namespace {
VCarSetupData* g_carSetupData = 0;
} // namespace

// 0x003057d8 VCarSetupData::VCarSetupData
VCarSetupData::VCarSetupData() : m_mfaResetType(0), m_cursorShowFlag(false) {}

VCarSetupData::~VCarSetupData() {}

VCarSetupData* VCarSetupData::Instance() {
    if (!g_carSetupData) {
        g_carSetupData = new VCarSetupData();
    }
    return g_carSetupData;
}
