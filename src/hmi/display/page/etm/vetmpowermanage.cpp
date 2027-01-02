// Stock source: display/page/etm/vetmpowermanage.cpp
#include "display/page/etm/vetmpowermanage.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <string.h>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmPowerManage = 0x43;

} // namespace

// 0x002429fc VETMPowerManagerPage::VETMPowerManagerPage
VETMPowerManagerPage::VETMPowerManagerPage()
    : m_dirty(0),
      m_hour_str(),
      m_standby_str(),
      m_tel_str(),
      m_wakeup_str(),
      m_off_str(),
      m_list(0) {
    SetScreenId(kScrEtmPowerManage);
    memset(m_val, 0, sizeof(m_val));
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x4210237e, 3, tint);
    TintSoundItems(0x42102375, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmPowerManage, 0x40101130, 0, 0x3d, 800, 0x0c, 1);

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005f5,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmPowerManage, 0x4010112f, 0x16, 0x3f, 0x2f6, 0x47, 3);

    static const uint32_t kBtnTags[6] = {
        0x4010110b, 0x40101111, 0x40101117, 0x4010111d, 0x40101123, 0x40101129,
    };
    static const int32_t kBtnY[6] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193};
    static const char* const kLabels[6] = {
        "Hour Mode Timer(1/30min)",
        "Standby-Timer(1/3600sec)",
        "OFF-Timer(1/120sec)",
        "WakeUp-Timer(1/120sec)",
        "T tel-Timer(1/120min)",
        "Restore Power management settings",
    };

    ItemContainer items;
    IgdtButton* btns[6] = {};
    for (int i = 0; i < 6; ++i) {
        btns[i] = ControlCreator::CreateButton(kScrEtmPowerManage, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
        if (btns[i]) {
            btns[i]->SetCursor(cursor);
            items.push_back(btns[i]);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x4010110a, 0x40100d66, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 6; ++i) {
        if (!btns[i]) continue;
        btns[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btns[i]->GetTextItem(0)) {
            t->SetText(kLabels[i], 0);
            if (i != 2) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        if (i < 5) m_val[i] = btns[i]->GetTextItem(1);
    }

    if (btns[0]) connect(btns[0], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnHourClicked()));
    if (btns[1]) connect(btns[1], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnStandbyClicked()));
    if (btns[3]) connect(btns[3], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnWakeupClicked()));
    if (btns[4]) connect(btns[4], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnTelClicked()));
    if (btns[5]) connect(btns[5], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnRestorClicked()));
}

VETMPowerManagerPage::~VETMPowerManagerPage() {}

// 0x00242128 VETMPowerManagerPage::refresh_screen
void VETMPowerManagerPage::RefreshScreen() {
    if (!m_dirty) return;
    if (m_val[0]) m_val[0]->SetText(m_hour_str, 0);
    if (m_val[1]) m_val[1]->SetText(m_standby_str, 0);
    if (m_val[2]) m_val[2]->SetText(m_off_str, 0);
    if (m_val[3]) m_val[3]->SetText(m_wakeup_str, 0);
    if (m_val[4]) m_val[4]->SetText(m_tel_str, 0);
    m_dirty = 0;
}

// 0x002421e8 VETMPowerManagerPage::updateDisplayInfo
void VETMPowerManagerPage::UpdateDisplayInfo() {
    VPowerProxy* power = VPowerProxy::Instance();
    m_hour_str = QString::number(power->GetHourModeTimerValue()) + QString::fromAscii(" min");
    m_standby_str = QString::number(power->GetStandbyTimerValue()) + QString::fromAscii(" sec");
    m_tel_str = QString::number(power->GetPhoneTimerValue()) + QString::fromAscii(" min");
    m_wakeup_str = QString::number(power->GetPowerSaveTimerValue()) + QString::fromAscii(" sec");
    m_off_str = QString::number(30) + QString::fromAscii(" sec");
    m_dirty = 1;
    RefreshScreen();
}

// 0x002428c4 VETMPowerManagerPage::Start
void VETMPowerManagerPage::Start() {
    SetActive(true);
    VPowerProxy* power = VPowerProxy::Instance();
    power->onSendGetStandbyTimerValue();
    power->onSendGetHourModeTimerValue();
    power->onSendGetPhoneTimerValue();
    power->onSendGetPowerSaveTimerValue();
    UpdateDisplayInfo();
    if (m_list) {
        m_list->TakeCursor();
        m_list->RemoveItem(2, false);
        m_list->UpdateList();
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x0024210c (outside Ghidra export): VETMPowerManagerPage::Stop
void VETMPowerManagerPage::Stop() {
    VBasePage::Stop();
}

// 0x00242860 VETMPowerManagerPage::ReceiveMsg
void VETMPowerManagerPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x74 && msg.sub == 1 && msg.len >= 1) {
        const uint8_t item = msg.data[0];
        if (item == 0x86 || item == 0x8e || item == 0x8f || item == 0x87) {
            UpdateDisplayInfo();
        }
    }
}

// 0x00242938 VETMPowerManagerPage::OnBtnBackClicked
void VETMPowerManagerPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmPowerManage);
}

// 0x0024294c VETMPowerManagerPage::OnBtnHourClicked
void VETMPowerManagerPage::OnBtnHourClicked() {
    VETMData::Instance()->SetEtmPowerSpellerType(2);
    VDisplayProxy::Instance()->PushPage(0x44);
}

// 0x0024298c VETMPowerManagerPage::OnBtnStandbyClicked
void VETMPowerManagerPage::OnBtnStandbyClicked() {
    VETMData::Instance()->SetEtmPowerSpellerType(1);
    VDisplayProxy::Instance()->PushPage(0x44);
}

// 0x002429ac VETMPowerManagerPage::OnBtnWakeupClicked
void VETMPowerManagerPage::OnBtnWakeupClicked() {
    VETMData::Instance()->SetEtmPowerSpellerType(4);
    VDisplayProxy::Instance()->PushPage(0x44);
}

// 0x0024296c VETMPowerManagerPage::OnBtnTelClicked
void VETMPowerManagerPage::OnBtnTelClicked() {
    VETMData::Instance()->SetEtmPowerSpellerType(3);
    VDisplayProxy::Instance()->PushPage(0x44);
}

// 0x002429cc VETMPowerManagerPage::OnBtnRestorClicked
void VETMPowerManagerPage::OnBtnRestorClicked() {
    VPowerProxy* power = VPowerProxy::Instance();
    power->onSendSetPowerDefaultValue();
    power->onSendGetStandbyTimerValue();
    power->onSendGetHourModeTimerValue();
    power->onSendGetPhoneTimerValue();
    power->onSendGetPowerSaveTimerValue();
}

// 0x00241e5c VETMPowerManagerPage::IgdtKeyHandler
unsigned VETMPowerManagerPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmPowerManage, ev->code);
}
