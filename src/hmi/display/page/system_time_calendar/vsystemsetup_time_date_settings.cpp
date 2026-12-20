#include "display/page/system_time_calendar/vsystemsetup_time_date_settings.h"
#include "display/page/system_setup/setup_dropdown.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include <QtCore/QDate>
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"
#include <stdio.h>

using namespace STDPlusLogicalControlLibrary;

unsigned VSystem_Time_Date_SettingsPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xf2, ev->code) : 0;
}

void VSystem_Time_Date_SettingsPage::Start() {
    VBasePage::Start();
    VSystemTimeCalendarProxy* proxy = VSystemTimeCalendarProxy::Instance();
    const Calendar c = proxy->GetCalendar();
    if (c.format_state == 2) proxy->SendTimeDateFormatToBap(c);
    UpdateData();
}

void VSystem_Time_Date_SettingsPage::Resume() {
    VBasePage::Resume();
    UpdateData();
}

void VSystem_Time_Date_SettingsPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 13 && msg.grp == 0x70 && msg.sub == 1) UpdateData();
    else VBasePage::OnReceiveMsg(msg);
}

void VSystem_Time_Date_SettingsPage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(0xf2);
}

// 0x001f8e7c VSystem_Time_Date_SettingsPage::VSystem_Time_Date_SettingsPage
VSystem_Time_Date_SettingsPage::VSystem_Time_Date_SettingsPage() {
    ControlCreator::CreateComposite(this, 0xf2, 0x40102954, 0, 61, 800, 12, 1);
    TintSoundItems(0x42105dee, 12, 0xffd88000);
    IgdtButton* back = new IgdtButton(719,1,61,61,0,0,0x10001d,0x1000e2f,0,static_cast<IgdtTextItem*>(0),0,0);
    AddChild(back);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackButton()));
    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xf2, 0x40102953, 22,63,758,71,3);
    const uint32_t tags[] = {0x40102935,0x4010293b,0x40102941,0x40102946,0x4010294c};
    const uint32_t labels[] = {0x196da,0x196fb,0x19687,0x19615,0x19638};
    ItemContainer rows;
    for (int i = 0; i < 5; ++i) {
        m_dropdown[i] = 0;
        m_buttons[i] = i == 2 ? ControlCreator::CreateSelectButton(0xf2,tags[i],22,63+i*68,758,71,1)
                              : ControlCreator::CreateButton(0xf2,tags[i],22,63+i*68,758,71,1);
        if (!m_buttons[i]) continue;
        m_buttons[i]->SetCursor(cursor);
        m_buttons[i]->SetText(0, labels[i]);
        m_buttons[i]->SetTextColor(0xff1a1a1a,0x66666666);
        connect(m_buttons[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnSetupItemClicked(Item*)));
        rows.push_back(m_buttons[i]);
    }
    m_list = new StaticList(22,63,758,411,rows,0,0x40102934,0x40102952,68,-3);
    AddChild(m_list);
    ControlCreator::CreateComposite(this, 0xf2, 0x40102952, 0, 63, 800, 411, 3);
    if (VAppConnectProxy::Instance()->GetRegionMode() != 2 || !VDiagProxy::Instance()->GetSummerTimeCoding())
        m_list->RemoveItem(2,true);
    const uint32_t timeTags[] = {0x4010295e,0x40102962};
    const uint32_t timeText[] = {0x195b3,0x195e4};
    const uint32_t dateTags[] = {0x40102971,0x40102975,0x4010297a};
    const uint32_t dateText[] = {0x18279,0x182c3,0x18309};
    m_dropdown[1] = SetupDropdown(this,0x4010295c,0x40102967,0x1000e30,timeTags,timeText,2,m_choice[1],1,labels[1]);
    m_dropdown[4] = SetupDropdown(this,0x4010296f,0x4010297f,0x1000e38,dateTags,dateText,3,m_choice[4],m_list->GetDisplayedItemCount()-1,labels[4]);
    AddChild(m_dropdown[1]);
    AddChild(m_dropdown[4]);
    TintSoundItems(0x42105e21,9,0xffd88000);
    TintSoundItems(0x42105e59,9,0xffd88000);
    hmi_wrapper_igdt_set_text_id(0xb9f,0x19738);
}

// 0x001f4f08 VSystem_Time_Date_SettingsPage::UpdateData
void VSystem_Time_Date_SettingsPage::UpdateData() {
    const Calendar c = VSystemTimeCalendarProxy::Instance()->GetCalendar();
    if (!c.time_state && !c.date_state && !c.format_state) {
        OnBackButton();
        return;
    }
    const uint8_t states[] = {c.time_state, c.format_state, c.time_state, c.date_state, c.format_state};
    for (int i = 0; i < 5; ++i) {
        if (i == 2 && (VAppConnectProxy::Instance()->GetRegionMode() != 2 ||
                       !VDiagProxy::Instance()->GetSummerTimeCoding())) continue;
        if (states[i]) m_list->RestoreItem(i, false);
        else m_list->RemoveItem(i, false);
    }
    m_list->UpdateList();
    char time[16];
    snprintf(time,sizeof(time),"%d:%02d%s",c.DisplayHour(),c.minute,c.twelve_hour ? (c.hour<12 ? " am" : " pm") : "");
    const char* formats[] = {"dd-MM-yyyy","yyyy-MM-dd","MM-dd-yyyy"};
    const uint32_t ids[] = {0x18279,0x182c3,0x18309};
    if (m_buttons[0]) m_buttons[0]->SetText(1,time);
    if (m_buttons[1]) m_buttons[1]->SetText(1,c.twelve_hour ? 0x195b3 : 0x195e4);
    if (m_buttons[2]) static_cast<VSelectButtonCtrl*>(m_buttons[2])->SetSelectIndex(c.summer);
    if (m_buttons[3]) {
        m_buttons[3]->SetText(1,QDate(c.year,c.month,c.day).toString(formats[c.date_format]).toUtf8().constData());
    }
    if (m_buttons[4]) m_buttons[4]->SetText(1,ids[c.date_format]);
    m_dropdown[1]->SetActive(!c.twelve_hour);
    m_dropdown[4]->SetActive(c.date_format);
}

// 0x001f76dc VSystem_Time_Date_SettingsPage::OnSetupItemClicked
void VSystem_Time_Date_SettingsPage::OnSetupItemClicked(Item* item) {
    VSystemTimeCalendarProxy* proxy = VSystemTimeCalendarProxy::Instance();
    Calendar c = proxy->GetCalendar();
    if (((item == m_buttons[0] || item == m_buttons[2]) && c.time_state == 1) ||
        (item == m_buttons[3] && c.date_state == 1)) {
        VDisplayProxy::Instance()->PushPage(0x0c);
        return;
    }
    if (item == m_buttons[0] || item == m_buttons[3]) {
        VDisplayProxy::Instance()->PushPage(item == m_buttons[0] ? 0xf3 : 0xe7);
        return;
    }
    if (item == m_buttons[2]) {
        const int offset = c.summer ? -1 : 1;
        if (c.hour+offset < 0 || c.hour+offset >= 24) {
            const QDate next = QDate(c.year,c.month,c.day).addDays(offset);
            if (!Calendar::ValidDate(next.year(),next.month(),next.day())) return;
            c.year = next.year(); c.month = next.month(); c.day = next.day();
            proxy->SendDateValueToBap(c);
        }
        c.StepTime(0,offset);
        proxy->SendTimeValueToBap(c);
        proxy->SetSummerTime(!c.summer);
        UpdateData();
        return;
    }
    for (int i = 1; i <= 4; i += 3) {
        if (item == m_buttons[i]) {
            if (c.format_state == 1) {
                VDisplayProxy::Instance()->PushPage(0x0c);
                return;
            }
            m_dropdown[i]->ShowDropDown(!m_dropdown[i]->IsVisible(), m_list->GetDisplayedIndex(m_buttons[i]), true);
            return;
        }
        for (int j = 0; j < (i == 1 ? 2 : 3); ++j) {
            if (item != m_choice[i][j]) continue;
            if (i == 1) c.twelve_hour = j == 0;
            else c.date_format = j;
            proxy->SendTimeDateFormatToBap(c);
            m_dropdown[i]->ShowDropDown(false,j,true);
            UpdateData();
            m_list->TakeCursor();
            return;
        }
    }
}
