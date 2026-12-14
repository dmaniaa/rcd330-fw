// Stock source: display/page/popup/vphoneactivecallhandoverpop.cpp
#include "display/page/popup/vphoneactivecallhandoverpop.h"

#include <stdio.h>

#include <QtCore/QString>

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x8f;
const uint8_t kSlot = 0x26;
const unsigned kLineTextIds[6] = {0x82e, 0x82f, 0x830, 0x831, 0x832, 0x833};

QString FormatTabularMinutes(uint32_t minutes) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(minutes));
    uint ucs4[32];
    int n = 0;
    for (; buf[n] != '\0' && n < 32; ++n) {
        if (buf[n] >= '0' && buf[n] <= '9') ucs4[n] = static_cast<uint>(0xf800 + buf[n]);
        else ucs4[n] = static_cast<unsigned char>(buf[n]);
    }
    return QString::fromUcs4(ucs4, n);
}

} // namespace

// 0x00189734 VPhoneActiveCallHandoverPop::IgdtKeyHandler
unsigned VPhoneActiveCallHandoverPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0018a4fc VPhoneActiveCallHandoverPop::VPhoneActiveCallHandoverPop
VPhoneActiveCallHandoverPop::VPhoneActiveCallHandoverPop()
    : m_ticks(0), m_timer_active(false), m_backgroundline(0), m_background(0), m_btn_ok(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010224a, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010224b, 0x4e, 0x3c, 0x283, 3, 0);
    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x4010224c, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btn_ok) {
        if (IgdtTextItem* t = m_btn_ok->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_ok, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        AddChild(m_lines[i]);
    }
}

// 0x0018a858 VPhoneActiveCallHandoverPop::~VPhoneActiveCallHandoverPop
VPhoneActiveCallHandoverPop::~VPhoneActiveCallHandoverPop() {}

// 0x0018a8dc VPhoneActiveCallHandoverPop::Start
void VPhoneActiveCallHandoverPop::Start() {
    InitDataToDynamicWare();
    VPowerProxy::Instance()->SendActiveCallHandoverAck();
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// 0x0018a90c VPhoneActiveCallHandoverPop::Stop
void VPhoneActiveCallHandoverPop::Stop() {
    VBasePage::Stop();
    VPowerProxy::Instance()->SetSavedHandoverTicks(m_ticks);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0018adf8 VPhoneActiveCallHandoverPop::TouchScreenHandler
void VPhoneActiveCallHandoverPop::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (x >= 0xe6 && x < 0xe6 + 0x155 && y >= 0x7c && y < 0x7c + 0x61) return;
    if (type == 5 && IsActive()) VDisplayProxy::Instance()->ForceClosePage(kSlot);
}

// 0x0018a93c VPhoneActiveCallHandoverPop::UpdateHeadlineDisplay
void VPhoneActiveCallHandoverPop::UpdateHeadlineDisplay() {
    if (!m_timer_active) {
        if (m_ticks != 0) return;
        m_ticks = VPowerProxy::Instance()->GetHandoverTime() >> 2;
        if (m_ticks == 0) return;
        m_timer_active = true;
    }
    if (--m_ticks == 0) {
        VDisplayProxy::Instance()->ClosePage(kSlot);
        m_timer_active = false;
        return;
    }
    if (m_ticks % 3000 != 0) return;
    const QString mins = FormatTabularMinutes(m_ticks / 3000);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1 || lang == 3) {
        if (m_lines[0]) m_lines[0]->SetTextArg(0x122ff, mins);
        if (m_lines[1]) m_lines[1]->SetText(0x123a4);
    } else if (lang == 2) {
        // STOCK-QUIRK: pt_BR updates line 1 even though %1 lives in line 2.
        if (m_lines[0]) m_lines[0]->SetTextArg(0x122ff, mins);
    } else {
        if (m_lines[1]) m_lines[1]->SetTextArg(0x123a4, mins);
    }
}

// 0x0018ad60 VPhoneActiveCallHandoverPop::OnReceiveMsg
void VPhoneActiveCallHandoverPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 0x09) {
        if (VBTProxy::Instance()->GetCallNum() == 0 && VPageManager::Instance()->FindPage(kScreen) != 0) {
            VDisplayProxy::Instance()->ClosePage(kSlot);
        }
    } else if (msg.type == kDisplayMsgPower && msg.grp == 0x6e && msg.sub == 0x01) {
        SetHandOverTime();
    }
}

// 0x0018ae3c VPhoneActiveCallHandoverPop::OnOKClicked
bool VPhoneActiveCallHandoverPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    m_timer_active = false;
    m_ticks = 0;
    return true;
}

// 0x001897e8 VPhoneActiveCallHandoverPop::SetHandOverTime
void VPhoneActiveCallHandoverPop::SetHandOverTime() {
    const uint32_t raw = VPowerProxy::Instance()->GetHandoverTime();
    uint32_t minutes = 1;
    if (raw == 0) {
        m_ticks = 359999;
        minutes = 120;
        m_timer_active = true;
    } else {
        m_ticks = raw >> 2;
        if (m_ticks != 0) {
            minutes = m_ticks / 3000 + 1;
            m_timer_active = true;
        }
    }
    const QString mins = FormatTabularMinutes(minutes);
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    if (m_btn_ok) m_btn_ok->SetY(0x61);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1 || lang == 3) {
        if (m_lines[0]) m_lines[0]->SetTextArg(0x122ff, mins);
        if (m_lines[1]) m_lines[1]->SetText(0x123a4);
        if (lang == 3 && m_lines[2]) m_lines[2]->SetText("", 0);
    } else {
        if (m_lines[0]) m_lines[0]->SetText(0x122ff);
        if (m_lines[1]) m_lines[1]->SetTextArg(0x123a4, mins);
        if (lang == 4 && m_lines[2]) m_lines[2]->SetText("", 0);
    }
}

// 0x0018a448 VPhoneActiveCallHandoverPop::InitDataToDynamicWare
void VPhoneActiveCallHandoverPop::InitDataToDynamicWare() {
    SetHandOverTime();
    if (m_btn_ok) {
        m_btn_ok->SetVisibility(true);
        m_btn_ok->SetText(0, 0x122f0);
    }
}
