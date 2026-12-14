// Stock source: display/page/phone/vphonecallstackupdatepage.cpp
#include "display/page/phone/vphonecallstackupdatepage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VDropdownCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0x5f;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kFilterStrs[4] = {0xec71, 0xec4b, 0xec1e, 0xebee};
const uint32_t kDdTags[4] = {0x40101ab3, 0x40101ab8, 0x40101abd, 0x40101ac2};
const uint32_t kDdDivs[3] = {0x40101ab7, 0x40101abc, 0x40101ac1};

} // namespace

// 0x002366d0 VPhoneCallStackUpdatePage::IgdtKeyHandler
unsigned VPhoneCallStackUpdatePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    if (key == 7) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScreen)) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(7) ? 1 : 0;
    }
    if (key == 8) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScreen)) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(8) ? 1 : 0;
    }
    if (key == 6) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScreen)) page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(6) ? 1 : 0;
    }
    return 0;
}

// 0x002374b8 VPhoneCallStackUpdatePage::VPhoneCallStackUpdatePage
VPhoneCallStackUpdatePage::VPhoneCallStackUpdatePage() : m_btn_header(0), m_dropdown(0), m_loading(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x42103dfa, tint);
    hmi_wrapper_igdt_set_color(0x42103dfb, tint);
    hmi_wrapper_igdt_set_color(0x42103dfc, tint);
    hmi_wrapper_igdt_set_color(0x4210470d, tint);
    for (uint32_t t = 0x42103e35; t <= 0x42103e40; ++t) hmi_wrapper_igdt_set_color(t, tint);
    for (uint32_t t = 0x42103e2c; t <= 0x42103e34; ++t) hmi_wrapper_igdt_set_color(t, tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40101aae, 0, 61, 800, 12, 1);
    m_btn_header = ControlCreator::CreateButton(this, kScreen, 0x40101aa9, 379, 1, 340, 61, 1);
    if (m_btn_header) {
        m_btn_header->SetText(0, kFilterStrs[0]);
        if (IgdtTextItem* t = m_btn_header->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_header, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnHeaderButton(Item*, int32_t, int32_t, int32_t)));
    }
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40101aa3, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }

    static const char* const kSlots[4] = {
        SLOT(OnDropDownBtn1(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnDropDownBtn2(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnDropDownBtn3(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnDropDownBtn4(Item*, int32_t, int32_t, int32_t))
    };
    CompositeItem* dd_cursor = ControlCreator::CreateComposite(this, kScreen, 0x40101ac6, 401, 63, 376, 71, 3);
    ItemContainer dd_items;
    for (int i = 0; i < 4; ++i) {
        VSelectButtonCtrl* btn = ControlCreator::CreateSelectButton(kScreen, kDdTags[i], 401, 63 + i * 68, 376, 71, 0);
        if (!btn) continue;
        btn->SetText(0, kFilterStrs[i]);
        btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = btn->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (i > 0) btn->SetDivider(ControlCreator::CreateComposite(this, kScreen, kDdDivs[i - 1], 412, 64 + i * 68, 354, 2, 1));
        if (dd_cursor) btn->SetCursor(dd_cursor);
        connect(btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kSlots[i]);
        dd_items.push_back(btn);
    }
    StaticList* dd_list = new StaticList(401, 63, 376, 411, dd_items, 0, 0x40101ab1, 0, 68, -3);
    CompositeItem* dd_bg = ControlCreator::CreateComposite(kScreen, 0x40101ab2, 377, 40, 424, 322, 3);
    m_dropdown = new VDropdownCtrl(4, dd_list, 0x1000972, 0x1000973, dd_bg, m_btn_header);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);

    m_loading = new VLoadingCtrl(12, 1000, 0x40101ac7, 0x3000ed5);
    AddChild(m_loading);
}

// 0x00236794 VPhoneCallStackUpdatePage::~VPhoneCallStackUpdatePage
VPhoneCallStackUpdatePage::~VPhoneCallStackUpdatePage() {}

// 0x00236818 VPhoneCallStackUpdatePage::ShowUpdateScreen
void VPhoneCallStackUpdatePage::ShowUpdateScreen() {
    hmi_wrapper_igdt_set_text_id(0x576, 0xecbc);
    const int filter = VPhoneData::Instance()->GetCallStackFilter();
    const int idx = (filter >= 1 && filter <= 4) ? (4 - filter) : 0;
    if (m_btn_header) m_btn_header->SetText(0, kFilterStrs[idx]);
    if (VPhoneData::Instance()->GetPhoneCallStackScrType() == 1) {
        hmi_wrapper_igdt_set_branch(0x100097c, 1);
        hmi_wrapper_igdt_set_text_id(0x57c, 0xed81);
        if (m_loading) m_loading->SetActive(true);
    } else {
        hmi_wrapper_igdt_set_branch(0x100097c, 0);
        hmi_wrapper_igdt_set_text_id(0x575, 0xece5);
        if (m_loading) m_loading->SetActive(false);
    }
}

// 0x00236cbc VPhoneCallStackUpdatePage::Start
void VPhoneCallStackUpdatePage::Start() {
    SetScreenId(kScreen);
    VBTProxy::Instance()->SendCommand(BtHistoryCommand(VPhoneData::Instance()->GetCallStackFilter(), 0, 7));
    ShowUpdateScreen();
    VBasePage::Start();
}

// 0x00236ce4 VPhoneCallStackUpdatePage::End
void VPhoneCallStackUpdatePage::Stop() {
    if (m_loading) m_loading->SetActive(false);
    VBasePage::Stop();
}

// Stock 0x00236d94 (VPhoneCallStackUpdatePage::ReceiveMsg; no decompile export)
void VPhoneCallStackUpdatePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 0x21) {
        if (!VBTProxy::Instance()->GetState().recent.empty()) {
            VDisplayProxy::Instance()->PushPage(0x5e);
        } else {
            VPhoneData::Instance()->SetPhoneCallStackScrType(0);
            ShowUpdateScreen();
        }
    } else if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
}

// Stock 0x00237498 (VPhoneCallStackUpdatePage::RemoteKeyEvent; no decompile export)
void VPhoneCallStackUpdatePage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x00236e48 VPhoneCallStackUpdatePage::RREUpHandler
void VPhoneCallStackUpdatePage::RREUpHandler() {
    if (m_dropdown && m_dropdown->IsVisible() && m_dropdown->GetList()) m_dropdown->GetList()->RREUpHandler();
}

// 0x00236e84 VPhoneCallStackUpdatePage::RREDnHandler
void VPhoneCallStackUpdatePage::RREDnHandler() {
    if (m_dropdown && m_dropdown->IsVisible() && m_dropdown->GetList()) m_dropdown->GetList()->RREDnHandler();
}

// 0x00236ec0 VPhoneCallStackUpdatePage::RREPushHandler
void VPhoneCallStackUpdatePage::RREPushHandler(int state) {
    if (m_dropdown && m_dropdown->IsVisible() && m_dropdown->GetList()) m_dropdown->GetList()->RREPushHandler(state);
}

void VPhoneCallStackUpdatePage::SelectFilter(int idx) {
    VPhoneData::Instance()->SetCallStackFilter(static_cast<uint8_t>(4 - idx));
    if (m_btn_header) m_btn_header->SetText(0, kFilterStrs[idx]);
    if (m_dropdown) {
        m_dropdown->SetActive(idx);
        m_dropdown->ShowDropDown(false, 0, true);
    }
    VBTProxy::Instance()->SendCommand(BtHistoryCommand(static_cast<uint8_t>(4 - idx), 0, 7));
}

// 0x00236f04 VPhoneCallStackUpdatePage::OnHeaderButton
void VPhoneCallStackUpdatePage::OnHeaderButton(Item*, int32_t, int32_t, int32_t) {
    if (!m_dropdown) return;
    const int filter = VPhoneData::Instance()->GetCallStackFilter();
    const int idx = (filter >= 1 && filter <= 4) ? (4 - filter) : 0;
    m_dropdown->SetActive(idx);
    m_dropdown->ShowDropDown(!m_dropdown->IsVisible(), 0, true);
}

// 0x00236f9c VPhoneCallStackUpdatePage::OnBackButton
void VPhoneCallStackUpdatePage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00236fb0 VPhoneCallStackUpdatePage::OnDropDownBtn1
void VPhoneCallStackUpdatePage::OnDropDownBtn1(Item*, int32_t, int32_t, int32_t) { SelectFilter(0); }
// 0x002370ec VPhoneCallStackUpdatePage::OnDropDownBtn2
void VPhoneCallStackUpdatePage::OnDropDownBtn2(Item*, int32_t, int32_t, int32_t) { SelectFilter(1); }
// 0x00237224 VPhoneCallStackUpdatePage::OnDropDownBtn3
void VPhoneCallStackUpdatePage::OnDropDownBtn3(Item*, int32_t, int32_t, int32_t) { SelectFilter(2); }
// 0x00237360 VPhoneCallStackUpdatePage::OnDropDownBtn4
void VPhoneCallStackUpdatePage::OnDropDownBtn4(Item*, int32_t, int32_t, int32_t) { SelectFilter(3); }
