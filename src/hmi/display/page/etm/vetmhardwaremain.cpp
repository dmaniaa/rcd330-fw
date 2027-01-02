// Stock source: display/page/etm/vetmhardwaremain.cpp
#include "display/page/etm/vetmhardwaremain.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include <time.h>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmHardwareMain = 0x34;

} // namespace

// 0x0024663c VETMHardwareMainPage::VETMHardwareMainPage
VETMHardwareMainPage::VETMHardwareMainPage()
    : m_dirty(0),
      m_mem_str(),
      m_time_str(),
      m_auto_resets(0),
      m_manual_resets(0),
      m_ticks(50),
      m_list(0),
      m_title(0),
      m_btn_back(0) {
    SetScreenId(kScrEtmHardwareMain);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101f55, 3, tint);
    TintSoundItems(0x42101f4c, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmHardwareMain, 0x40100f16, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0, 0, 0, 0, 0x44100028u, 0, 0, 0, 0, 0, 0);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000550,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmHardwareMain, 0x40100f14, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmHardwareMain, 0x40100f15, 0x16, 0x3f, 0x2f6, 0x47, 3);

    static const uint32_t kBtnTags[5] = {
        0x40100ef6, 0x40100efc, 0x40100f02, 0x40100f08, 0x40100f0e,
    };
    static const int32_t kBtnY[5] = {0x3f, 0x83, 199, 0x10b, 0x14f};
    static const char* const kLabels[5] = {
        "Microphones",
        "Memory State:",
        "Gateway Time\\Date:",
        "Automatic Resets:",
        "Manual Resets:",
    };

    ItemContainer items;
    IgdtButton* buttons[5] = {};
    for (int i = 0; i < 5; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmHardwareMain, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            items.push_back(buttons[i]);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100ef5, 0x40100f14, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 5; ++i) {
        if (!buttons[i]) continue;
        buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = buttons[i]->GetTextItem(0)) {
            t->SetText(kLabels[i], 0);
            if (i == 0) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
    }
    if (buttons[0]) {
        connect(buttons[0], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnMicrophonesClicked()));
    }

    UpdateDisplayInfo();
}

// 0x002455e4 VETMHardwareMainPage::~VETMHardwareMainPage
VETMHardwareMainPage::~VETMHardwareMainPage() {}

// 0x002457a8 VETMHardwareMainPage::refresh_screen
void VETMHardwareMainPage::RefreshScreen() {
    if (!m_dirty || !m_list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(1))) {
        if (IgdtTextItem* t = b->GetTextItem(1)) t->SetText(m_mem_str, 0);
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(2))) {
        if (IgdtTextItem* t = b->GetTextItem(1)) t->SetText(m_time_str, 1);
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(3))) {
        if (IgdtTextItem* t = b->GetTextItem(1)) t->SetText(QString::number(m_auto_resets), 0);
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(4))) {
        if (IgdtTextItem* t = b->GetTextItem(1)) t->SetText(QString::number(m_manual_resets), 0);
    }
    m_dirty = 0;
}

// 0x00245c40 VETMHardwareMainPage::updateDisplayInfo
void VETMHardwareMainPage::UpdateDisplayInfo() {
    VPowerProxy* power = VPowerProxy::Instance();
    uint16_t used = 0;
    uint16_t total = 0;
    power->GetMemoryInfo(&used, &total);
    m_mem_str = QString::fromAscii("%1 MB/%2 MB").arg(used).arg(total);

    time_t now = time(0);
    struct tm* tm_now = localtime(&now);
    uint8_t f0 = 0;
    uint8_t f1 = 0;
    uint8_t f2 = 0;
    power->GetTimeDisplayFlags(&f0, &f1, &f2);
    if (tm_now) {
        char buf[32];
        EtmFormatHardwareTime(f0, f1, tm_now->tm_year + 1900, tm_now->tm_mon + 1, tm_now->tm_mday,
                              tm_now->tm_hour, tm_now->tm_min, tm_now->tm_sec, buf);
        m_time_str = QString::fromAscii(buf);
    }

    power->GetResetCounts(&m_auto_resets, &m_manual_resets);
    m_dirty = 1;
    RefreshScreen();
}

// 0x00245734 VETMHardwareMainPage::Start
void VETMHardwareMainPage::Start() {
    SetActive(true);
    if (m_list) m_list->TakeCursor();
    VPowerProxy::Instance()->onSendGetMemoryInfo();
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x00245768 (outside Ghidra export): VETMHardwareMainPage::Stop
void VETMHardwareMainPage::Stop() {
    VBasePage::Stop();
}

// Vtable slot 0x100 at 0x002465cc (outside Ghidra export): VETMHardwareMainPage::ReceiveMsg
void VETMHardwareMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgPower) return;
    if ((msg.grp == 0x0c && msg.sub == 8) ||
        (msg.grp == 0x74 && msg.sub == 1 && msg.len >= 1 && msg.data[0] == 0x89)) {
        UpdateDisplayInfo();
    }
}

// VETMHardwareMainPage::TimeOut (stock 0x002465fc, outside Ghidra export; 20 ms tick from VPageManager::UpdateHeadline)
void VETMHardwareMainPage::UpdateHeadlineDisplay() {
    VBasePage::UpdateHeadlineDisplay();
    if (!IsActive()) return;
    if (m_ticks > 0) {
        --m_ticks;
        return;
    }
    UpdateDisplayInfo();
    m_ticks = 50;
}

// 0x0024570c VETMHardwareMainPage::OnBtnBackClicked
void VETMHardwareMainPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmHardwareMain);
}

// 0x00245720 VETMHardwareMainPage::OnBtnMicrophonesClicked
void VETMHardwareMainPage::OnBtnMicrophonesClicked() {
    VDisplayProxy::Instance()->PushPage(0x35);
}

// 0x00245504 VETMHardwareMainPage::IgdtKeyHandler
unsigned VETMHardwareMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmHardwareMain, ev->code);
}
