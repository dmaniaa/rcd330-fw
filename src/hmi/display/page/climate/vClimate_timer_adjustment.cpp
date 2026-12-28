// Stock source: display/page/climate/vClimate_timer_adjustment.cpp
#include "display/page/climate/vClimate_timer_adjustment.h"

#include <stdio.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrTimerAdjust = 0x22;
uint8_t g_selectedTimer = 1; // Stock DAT_00a0f54c

const uint32_t kAccentTags[3] = {0x42101ac7, 0x42101ac8, 0x42101ac9};

uint32_t TimerAdjustAccent() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

uint32_t WeekdayAdjustStrId(uint8_t wd) {
    static const uint32_t kIds[9] = {
        0xbc80u, 0xbc8eu, 0xbcc1u, 0xbcf6u, 0xbd2eu, 0xbd64u, 0xbd99u, 0xbdc9u, 0xbc80u,
    };
    return wd <= 8 ? kIds[wd] : kIds[1];
}

} // namespace

void VClimateTimerAdjustmentPage::SetSelectedTimer(uint8_t timer1to3) {
    g_selectedTimer = (timer1to3 >= 1 && timer1to3 <= 3) ? timer1to3 : 1;
}

uint8_t VClimateTimerAdjustmentPage::GetSelectedTimer() {
    return g_selectedTimer;
}

// 0x002a3fd8 VClimateTimerAdjustmentPage::VClimateTimerAdjustmentPage
VClimateTimerAdjustmentPage::VClimateTimerAdjustmentPage()
    : m_is24h(true), m_isPm(false), m_holdActive(false),
      m_weekday(1), m_hour(8), m_minute(0) {
    m_is24h = !VSystemTimeCalendarProxy::Instance()->GetCalendar().twelve_hour;

    const uint32_t accent = TimerAdjustAccent();
    for (unsigned i = 0; i < 3; ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100c98, 0, 0x3d, 800, 0xc, 1);

    const uint32_t activeTag = (VDisplayProxy::Instance()->GetLanguage() == 0) ? 0x40100c9fu : 0x40100c99u;
    IgdtButton* activeBtn = ControlCreator::CreateButton(kScrTimerAdjust, activeTag, 0x1d5, 1, 0xfa, 0x3d, 1);
    if (activeBtn) {
        activeBtn->SetText(0, 0xc0a4u);
        if (IgdtTextItem* t = activeBtn->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(activeBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnActiveButton()));
        AddChild(activeBtn);
    }

    IgdtButton* backBtn = ControlCreator::CreateButton(kScrTimerAdjust, 0x40100c93, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (backBtn) {
        connect(backBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBackButton()));
        AddChild(backBtn);
    }

    if (m_is24h) {
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cad, 0x5b, 0x8d, 0x16a, 0x104, 3);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cbe, 0x1d3, 0x8d, 0xf2, 0x104, 3);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cab, 0x68, 0xdc, 0x14f, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cb4, 0x1e0, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cb6, 0x253, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cac, 0x68, 0xdc, 0x14f, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cb5, 0x1e0, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cb7, 0x253, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x10034c, 0x249, 0x8d, 3, 0x50, 2);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x100353, 0x249, 0x140, 3, 0x50, 2);

        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100ca5, 0x61, 0x8e, 0x15d, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100ca8, 0x61, 0x141, 0x15d, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cae, 0x1d9, 0x8e, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cb8, 0x1d9, 0x141, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cb1, 0x24c, 0x8e, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cbb, 0x24c, 0x141, 0x72, 0x4e, 0));

        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002db));
        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002dc));
        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002dd));
    } else {
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cd9, 0x22, 0x8d, 0x16a, 0x104, 3);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cd8, 0x19a, 0x8d, 0x165, 0x104, 3);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100ce0, 0x2f, 0xdc, 0x14f, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cc6, 0x1a7, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cc8, 0x21a, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cd6, 0x28d, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100ce1, 0x2f, 0xdc, 0x14f, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cc7, 0x1a7, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cc9, 0x21a, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x40100cd7, 0x28d, 0xdc, 100, 0x65, 1);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x10035b, 0x210, 0x8d, 3, 0x50, 2);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x100362, 0x210, 0x140, 3, 0x50, 2);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x100366, 0x283, 0x8d, 3, 0x50, 2);
        ControlCreator::CreateCompositeBackground(this, kScrTimerAdjust, 0x100367, 0x283, 0x140, 3, 0x50, 2);

        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cda, 0x28, 0x8e, 0x15d, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cdd, 0x28, 0x141, 0x15d, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cc0, 0x1a0, 0x8e, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cca, 0x1a0, 0x141, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cc3, 0x213, 0x8e, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100ccd, 0x213, 0x141, 0x72, 0x4e, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cd0, 0x286, 0x8e, 0x72, 0x59, 0));
        m_btns.push_back(ControlCreator::CreateButton(kScrTimerAdjust, 0x40100cd3, 0x286, 0x141, 0x72, 0x59, 0));

        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002e2));
        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002df));
        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002e0));
        m_texts.push_back(ControlCreator::CreateText(this, kScrTimerAdjust, 0x451002e1));
    }

    for (size_t i = 0; i < m_btns.size(); ++i) {
        if (!m_btns[i]) continue;
        m_btns[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(m_btns[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)),
                this, SLOT(OnTimeBtnClicked(Item*, int32_t, int32_t, int32_t)));
        connect(m_btns[i], SIGNAL(SigHold(Item*, int32_t, int32_t)),
                this, SLOT(OnTimeSetButton(Item*, int32_t, int32_t)));
        AddChild(m_btns[i]);
    }
}

VClimateTimerAdjustmentPage::~VClimateTimerAdjustmentPage() {}

// 0x002a3de0 VClimateTimerAdjustmentPage::IsBlocked
bool VClimateTimerAdjustmentPage::IsBlocked() {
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

// 0x002a3cdc VClimateTimerAdjustmentPage::LoadFromProxy
void VClimateTimerAdjustmentPage::LoadFromProxy() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const int idx = (g_selectedTimer >= 1 && g_selectedTimer <= 3) ? (g_selectedTimer - 1) : 0;
    m_weekday = car.climTimers[idx].weekday;
    if (m_weekday < 1 || m_weekday > 8) m_weekday = 1;
    m_hour = car.climTimers[idx].hour % 24;
    m_minute = car.climTimers[idx].minute % 60;
    m_isPm = m_hour >= 12;
}

// 0x002a69a0 VClimateTimerAdjustmentPage::RefreshView
void VClimateTimerAdjustmentPage::RefreshView() {
    const uint32_t titleId = (g_selectedTimer == 2) ? 0xc21au : (g_selectedTimer == 3 ? 0xc267u : 0xc1ceu);
    hmi_wrapper_igdt_set_text_id(0x2a8, titleId);
    hmi_wrapper_igdt_set_branch(0x100046d, VDisplayProxy::Instance()->GetLanguage() == 0 ? 1 : 0);

    if (m_is24h) {
        hmi_wrapper_igdt_set_text_id(0x2ab, 0xc15eu);
        hmi_wrapper_igdt_set_text_id(0x2ac, 0xc124u);
        hmi_wrapper_igdt_set_text_id(0x2ad, 0xc13bu);
        hmi_wrapper_igdt_set_branch(0x1000472, 0);
    } else {
        hmi_wrapper_igdt_set_text_id(0x2b1, 0xc15eu);
        hmi_wrapper_igdt_set_text_id(0x2b2, 0xc124u);
        hmi_wrapper_igdt_set_text_id(0x2b3, 0xc13bu);
        hmi_wrapper_igdt_set_text_id(0x2b4, 0xcdu);
        hmi_wrapper_igdt_set_branch(0x1000472, 1);
    }

    if (m_texts.size() >= 3) {
        if (m_texts[0]) m_texts[0]->SetText(WeekdayAdjustStrId(m_weekday));
        char hBuf[8];
        if (m_is24h) {
            snprintf(hBuf, sizeof(hBuf), "%02u", static_cast<unsigned>(m_hour));
        } else {
            const unsigned h12 = (m_hour % 12 == 0) ? 12u : static_cast<unsigned>(m_hour % 12);
            snprintf(hBuf, sizeof(hBuf), "%02u", h12);
        }
        if (m_texts[1]) m_texts[1]->SetText(hBuf);
        char mBuf[8];
        snprintf(mBuf, sizeof(mBuf), "%02u", static_cast<unsigned>(m_minute));
        if (m_texts[2]) m_texts[2]->SetText(mBuf);
        if (!m_is24h && m_texts.size() >= 4 && m_texts[3]) {
            m_texts[3]->SetText(m_hour < 12 ? 199u : 0xcau);
        }
    }
}

void VClimateTimerAdjustmentPage::Start() {
    LoadFromProxy();
    RefreshView();
    VBasePage::Start();
}

// 0x002a3e58 VClimateTimerAdjustmentPage::OnActiveButton
void VClimateTimerAdjustmentPage::OnActiveButton() {
    if (IsBlocked()) return;
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterTimerSelect(g_selectedTimer);
    VDisplayProxy::Instance()->ForceShowScreen(0x21);
}

void VClimateTimerAdjustmentPage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(kScrTimerAdjust);
}

// 0x002a75dc VClimateTimerAdjustmentPage::StepField
void VClimateTimerAdjustmentPage::StepField(int btnIdx) {
    const int field = btnIdx / 2;
    const bool down = (btnIdx % 2) != 0;
    if (field == 0) {
        if (!down) m_weekday = (m_weekday >= 8) ? 1 : static_cast<uint8_t>(m_weekday + 1);
        else m_weekday = (m_weekday <= 1) ? 8 : static_cast<uint8_t>(m_weekday - 1);
    } else if (field == 1) {
        if (m_is24h) {
            if (!down) m_hour = static_cast<uint8_t>((m_hour + 1) % 24);
            else m_hour = static_cast<uint8_t>((m_hour + 23) % 24);
        } else {
            const int base = m_isPm ? 12 : 0;
            const int sub = (static_cast<int>(m_hour) - base + (down ? 11 : 1)) % 12;
            m_hour = static_cast<uint8_t>(base + sub);
        }
    } else if (field == 2) {
        if (!down) m_minute = static_cast<uint8_t>((m_minute + 1) % 60);
        else m_minute = static_cast<uint8_t>((m_minute + 59) % 60);
    } else if (field == 3 && !m_is24h) {
        if (!m_isPm) {
            m_hour = static_cast<uint8_t>((m_hour + 12) % 24);
            m_isPm = true;
        } else {
            m_hour = static_cast<uint8_t>((m_hour + 12) % 24);
            m_isPm = false;
        }
    }
    VBAPProxy::Instance()->OnSetBAPClimateTimerAdjust(g_selectedTimer, m_minute, m_hour, m_weekday);
    RefreshView();
}

// 0x002a7850 VClimateTimerAdjustmentPage::OnTimeBtnClicked
void VClimateTimerAdjustmentPage::OnTimeBtnClicked(Item* item, int32_t, int32_t, int32_t flag) {
    if (IsBlocked() || flag != 0) return;
    if (m_holdActive) {
        m_holdActive = false;
        return;
    }
    for (size_t i = 0; i < m_btns.size(); ++i) {
        if (static_cast<Item*>(m_btns[i]) == item) {
            StepField(i);
            return;
        }
    }
}

void VClimateTimerAdjustmentPage::OnTimeSetButton(Item* item, int32_t, int32_t) {
    if (IsBlocked()) return;
    m_holdActive = true;
    for (size_t i = 0; i < m_btns.size(); ++i) {
        if (static_cast<Item*>(m_btns[i]) == item) {
            StepField(i);
            return;
        }
    }
}

void VClimateTimerAdjustmentPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x33 || sel == 0x34 || sel == 0x35) {
            LoadFromProxy();
            RefreshView();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// Stock 0x002a3b58 hmi_climate_timer_adjustment_event_handler
unsigned VClimateTimerAdjustmentPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    if (key == 7 || key == 8 || key == 6) {
        return hmi_wrapper_igdt_release_key(key) ? 1u : 0u;
    }
    return 0;
}
