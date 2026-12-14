// Stock source: display/page/phone/vphonesetupselection.cpp
#include "display/page/phone/vphonesetupselection.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0x6a;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x42104c5b, 0x42104c5c, 0x42104c5d,
    0x42104c8e, 0x42104c8f, 0x42104c90, 0x42104c91, 0x42104c92, 0x42104c93, 0x42104c94, 0x42104c95, 0x42104c96
};
const uint32_t kRowTags[6] = {0x40102071, 0x40102076, 0x4010207b, 0x40102080, 0x40102085, 0x4010208a};

} // namespace

// 0x001993b0 VPhoneSetupSelection::IgdtKeyHandler
unsigned VPhoneSetupSelection::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x00199e18 VPhoneSetupSelection::VPhoneSetupSelection
VPhoneSetupSelection::VPhoneSetupSelection() : m_list(0) {
    for (int i = 0; i < 6; ++i) m_rows[i] = 0;
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x4010206f, 0, 61, 800, 12, 1);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40102069, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }

    static const char* const kSlots[6] = {
        SLOT(OnItem1(Item*, int32_t, int32_t, int32_t)), SLOT(OnItem2(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem3(Item*, int32_t, int32_t, int32_t)), SLOT(OnItem4(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem5(Item*, int32_t, int32_t, int32_t)), SLOT(OnItem6(Item*, int32_t, int32_t, int32_t))
    };
    ItemContainer items;
    for (int i = 0; i < 6; ++i) {
        VSelectButtonCtrl* row = ControlCreator::CreateSelectButton(kScreen, kRowTags[i], 22, 63 + i * 68, 758, 71, 1);
        m_rows[i] = row;
        if (!row) continue;
        row->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = row->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (i == 0) {
            row->SetSelectIndex(-1);
            row->SetTxtPos(0x18);
            row->SetText(0, 0x109f9);
        }
        connect(row, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kSlots[i]);
        AddChild(row);
        items.push_back(row);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x4010208f, 22, 63, 758, 71, 3);
    if (cursor) {
        for (int i = 0; i < 6; ++i) {
            if (m_rows[i]) m_rows[i]->SetCursor(cursor);
        }
    }

    // STOCK-QUIRK: stock passes container tag 0x40101fae copied from screen 0x67.
    m_list = new StaticList(22, 63, 758, 411, items, 0, 0x40101fae, 0, 68, -3);
    AddChild(m_list);
}

// 0x00199474 VPhoneSetupSelection::~VPhoneSetupSelection
VPhoneSetupSelection::~VPhoneSetupSelection() {}

// 0x00199c9c VPhoneSetupSelection::initialize
void VPhoneSetupSelection::Initialize() {
    hmi_wrapper_igdt_set_text_id(0x6d7, 0x109e5);
    UpdateList();
}

// 0x00199cc4 VPhoneSetupSelection::Start
void VPhoneSetupSelection::Start() {
    SetScreenId(kScreen);
    VBTProxy::Instance()->RequestPairedDevices();
    Initialize();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// 0x001994f8 VPhoneSetupSelection::End
void VPhoneSetupSelection::Stop() {
    VBasePage::Stop();
}

// 0x00199514 VPhoneSetupSelection::PopFront
void VPhoneSetupSelection::Resume() {
    VBasePage::Resume();
    UpdateList();
    if (m_list) m_list->TakeCursor();
}

// Stock 0x00199d14 (VPhoneSetupSelection::ReceiveMsg; no decompile export)
void VPhoneSetupSelection::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        (msg.sub == 6 || msg.sub == 7 || msg.sub == 8)) {
        UpdateList();
    }
}

// Stock 0x00199df8 (VPhoneSetupSelection::RemoteKeyEvent; no decompile export)
void VPhoneSetupSelection::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x001999f8 VPhoneSetupSelection::updateList
void VPhoneSetupSelection::UpdateList() {
    const BtState state = VBTProxy::Instance()->GetState();
    const BtDevice* active_hfp = state.Connected(kBtProfileHfp);
    m_hfp_devices.clear();
    for (size_t i = 0; i < state.paired.size() && m_hfp_devices.size() < 5; ++i) {
        if (state.paired[i].services & kBtProfileHfp) m_hfp_devices.push_back(state.paired[i]);
    }
    for (int i = 1; i < 6; ++i) {
        const size_t idx = static_cast<size_t>(i - 1);
        if (idx < m_hfp_devices.size()) {
            if (m_list) m_list->RestoreItem(i, true);
            if (VSelectButtonCtrl* btn = m_rows[i]) {
                const bool connected = active_hfp && active_hfp->id == m_hfp_devices[idx].id;
                btn->SetText(0, m_hfp_devices[idx].name.c_str());
                btn->SetSelectIndex(connected ? 0 : -1);
                btn->SetTxtPos(connected ? 0x47 : 0x18);
                btn->SetTextMaxWidthOffset(0, connected ? 0 : 0x2f);
            }
        } else if (m_list) {
            m_list->RemoveItem(i, true);
        }
    }
}

void VPhoneSetupSelection::SelectDevice(int idx) {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0xa4);
        return;
    }
    if (idx < 0 || static_cast<size_t>(idx) >= m_hfp_devices.size()) return;
    VBTProxy::Instance()->RequestConnect(m_hfp_devices[idx].id, kBtProfileHfp);
}

// 0x001997b0 VPhoneSetupSelection::OnBackButton
void VPhoneSetupSelection::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x001997c4 VPhoneSetupSelection::OnItem1
void VPhoneSetupSelection::OnItem1(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SetBtSourcePage(kScreen);
    VDisplayProxy::Instance()->PushPage(0x07);
}

// 0x001997f0 VPhoneSetupSelection::OnItem2
void VPhoneSetupSelection::OnItem2(Item*, int32_t, int32_t, int32_t) { SelectDevice(0); }

// 0x00199828 VPhoneSetupSelection::OnItem3
void VPhoneSetupSelection::OnItem3(Item*, int32_t, int32_t, int32_t) { SelectDevice(1); }

// 0x00199860 VPhoneSetupSelection::OnItem4
void VPhoneSetupSelection::OnItem4(Item*, int32_t, int32_t, int32_t) { SelectDevice(2); }

// 0x00199898 VPhoneSetupSelection::OnItem5
void VPhoneSetupSelection::OnItem5(Item*, int32_t, int32_t, int32_t) { SelectDevice(3); }

// 0x001998d0 VPhoneSetupSelection::OnItem6
void VPhoneSetupSelection::OnItem6(Item*, int32_t, int32_t, int32_t) { SelectDevice(4); }
