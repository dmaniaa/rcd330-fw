// Stock source: control_logic/mode/media/vmediacmdfilter.cpp
#include "control_logic/mode/media/vmediacmdfilter.h"

#include "control_logic/mode/ifilteractions.h"
#include "control_logic/subsystem/media/vmediaproxy.h"

namespace {

const uint8_t kMediaCommand = 0x0b;
const uint8_t kPopNoDisc = 0x8b;
const uint8_t kPopDisc = 0x5e;
const uint8_t kPopDeviceError = 0x96;
const uint8_t kScrCar = 10;

}  // namespace

// 0x000acaf8 VMediaCmdFilter::VMediaCmdFilter
VMediaCmdFilter::VMediaCmdFilter(IFilterActions* actions) : VBaseFilter(actions) {}

// Stock 0x000acab0 (no decompile export).
VMediaCmdFilter::~VMediaCmdFilter() {}

// Name is ours: the popup block repeated in 0x000ac75c.
void VMediaCmdFilter::ShowDiscPopup(bool car_flag) {
    const int power = m_actions->GetPowerState();
    if (power != 3 && power != 6 && !m_actions->GetRemoteWakeFlag()) return;
    if (car_flag && (m_actions->GetCurrentScreen() == kScrCar || m_actions->IsScreenInStack(kScrCar))) return;
    if (m_actions->GetPopPageState(kPopDeviceError) == 1) return;
    m_actions->ShowPopPage(kPopDisc);
    m_actions->ResetPopTimer(kPopDisc);
}

// Stock 0x000ac75c (no decompile export).
// The message passes on unchanged.
// STOCK-QUIRK: stock passes para[2] to OnShuffleOpera / OnRepeatOpera,
// which ignore it.
FILTER_MSG VMediaCmdFilter::HandleCmdMsg(const FILTER_MSG& msg) {
    if (msg.para[0] != kMediaCommand || m_actions == 0) return msg;
    VMediaProxy* media = VMediaProxy::Instance();
    const bool car_flag = m_actions->IsScreenShown(kScrCar) && m_actions->GetCarPageFlag() != 0;
    switch (msg.para[1]) {
    case 0: media->OnNextOpera(); break;
    case 1: media->OnPreviousOpera(); break;
    case 2: media->OnFfOpera(); break;
    case 3: media->OnRwOpera(); break;
    case 4: media->OnShuffleOpera(); break;
    case 5: media->OnRepeatOpera(); break;
    case 6: media->OnPlayOpera(0); break;
    case 7: media->OnPauseOpera(); break;
    case 8: media->OnLoadOrEjectOpera(); break;
    case 9:  // CD eject key
        if (m_actions->GetDiscStatus() == 0) break;
        if (!m_actions->IsMediaDeviceAvailable(0)) {
            m_actions->ShowPopPage(kPopNoDisc);
            m_actions->ResetPopTimer(kPopNoDisc);
            break;
        }
        media->OnEjectOpera();
        ShowDiscPopup(car_flag);
        break;
    case 10:  // CD force eject
        if (!m_actions->IsMediaDeviceAvailable(0)) {
            m_actions->ShowPopPage(kPopNoDisc);
            m_actions->ResetPopTimer(kPopNoDisc);
        } else {
            ShowDiscPopup(car_flag);
        }
        media->OnForceEjectOpera();
        break;
    default:
        break;
    }
    return msg;
}
