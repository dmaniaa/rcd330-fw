// Stock source: display/page/climate/vClimate_timer_range.cpp
#include "display/page/climate/vClimate_timer_range.h"

#include <stdio.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/slider.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrTimerRange = 0x24;

const uint32_t kAccentTags[8] = {
    0x42101b6f, 0x42101b70, 0x42101b71, 0x42101b72,
    0x42101b73, 0x42101b74, 0x42101b90, 0x42101b91,
};

uint32_t TimerRangeAccent() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x002b85b8 VClimateTimerRangePage::VClimateTimerRangePage
VClimateTimerRangePage::VClimateTimerRangePage()
    : m_barFill(0), m_thumbBtn(0), m_slider(0), m_minusBtn(0), m_plusBtn(0),
      m_duration(30), m_parkMode(0) {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_duration = car.climParkDuration;
    if (m_duration < 10) m_duration = 10;
    else if (m_duration > 60) m_duration = 60;
    m_parkMode = car.climatronicMode;

    IgdtButton* backBtn = ControlCreator::CreateButton(kScrTimerRange, 0x40100cfa, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (backBtn) {
        connect(backBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBackButton()));
        AddChild(backBtn);
    }

    const uint32_t accent = TimerRangeAccent();
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateComposite(this, kScrTimerRange, 0x40100d00, 0, 0x3d, 800, 0xc, 1);
    m_barFill = ControlCreator::CreateComposite(this, kScrTimerRange, 0x40100d01, 0x6a, 0xc4, 0x133, 0x2a, 1);

    m_minusBtn = ControlCreator::CreateButton(kScrTimerRange, 0x40100d08, 0x18, 0xb8, 0x43, 0x43, 3);
    if (m_minusBtn) {
        m_minusBtn->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(m_minusBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnMinusClicked()));
        connect(m_minusBtn, SIGNAL(SigHold(Item*, int32_t, int32_t)), this, SLOT(OnMinusClicked()));
        AddChild(m_minusBtn);
    }
    m_thumbBtn = ControlCreator::CreateButton(kScrTimerRange, 0x40100d05, 0x173, 0xcf, 0x27, 0x34, 0);
    m_plusBtn = ControlCreator::CreateButton(kScrTimerRange, 0x40100d02, 0x2c5, 0xb8, 0x43, 0x43, 3);
    if (m_plusBtn) {
        m_plusBtn->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(m_plusBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnPlusClicked()));
        connect(m_plusBtn, SIGNAL(SigHold(Item*, int32_t, int32_t)), this, SLOT(OnPlusClicked()));
        AddChild(m_plusBtn);
    }
    if (m_thumbBtn) {
        m_slider = new Slider(m_thumbBtn, m_thumbBtn->GetTouchId(), 100, 0xcf, 0x234, 0);
        AddChild(m_slider);
        connect(m_slider, SIGNAL(SigValueChanged(int32_t, int32_t)), this, SLOT(OnTuneValueChanged(int32_t, int32_t)));
        connect(m_slider, SIGNAL(SigEndSliding(Item*, int32_t, int32_t)), this, SLOT(OnIndicatorMoveEnd(Item*, int32_t, int32_t)));
    }
}

// 0x002b836c VClimateTimerRangePage::~VClimateTimerRangePage
VClimateTimerRangePage::~VClimateTimerRangePage() {}

void VClimateTimerRangePage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(kScrTimerRange);
}

// 0x002b816c VClimateTimerRangePage::IsBlocked
bool VClimateTimerRangePage::IsBlocked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(9, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return true;
    }
    if (!diag->AdaptationBit(9, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return true;
    }
    return false;
}

void VClimateTimerRangePage::RefreshView() {
    char buf[32];
    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(m_duration));
    IgdtWchar wbuf[16];
    int n = 0;
    for (; buf[n] && n < 15; ++n) {
        wbuf[n] = static_cast<IgdtWchar>(static_cast<uint8_t>(buf[n]) + 0xf800u);
    }
    wbuf[n] = 0;
    hmi_wrapper_igdt_set_text_arg(0x2c7, 0xb361u, wbuf);

    const float frac = static_cast<float>(m_duration - 10) / 50.0f;
    const int thumbX = static_cast<int>(frac * 564.0f + 100.0f);
    if (m_thumbBtn) m_thumbBtn->SetX(thumbX);
    if (m_barFill) {
        const int barW = static_cast<int>(frac * 559.0f + 13.0f + 16.0f);
        m_barFill->SetSize(barW, m_barFill->GetHeight());
    }
    if (m_parkMode == 1) {
        hmi_wrapper_igdt_set_text_id(0x2c8, 0xb610u);
        hmi_wrapper_igdt_set_text_id(0x2c9, 0xb6a8u);
        hmi_wrapper_igdt_set_text_id(0x2ca, 0xb750u);
        hmi_wrapper_igdt_set_text_utf8(0x2cb, "");
    } else if (m_parkMode == 0) {
        hmi_wrapper_igdt_set_text_id(0x2c8, 0xb3b7u);
        hmi_wrapper_igdt_set_text_id(0x2c9, 0xb473u);
        hmi_wrapper_igdt_set_text_id(0x2ca, 0xb535u);
        if (VDisplayProxy::Instance()->GetLanguage() == 0) {
            hmi_wrapper_igdt_set_text_id(0x2cb, 0xb5edu);
        } else {
            hmi_wrapper_igdt_set_text_utf8(0x2cb, "");
        }
    }
}

// 0x002b79c0 VClimateTimerRangePage::Start
void VClimateTimerRangePage::Start() {
    log_simple("INFO", " ==== HMI ==== INFO: ********vClimate_timer_range Start\n");
    VBasePage::Start();
    hmi_wrapper_igdt_set_text_id(0x2c6, 0xb7b7u);
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_duration = car.climParkDuration;
    m_parkMode = car.climatronicMode;
    if (m_duration < 10) {
        m_duration = 10;
        VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(m_duration);
    } else if (m_duration > 60) {
        m_duration = 60;
        VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(m_duration);
    }
    if (m_duration % 10 != 0) {
        m_duration = static_cast<uint8_t>((m_duration / 10) * 10);
        if (m_duration < 10) m_duration = 10;
        VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(m_duration);
    }
    RefreshView();
}

// 0x002b849c VClimateTimerRangePage::OnMinusClicked
void VClimateTimerRangePage::OnMinusClicked() {
    if (IsBlocked()) return;
    uint8_t next = m_duration > 10 ? static_cast<uint8_t>(m_duration - 10) : 10;
    if (next < 10) next = 10;
    m_duration = next;
    VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(m_duration);
    RefreshView();
}

void VClimateTimerRangePage::OnPlusClicked() {
    if (IsBlocked()) return;
    uint8_t next = static_cast<uint8_t>(m_duration + 10);
    if (next > 60) next = 60;
    m_duration = next;
    VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(m_duration);
    RefreshView();
}

void VClimateTimerRangePage::OnTuneValueChanged(int32_t x, int32_t) {
    if (x < 100) x = 100;
    if (x > 664) x = 664;
    int step = static_cast<int>(((x - 100) * 5 + 282) / 564);
    if (step < 0) step = 0;
    if (step > 5) step = 5;
    m_duration = static_cast<uint8_t>(10 + step * 10);
    RefreshView();
}

void VClimateTimerRangePage::OnIndicatorMoveEnd(Item*, int32_t x, int32_t y) {
    if (IsBlocked()) return;
    OnTuneValueChanged(x, y);
    VBAPProxy::Instance()->OnSetBAPClimateTimerDuration(m_duration);
}

// 0x002b81ec VClimateTimerRangePage::IgdtTouchScreenHandler
bool VClimateTimerRangePage::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    if (touch_id == 0x40100d0b && ev && !IsBlocked() && m_slider && m_thumbBtn) {
        if (ev->type == 1) {
            m_slider->MoveTo(ev->x - (m_thumbBtn->GetWidth() >> 1), 0xcf);
        }
        m_slider->IgdtTouchScreenHandler(m_thumbBtn->GetTouchId(), ev);
        return true;
    }
    return VBasePage::IgdtTouchScreenHandler(touch_id, ev);
}

void VClimateTimerRangePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        if (msg.data[0] == 0x4e || msg.data[0] == 0x5b) {
            const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
            m_duration = car.climParkDuration;
            if (m_duration < 10) m_duration = 10;
            else if (m_duration > 60) m_duration = 60;
            m_parkMode = car.climatronicMode;
            RefreshView();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
