#include "display/page/system_time_calendar/vsystem_dateadjust.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"
#include <stdio.h>
#include <QtCore/QDate>

using namespace STDPlusLogicalControlLibrary;

unsigned VSystem_DateAdjustPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xe7, ev->code) : 0;
}

void VSystem_DateAdjustPage::Start() {
    VBasePage::Start();
    UpdateData();
}

void VSystem_DateAdjustPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 13 && msg.grp == 0x70 && msg.sub == 1) UpdateData();
    else VBasePage::OnReceiveMsg(msg);
}

void VSystem_DateAdjustPage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(0xe7);
}

// 0x001f33c0 VSystem_DateAdjustPage::VSystem_DateAdjustPage
VSystem_DateAdjustPage::VSystem_DateAdjustPage() {
    IgdtButton* back = ControlCreator::CreateButton(this, 0xe7, 0x4010268f, 719, 1, 61, 61, 1);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackButton()));
    ControlCreator::CreateComposite(this, 0xe7, 0x40102695, 0, 61, 800, 12, 1);
    TintSoundItems(0x4210584a, 3, 0xffd88000);
    hmi_wrapper_igdt_set_text_id(0xa9a, 0x18c97);
    ControlCreator::CreateComposite(this, 0xe7, 0x40102696, 2, 63, 798, 415, 3);
    ControlCreator::CreateComposite(this, 0xe7, 0x401026af, 46, 146, 355, 282, 3);
    ControlCreator::CreateComposite(this, 0xe7, 0x401026b0, 420, 146, 334, 282, 3);
    ControlCreator::CreateComposite(this, 0xe7, 0x1007c9, 166, 146, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xe7, 0x1007d0, 166, 336, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xe7, 0x1007d4, 281, 146, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xe7, 0x1007d5, 281, 336, 2, 91, 2);
    ControlCreator::CreateComposite(this, 0xe7, 0x4010269d, 59, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xe7, 0x4010269f, 174, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xe7, 0x401026ad, 289, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xe7, 0x4010269e, 59, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xe7, 0x401026a0, 174, 236, 100, 101, 1);
    ControlCreator::CreateComposite(this, 0xe7, 0x401026ae, 289, 236, 100, 101, 1);
    const uint32_t tags[] = {0x40102697,0x401026a1,0x4010269a,0x401026a4,0x401026a7,0x401026aa};
    for (int i = 0; i < 6; ++i) {
        m_buttons[i] = ControlCreator::CreateButton(this, 0xe7, tags[i], 52 + 115*(i/2), i%2 ? 337 : 147, 114, 89, 0);
        connect(m_buttons[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnSetupItemClicked(Item*)));
    }
}

// 0x001f32a0 VSystem_DateAdjustPage::UpdateData
void VSystem_DateAdjustPage::UpdateData() {
    const Calendar c = VSystemTimeCalendarProxy::Instance()->GetCalendar();
    for (int i = 0; i < 6; ++i) {
        if (m_buttons[i]) m_buttons[i]->SetState(c.date_state == 2 ? 0 : 2);
    }
    // 0x001f2efc: Monday first, six weeks including adjacent months.
    const uint32_t months[] = {0x18a30,0x18b16,0x18b50,0x18b7e,0x18ba9,0x18bd2,
                               0x18bff,0x18c2c,0x18c59,0x18a64,0x18a9b,0x18ad8};
    IgdtWchar year[5] = {};
    for (int i = 3, n = c.year; i >= 0; --i, n /= 10) year[i] = '0' + n % 10;
    hmi_wrapper_igdt_set_text_arg(0xa9e, months[c.month-1], year);
    const int weekdays[] = {0xaa2,0xaa3,0xaa4,0xaa5,0xaa6,0xaa9,0xaa7};
    for (int i = 0; i < 7; ++i) hmi_wrapper_igdt_set_text_id(weekdays[i], 0x189c7 + 15*i);
    const QDate first(c.year, c.month, 1);
    const int offset = first.dayOfWeek() - 1;
    for (int i = 0; i < 42; ++i) {
        const QDate date = first.addDays(i - offset);
        const int id = i ? 0xaa9 + i : 0xaa8;
        const bool active = i == offset + c.day - 1;
        const uint32_t color = date.month() != c.month ? 0x66666666 : active ? 0xffffffff : 0xff1a1a1a;
        hmi_wrapper_igdt_set_fg_color(0x45100000 + id - 7, color);
        hmi_wrapper_igdt_set_text_qstring(id, QString::number(date.day()));
        if (active) hmi_wrapper_igdt_set_state(0x300150f, i + 7);
    }
    const int values[] = {c.day, c.month, c.year % 100};
    const uint32_t labels[] = {0x18989,0x1899c,0x189b3};
    const int order[][3] = {{0,1,2},{2,1,0},{1,0,2}};
    for (int i = 0; i < 3; ++i) {
        const int field = order[c.date_format][i];
        hmi_wrapper_igdt_set_text_id(0xa9b+i, labels[field]);
        char value[8];
        snprintf(value, sizeof(value), "%02d", values[field]);
        hmi_wrapper_igdt_set_text_utf8(0xa9f+i, value);
    }
}

void VSystem_DateAdjustPage::OnSetupItemClicked(Item* item) {
    VSystemTimeCalendarProxy* proxy = VSystemTimeCalendarProxy::Instance();
    Calendar c = proxy->GetCalendar();
    if (c.date_state != 2) return;
    for (int i = 0; i < 6; ++i) {
        if (item != m_buttons[i]) continue;
        c.StepDate(i/2, i%2 ? -1 : 1);
        proxy->SendDateValueToBap(c);
        UpdateData();
        return;
    }
}
