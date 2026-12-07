// Stock source: control_logic/mode/amfm/vamfmnotifyfilter.cpp
#include "control_logic/mode/amfm/vamfmnotifyfilter.h"

#include "control_logic/mode/ifilteractions.h"

namespace {

const uint8_t kStateNormal = 1;
const uint8_t kStateAutoStoreFm = 0x0c;
const uint8_t kStateAutoStoreAm = 0x0d;
const uint8_t kPopAutoStore = 0x78;
const uint8_t kScrTuner = 0xf9;
const uint8_t kScrAutoStore = 0xdd;
const int kPageTuner = 1;

bool IsAutoStoreState(int st) {
    return st == kStateAutoStoreFm || st == kStateAutoStoreAm;
}

}  // namespace

// 0x000aac60 VAMFMNotifyFilter::VAMFMNotifyFilter
VAMFMNotifyFilter::VAMFMNotifyFilter(IFilterActions* actions) : VBaseFilter(actions), m_prev_msg_state(0) {}

// 0x000aaad8 VAMFMNotifyFilter::HandleNotifyMsg
FILTER_MSG VAMFMNotifyFilter::HandleNotifyMsg(const FILTER_MSG& msg) {
    const int cur = m_actions->GetTunerState();
    const int prev = m_actions->GetPrevTunerState();
    FILTER_MSG out = msg;
    if (IsAutoStoreState(prev) && cur == kStateNormal) {
        if (m_actions->IsScreenShown(kScrAutoStore) && m_actions->GetCurDisplayPage() == kPageTuner) {
            m_actions->ForceShowScreen(kScrTuner);
        }
        out.valid = kFilterCmd;
        out.type = 4;
        out.para[0] = 7;
        out.para[1] = 1;
        out.para[2] = 6;
        out.para[3] = kPopAutoStore;
    } else if (m_prev_msg_state == kStateNormal && IsAutoStoreState(cur)) {
        if (m_actions->GetTopPopPage() != kPopAutoStore) {
            m_actions->ShowPopPage(kPopAutoStore);
        }
    }
    m_prev_msg_state = msg.para[14];
    return out;
}
