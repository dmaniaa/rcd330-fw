// Stock source: display/page/service/vservice_swdl_main.cpp
#include "display/page/service/vservice_swdl_main.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include <string.h>

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/service/vserviceproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/service/vservice_data.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrSwdlMain = 0xe4;

QString ReadBoundedInfo(uint8_t slot) {
    uint8_t buf[63];
    memset(buf, 0, sizeof(buf));
    const uint8_t n = VServiceData::Instance()->GetSwdlInfo(slot, buf);
    const uint8_t safe_n = n > 62 ? 62 : n;
    buf[safe_n] = '\0';
    return QString::fromUtf8(reinterpret_cast<const char*>(buf), safe_n);
}

} // namespace

// 0x001ed4a4 VService_SWDLMainPage::VService_SWDLMainPage
VService_SWDLMainPage::VService_SWDLMainPage()
    : m_release_number(0),
      m_update_clicked(false),
      m_headline_divider(0),
      m_content_bg(0),
      m_btn_back(0),
      m_btn_update(0),
      m_text_headline(0) {
    SetScreenId(kScrSwdlMain);
    for (int i = 0; i < 6; ++i) m_text_content[i] = 0;

    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42105782, 3, tint);
    m_release_number = VServiceData::Instance()->GetReleaseNumber();

    m_headline_divider =
        ControlCreator::CreateComposite(this, kScrSwdlMain, 0x40102630, 0, 0x3d, 800, 0x0c, 1);
    if (m_headline_divider) m_headline_divider->SetSize(800, 0x0c);

    m_text_headline = new IgdtTextItem(0xa7e);
    m_text_headline->SetText("", 0);
    AddChild(m_text_headline);

    m_btn_back = ControlCreator::CreateButton(this, kScrSwdlMain, 0x4010262a, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBackClicked()));
    }

    m_content_bg = ControlCreator::CreateComposite(this, kScrSwdlMain, 0x40102637, 2, 0x83, 0x31e, 0x15b, 3);
    if (m_content_bg) m_content_bg->SetSize(0x31e, 0x15b);

    m_btn_update = ControlCreator::CreateButton(this, kScrSwdlMain, 0x40102631, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (m_btn_update) {
        m_btn_update->SetText(0, "");
        m_btn_update->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = m_btn_update->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btn_update, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnUpdateClicked()));
    }

    for (int i = 0; i < 6; ++i) {
        m_text_content[i] = ControlCreator::CreateText(this, kScrSwdlMain, 0x40102639 + i);
        if (m_text_content[i]) {
            m_text_content[i]->SetText("", 0);
            m_text_content[i]->SetColor(0xff1a1a1a);
        }
    }
}

VService_SWDLMainPage::~VService_SWDLMainPage() {}

// 0x001edeb0 VService_SWDLMainPage::UpdateContents
void VService_SWDLMainPage::UpdateContents() {
    VPowerProxy* power = VPowerProxy::Instance();
    const VPowerProxy::Versions versions = power->GetVersions();
    // Stock 0x0005a30c selects software[1] on MQB (platform 2), software[0] otherwise.
    const char* sw_src = power->GetPlatformType() == 2 ? versions.software[1] : versions.software[0];
    char sw[11];
    memset(sw, 0, sizeof(sw));
    memcpy(sw, sw_src, 10);
    if (m_text_content[1]) {
        m_text_content[1]->SetText(QString::fromUtf8(sw), 0);
    }
    if (m_text_content[3]) {
        m_text_content[3]->SetText(ReadBoundedInfo(1), 0);
    }
    if (m_text_content[5]) {
        m_text_content[5]->SetText(ReadBoundedInfo(2), 0);
    }
}

// 0x001ee0c4 VService_SWDLMainPage::InitData
void VService_SWDLMainPage::InitData() {
    if (m_btn_back) m_btn_back->SetVisibility(true);
    if (m_btn_update) {
        m_btn_update->SetVisibility(true);
        m_btn_update->SetText(0, 0x175a2);
    }
    if (m_text_headline) m_text_headline->SetText(0x175e1);
    if (m_text_content[0]) m_text_content[0]->SetText(0x17537);
    if (m_text_content[1]) m_text_content[1]->SetText("", 0);
    if (m_text_content[2]) m_text_content[2]->SetText(0x17557);
    if (m_text_content[3]) m_text_content[3]->SetText("", 0);
    if (m_text_content[4]) m_text_content[4]->SetText(0x17517);
    if (m_text_content[5]) m_text_content[5]->SetText("", 0);
    UpdateContents();
}

// 0x001ee1cc VService_SWDLMainPage::Start
void VService_SWDLMainPage::Start() {
    // DEVIATION: reset m_update_clicked so a re-entered 0xe4 page can trigger update again.
    m_update_clicked = false;
    InitData();
    VBasePage::Start();
}

// DEVIATION: reset m_update_clicked and refresh SWDL info when ShowPage(0xe4)
// reuses an open instance (stock 0x0002c34c returns early without calling Start).
void VService_SWDLMainPage::RefreshOnReuse() {
    m_update_clicked = false;
    InitData();
}

// Vtable slot 0x9c at 0x001ee1f4 (outside Ghidra export): VService_SWDLMainPage::End
void VService_SWDLMainPage::Stop() {
    VBasePage::Stop();
}

// 0x001ee214 VService_SWDLMainPage::ReceiveMsg
void VService_SWDLMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgService || msg.len < 3 || msg.grp != 0xbe || msg.sub != 0x01) {
        return;
    }
    ServiceRxEvent ev;
    if (!DecodeServiceVmfMsg(msg.grp, msg.sub, msg.data, static_cast<uint16_t>(msg.len - 2u), &ev)) {
        return;
    }
    VServiceData* sd = VServiceData::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    if (ev.action == kServiceRxSwdlExitPushE2) {
        sd->SetDownloadTextType(8);
        sd->SetAllShowInputTitleType(1);
        disp->PushPage(0xe2);
        disp->RemovePage(kScrSwdlMain);
        return;
    }
    if (ev.action == kServiceRxSwdlReleasePkg1) {
        sd->SetShowPageMode(2);
        sd->SetReleaseNumber(1);
        sd->SetReleasePkg(0, ev.text, ev.text_len);
        disp->PushPage(0xe1);
        disp->RemovePage(kScrSwdlMain);
        return;
    }
    if (ev.action == kServiceRxSwdlReleasePkg2) {
        if (ev.pkg_slot == 0) {
            sd->SetReleasePkg(0, ev.text, ev.text_len);
            return;
        }
        sd->SetReleasePkg(1, ev.text, ev.text_len);
        sd->SetShowPageMode(2);
        sd->SetReleaseNumber(2);
        disp->PushPage(0xe1);
        disp->RemovePage(kScrSwdlMain);
    }
}

// 0x001ee3f4 VService_SWDLMainPage::OnBackClicked
void VService_SWDLMainPage::OnBackClicked() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    if (!VPageManager::Instance()->FindPage(0x39)) {
        disp->RemovePage(kScrSwdlMain);
        VServiceData* sd = VServiceData::Instance();
        sd->SetShowPageMode(0);
        sd->SetDownloadType(1);
        disp->PushPage(0xe1);
        return;
    }
    disp->RemovePage(kScrSwdlMain);
}

// 0x001ee450 VService_SWDLMainPage::OnUpdateClicked
void VService_SWDLMainPage::OnUpdateClicked() {
    if (m_update_clicked) return;
    m_update_clicked = true;
    VServiceData* sd = VServiceData::Instance();
    sd->SetDownloadType(0);
    sd->SetFMAMInputRre(1);
    VServiceProxy::Instance()->SendSystemUpdateEntry(1);
}

// 0x001ed3f0 VService_SWDLMainPage::IgdtKeyHandler
unsigned VService_SWDLMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key != 6 && key != 7 && key != 8) return 0;
    if (VBasePage* page = VPageManager::Instance()->FindPage(kScrSwdlMain)) {
        if (key == 7) page->RREUpHandler();
        else if (key == 8) page->RREDnHandler();
        else page->RREPushHandler(state);
    }
    return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
}
