// Stock source: control_logic/mode/camera/vcameranotifyfilter.cpp
#include "control_logic/mode/camera/vcameranotifyfilter.h"

#include "control_logic/mode/ifilteractions.h"

namespace {
const uint8_t kSubsysCamera = 0x0b;
const uint8_t kKindRvc = 0x03;
const uint8_t kPopOps = 0x0b;
const uint8_t kPopRvc = 0x0e;
const uint8_t kPopCamHint = 0x11;
} // namespace

// 0x000ac6a4 VCameraNotifyFilter::VCameraNotifyFilter
VCameraNotifyFilter::VCameraNotifyFilter(IFilterActions* actions) : VBaseFilter(actions) {}

// 0x000ac2e0 VCameraNotifyFilter::HandleCameraRvc
FILTER_MSG VCameraNotifyFilter::HandleCameraRvc(const FILTER_MSG& msg) {
    FILTER_MSG out = msg;
    const uint8_t rvc = msg.para[2];
    if (rvc != 1) {
        // Close OPS and RVC popups, restore backlight, notify audio off.
        // TODO(phase3j): VCameraProxy::CloseCamera / ResetCamera (0x0004d20c / 0x0004cfe4).
        m_actions->ClosePopPage(kPopOps);
        m_actions->ClosePopPage(kPopRvc);
        m_actions->CheckBacklightAfterCamera();
        m_actions->SetRvcOffNotify();
        out.para[2] = rvc;
        return out;
    }

    const int mode = m_actions->GetOpsPopupMode();
    const int appSession = m_actions->GetAppConnectSessionState();
    switch (mode) {
    case 1:
    case 2:
        m_actions->ShowPopPage(kPopOps);
        m_actions->ClosePopPage(kPopRvc);
        m_actions->ClosePopPage(kPopCamHint);
        m_actions->SetRvcOnNotify();
        break;
    case 3:
        // RVC video-lock boundary: no V4L2 camera capture in Phase 3f.
        // TODO(phase3j): VCameraProxy::OpenCamera / video lock (0x0004d518 / 0x0004cf98).
        m_actions->SetRvcOnNotify();
        break;
    case 4:
        // Direct RVC popup boundary (without V4L2 lock delay) when AppConnect session is 0 or 3.
        if (appSession == 0 || appSession == 3) {
            m_actions->ShowPopPage(kPopRvc);
            m_actions->ClosePopPage(kPopOps);
        }
        m_actions->SetRvcOnNotify();
        break;
    case 5:
        // Toggle between RVC (0x0e) and OPS (0x0b).
        if (m_actions->GetPopPageState(kPopRvc) == 1) {
            m_actions->ShowPopPage(kPopOps);
            m_actions->ClosePopPage(kPopRvc);
            m_actions->ClosePopPage(kPopCamHint);
            m_actions->SetRvcOnNotify();
        } else if (m_actions->GetPopPageState(kPopOps) == 1) {
            // OPS -> RVC boundary (TODO(phase3j): VCameraProxy video lock).
            m_actions->SetRvcOnNotify();
        }
        break;
    default:
        break;
    }
    out.para[2] = rvc;
    return out;
}

// Stock 0x000ac67c (no decompile export): VCameraNotifyFilter::HandleMsg.
FILTER_MSG VCameraNotifyFilter::HandleMsg(const FILTER_MSG& msg) {
    if (msg.valid == kFilterNotify && msg.para[0] == kSubsysCamera && msg.para[1] == kKindRvc) {
        return HandleCameraRvc(msg);
    }
    return msg;
}
