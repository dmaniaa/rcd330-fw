// Stock source: display/page/phone/vbtprofileselectionpage.cpp
#include "display/page/phone/vbtprofileselectionpage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ImageItemContainer;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::TextItemContainer;
using STDPlusLogicalControlLibrary::VCallStackListButton;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0x05;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x421002ab, 0x421002ac, 0x421002ad,
    0x421002b8, 0x421002bb, 0x421002ca, 0x421002d4,
    0x421002d7, 0x421002d8, 0x421002d9, 0x421002da, 0x421002db, 0x421002dc, 0x421002dd, 0x421002de, 0x421002df
};

BtDevice FindSelectedDevice(const BtState& state) {
    const uint8_t sel_id = VPhoneData::Instance()->GetSelectedDeviceId();
    for (size_t i = 0; sel_id && i < state.paired.size(); ++i) {
        if (state.paired[i].id == sel_id) return state.paired[i];
    }
    return state.remote_device;
}

} // namespace

// 0x00195d34 VBtProfileSelectionPage::IgdtKeyHandler
unsigned VBtProfileSelectionPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x00197d90 VBtProfileSelectionPage::VBtProfileSelectionPage
VBtProfileSelectionPage::VBtProfileSelectionPage() : m_btn_all(0), m_btn_hfp(0), m_btn_a2dp(0), m_list(0) {
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40100178, 0, 61, 800, 12, 1);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40100172, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }

    CompositeBackground* all_bg = ControlCreator::CreateCompositeBackground(kScreen, 0x4010017c, 22, 63, 756, 71, 1);
    TextItemContainer all_texts;
    if (IgdtTextItem* t = ControlCreator::CreateText(kScreen, 0x40100182)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        all_texts.push_back(t);
    }
    ImageItemContainer all_imgs;
    ImageItemContainer all_glows;
    all_imgs.push_back(ControlCreator::CreateImage(kScreen, 0x430000a5));
    all_imgs.push_back(ControlCreator::CreateImage(kScreen, 0x430000a6));
    all_glows.push_back(ControlCreator::CreateImage(kScreen, 0x430000a7));
    all_glows.push_back(ControlCreator::CreateImage(kScreen, 0x430000a8));
    m_btn_all = new VCallStackListButton(22, 63, 758, 71, 0x4010017a, 0x1000048, 0x4010017b, 0x1000049, all_bg,
                                         all_texts, all_imgs, all_glows, 0, 0, 0x18);
    m_btn_all->SetText(0, 0xe987);
    m_btn_all->SetTextColor(kTextColorNormal, kTextColorDisabled);
    connect(m_btn_all, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnAllButton(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_btn_all);

    m_btn_hfp = ControlCreator::CreateSelectButton(kScreen, 0x40100183, 22, 131, 758, 71, 1);
    if (m_btn_hfp) {
        m_btn_hfp->SetText(0, 0xea59);
        m_btn_hfp->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_hfp->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_hfp, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnHfpButton(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_hfp);
    }

    m_btn_a2dp = ControlCreator::CreateSelectButton(kScreen, 0x40100188, 22, 199, 758, 71, 1);
    if (m_btn_a2dp) {
        m_btn_a2dp->SetText(0, 0xea05);
        m_btn_a2dp->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_a2dp->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_a2dp, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnA2dpButton(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_a2dp);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x4010018d, 22, 63, 756, 71, 3);
    if (cursor) {
        if (m_btn_all) m_btn_all->SetCursor(cursor);
        if (m_btn_hfp) m_btn_hfp->SetCursor(cursor);
        if (m_btn_a2dp) m_btn_a2dp->SetCursor(cursor);
    }

    ItemContainer rows;
    if (m_btn_all) rows.push_back(m_btn_all);
    if (m_btn_hfp) rows.push_back(m_btn_hfp);
    if (m_btn_a2dp) rows.push_back(m_btn_a2dp);
    m_list = new StaticList(22, 63, 758, 207, rows, 0, 0x40100179, 0, 68, -3);
    AddChild(m_list);
}

VBtProfileSelectionPage::~VBtProfileSelectionPage() {}

// 0x001960f8 VBtProfileSelectionPage::UpdateTitle
void VBtProfileSelectionPage::UpdateTitle() {
    const BtDevice dev = FindSelectedDevice(VBTProxy::Instance()->GetState());
    const QString name = QString::fromUtf8(dev.name.c_str());
    IgdtWchar wname[128];
    const int n = name.size() < 127 ? name.size() : 127;
    for (int i = 0; i < n; ++i) wname[i] = static_cast<IgdtWchar>(name[i].unicode());
    wname[n] = 0;
    hmi_wrapper_igdt_set_text_arg(0x1d, 0xa67, wname, 0, 0);
}

// 0x001961c0 VBtProfileSelectionPage::UpdateListData
void VBtProfileSelectionPage::UpdateListData() {
    const BtState state = VBTProxy::Instance()->GetState();
    const BtDevice dev = FindSelectedDevice(state);
    const bool has_hfp = (dev.services & kBtProfileHfp) != 0;
    const bool has_a2dp = (dev.services & (kBtProfileA2dp | kBtProfileAvrcp)) != 0;
    if (m_btn_all) m_btn_all->SetState((has_hfp && has_a2dp) ? 0 : 2);
    if (m_btn_hfp) m_btn_hfp->SetState(has_hfp ? 0 : 2);
    if (m_btn_a2dp) m_btn_a2dp->SetState(has_a2dp ? 0 : 2);
}

// 0x00196a28 VBtProfileSelectionPage::Start
void VBtProfileSelectionPage::Start() {
    SetScreenId(kScreen);
    UpdateTitle();
    UpdateListData();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// 0x00196ad4 VBtProfileSelectionPage::End
void VBtProfileSelectionPage::Stop() {
    VBasePage::Stop();
}

// 0x00196b1c VBtProfileSelectionPage::PopFront
void VBtProfileSelectionPage::Resume() {
    VBasePage::Resume();
    UpdateListData();
    if (m_list) m_list->TakeCursor();
}

// 0x00196bb0 VBtProfileSelectionPage::ReceiveMsg
void VBtProfileSelectionPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        (msg.sub == 6 || msg.sub == 7 || msg.sub == 8 || msg.sub == 0x3e || msg.sub == 0x60)) {
        UpdateListData();
    }
}

void VBtProfileSelectionPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x00196d04 VBtProfileSelectionPage::OnBackButton
void VBtProfileSelectionPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00197234 VBtProfileSelectionPage::OnAllButton
void VBtProfileSelectionPage::OnAllButton(Item*, int32_t, int32_t, int32_t) {
    const BtDevice dev = FindSelectedDevice(VBTProxy::Instance()->GetState());
    VBTProxy::Instance()->SendCommand(BtConnectCommand(dev, kBtProfileHfp | kBtProfileAvrcp));
}

// 0x00196d18 VBtProfileSelectionPage::OnHfpButton
void VBtProfileSelectionPage::OnHfpButton(Item*, int32_t, int32_t, int32_t) {
    const BtDevice dev = FindSelectedDevice(VBTProxy::Instance()->GetState());
    VBTProxy::Instance()->SendCommand(BtConnectCommand(dev, kBtProfileHfp));
}

// 0x001978c4 VBtProfileSelectionPage::OnA2dpButton
void VBtProfileSelectionPage::OnA2dpButton(Item*, int32_t, int32_t, int32_t) {
    const BtDevice dev = FindSelectedDevice(VBTProxy::Instance()->GetState());
    VBTProxy::Instance()->SendCommand(BtConnectCommand(dev, kBtProfileAvrcp));
}
