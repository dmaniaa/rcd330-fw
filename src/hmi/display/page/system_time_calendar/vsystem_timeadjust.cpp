#include "display/page/system_time_calendar/vsystem_timeadjust.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"
#include <stdio.h>

using namespace STDPlusLogicalControlLibrary;

unsigned VSystem_TimeAdjustPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xf3, ev->code) : 0;
}

void VSystem_TimeAdjustPage::Start() {
    VBasePage::Start();
    UpdateData();
}

void VSystem_TimeAdjustPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 13 && msg.grp == 0x70 && msg.sub == 1) {
        if (msg.len >= 6 && msg.data[0] == 14 && msg.data[3] < 60) m_second = msg.data[3];
        UpdateData();
    } else VBasePage::OnReceiveMsg(msg);
}

void VSystem_TimeAdjustPage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(0xf3);
}

// 0x001efd78 VSystem_TimeAdjustPage::VSystem_TimeAdjustPage
VSystem_TimeAdjustPage::VSystem_TimeAdjustPage() : m_second(0) {
    ControlCreator::CreateComposite(this, 0xf3, 0x40102986, 0, 61, 800, 12, 1);
    TintSoundItems(0x42104c2b, 3, 0xffd88000);
    IgdtButton* back = ControlCreator::CreateButton(this, 0xf3, 0x40102981, 719, 1, 61, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackButton()));
    hmi_wrapper_igdt_set_text_id(0xba7, 0x197b2);
    ControlCreator::CreateComposite(this, 0xf3, 0x40102987, 2, 63, 798, 415, 3);
    ControlCreator::CreateComposite(this, 0xf3, 0x40102998, 82, 146, 242, 282, 3);
    ControlCreator::CreateComposite(this, 0xf3, 0x40102999, 379, 146, 341, 282, 3);
    ControlCreator::CreateComposite(this, 0xf3, 0x4010298e, 95, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x40102990, 210, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x4010298f, 95, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x40102991, 210, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x10080d, 166, 146, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xf3, 0x100814, 281, 146, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029b3, 46, 146, 355, 282, 3);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029b4, 415, 146, 341, 282, 3);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029a1, 59, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029a3, 174, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029b1, 289, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029a2, 59, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029a4, 174, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x401029b2, 289, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xf3, 0x1007c9, 166, 336, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xf3, 0x1007d0, 281, 336, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xf3, 0x1007d4, 202, 146, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xf3, 0x1007d5, 202, 336, 2, 91, 2);
    const uint32_t tags[] = {0x40102988,0x40102992,0x4010298b,0x40102995,0x4010299b,
                             0x401029a5,0x4010299e,0x401029a8,0x401029ab,0x401029ae};
    for (int i = 0; i < 10; ++i) {
        const int x = i < 4 ? 88 + 115*(i/2) : 52 + 115*((i-4)/2);
        m_buttons[i] = ControlCreator::CreateButton(this, 0xf3, tags[i], x, i%2 ? 337 : 147, 114, 89, 0);
        connect(m_buttons[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnSetupItemClicked(Item*)));
    }
}

// 0x001f1580 VSystem_TimeAdjustPage::UpdateData
void VSystem_TimeAdjustPage::UpdateData() {
    const Calendar c = VSystemTimeCalendarProxy::Instance()->GetCalendar();
    for (int i = 0; i < 10; ++i) {
        if (m_buttons[i]) m_buttons[i]->SetState(c.time_state == 2 ? 0 : 2);
    }
    hmi_wrapper_igdt_set_branch(0x1000e44, c.twelve_hour);
    const int first = c.twelve_hour ? 0xbac : 0xba8;
    hmi_wrapper_igdt_set_text_id(first, 0x19592);
    hmi_wrapper_igdt_set_text_id(first+1, 0x195a4);
    char value[8];
    snprintf(value, sizeof(value), "%02d", c.DisplayHour());
    hmi_wrapper_igdt_set_text_utf8(c.twelve_hour ? 0xbaf : 0xbaa, value);
    snprintf(value, sizeof(value), "%02d", c.minute);
    hmi_wrapper_igdt_set_text_utf8(c.twelve_hour ? 0xbb0 : 0xbab, value);
    if (c.twelve_hour) {
        hmi_wrapper_igdt_set_text_id(0xbae, 0x204);
        const IgdtWchar period[] = {static_cast<IgdtWchar>(c.hour < 12 ? 0xf84d : 0xf84e), 0};
        hmi_wrapper_igdt_set_text_wstr(0xbb1, period);
    }
    // VClockCtrl::SetTime at 0x002e3e38 advances the hour hand every 12 minutes.
    const uint32_t hands = c.twelve_hour ? 0x300167d : 0x300167a;
    hmi_wrapper_igdt_set_state(hands, (c.hour % 12) * 5 + c.minute / 12);
    hmi_wrapper_igdt_set_state(hands + 1, c.minute);
    hmi_wrapper_igdt_set_state(hands + 2, m_second);
}

void VSystem_TimeAdjustPage::OnSetupItemClicked(Item* item) {
    VSystemTimeCalendarProxy* proxy = VSystemTimeCalendarProxy::Instance();
    Calendar c = proxy->GetCalendar();
    if (c.time_state != 2) return;
    for (int i = c.twelve_hour ? 4 : 0; i < (c.twelve_hour ? 10 : 4); ++i) {
        if (item != m_buttons[i]) continue;
        c.StepTime((i - (c.twelve_hour ? 4 : 0))/2, i%2 ? -1 : 1);
        proxy->SendTimeValueToBap(c);
        UpdateData();
        return;
    }
}
