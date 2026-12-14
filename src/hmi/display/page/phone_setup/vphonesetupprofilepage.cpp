// Stock source: display/page/phone_setup/vphonesetupprofilepage.cpp
#include "display/page/phone_setup/vphonesetupprofilepage.h"

#include <stdio.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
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

const uint8_t kScreen = 0x69;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x42104c2b, 0x42104c2c, 0x42104c2d,
    0x42104c19, 0x42104c1a, 0x42104c1b, 0x42104c1c, 0x42104c1d, 0x42104c1e, 0x42104c1f, 0x42104c20, 0x42104c21,
    0x42104c49, 0x42104c4a, 0x42104c4b, 0x42104c4c, 0x42104c4d, 0x42104c4e, 0x42104c4f, 0x42104c50, 0x42104c51
};
const uint32_t kRowTags[6] = {0x4010202f, 0x40102035, 0x4010203b, 0x40102041, 0x40102047, 0x4010204d};
const uint32_t kRowStr0[6] = {0x10b8f, 0x10c28, 0x10bf0, 0x10b2d, 0x10813, 0x10aff};

} // namespace

// 0x00099848 VPhoneSetupProfilePage::IgdtKeyHandler
unsigned VPhoneSetupProfilePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x00099d1c VPhoneSetupProfilePage::VPhoneSetupProfilePage
VPhoneSetupProfilePage::VPhoneSetupProfilePage() : m_list(0), m_dropdown(0) {
    for (int i = 0; i < 6; ++i) m_rows[i] = 0;
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x4010205a, 0, 61, 800, 12, 1);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40102054, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }

    ItemContainer items;
    for (int i = 0; i < 6; ++i) {
        IgdtButton* btn = ControlCreator::CreateButton(kScreen, kRowTags[i], 22, 63 + i * 68, 758, 71, 1);
        m_rows[i] = btn;
        if (!btn) continue;
        btn->SetText(0, kRowStr0[i]);
        btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t0 = btn->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = btn->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnItemClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(btn);
        items.push_back(btn);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40102053, 22, 63, 756, 71, 3);
    if (cursor) {
        for (int i = 0; i < 6; ++i) {
            if (m_rows[i]) m_rows[i]->SetCursor(cursor);
        }
    }

    m_list = new StaticList(22, 63, 758, 408, items, 0, 0x4010202e, 0, 68, -3);
    AddChild(m_list);

    // Sort-by dropdown.
    ControlCreator::CreateComposite(this, kScreen, 0x4010205c, 0, 0, 800, 480, 0);
    CompositeItem* dd_cursor = ControlCreator::CreateComposite(this, kScreen, 0x40102068, 401, 63, 376, 71, 3);
    CompositeItem* dd_div = ControlCreator::CreateComposite(this, kScreen, 0x40102067, 412, 132, 354, 2, 1);
    VSelectButtonCtrl* dd1 = ControlCreator::CreateSelectButton(kScreen, 0x4010205f, 401, 63, 376, 71, 0);
    VSelectButtonCtrl* dd2 = ControlCreator::CreateSelectButton(kScreen, 0x40102063, 401, 131, 376, 71, 0);
    ItemContainer dd_items;
    if (dd1) {
        dd1->SetText(0, 0x10ab9);
        dd1->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = dd1->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (dd_cursor) dd1->SetCursor(dd_cursor);
        connect(dd1, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnDropDownBtn1Clicked(Item*, int32_t, int32_t, int32_t)));
        dd_items.push_back(dd1);
    }
    if (dd2) {
        dd2->SetText(0, 0x10aec);
        dd2->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = dd2->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (dd_div) dd2->SetDivider(dd_div);
        if (dd_cursor) dd2->SetCursor(dd_cursor);
        connect(dd2, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnDropDownBtn2Clicked(Item*, int32_t, int32_t, int32_t)));
        dd_items.push_back(dd2);
    }
    StaticList* dd_list = new StaticList(401, 63, 376, 411, dd_items, 0, 0x4010205d, 0, 68, -3);
    CompositeItem* dd_frame = ControlCreator::CreateComposite(kScreen, 0x4010205e, 377, 40, 424, 186, 3);
    m_dropdown = new VDropdownCtrl(2, dd_list, 0x1000b75, 0x1000b76, dd_frame, m_rows[2]);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);
}

// 0x0009990c VPhoneSetupProfilePage::~VPhoneSetupProfilePage
VPhoneSetupProfilePage::~VPhoneSetupProfilePage() {}

// 0x0009c0a4 VPhoneSetupProfilePage::InitDataToDynamicWare
void VPhoneSetupProfilePage::InitDataToDynamicWare() {
    hmi_wrapper_igdt_set_text_id(0x6d4, 0x10d38);
    UpdateList();
}

// 0x0009cfc4 VPhoneSetupProfilePage::Start
void VPhoneSetupProfilePage::Start() {
    SetScreenId(kScreen);
    InitDataToDynamicWare();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// 0x000999f0 VPhoneSetupProfilePage::End
void VPhoneSetupProfilePage::Stop() {
    VBasePage::Stop();
}

// 0x0009ced0 VPhoneSetupProfilePage::PopFront
void VPhoneSetupProfilePage::Resume() {
    VBasePage::Resume();
    UpdateList();
    if (m_list) m_list->TakeCursor();
}

// 0x0009bfcc VPhoneSetupProfilePage::ReceiveMsg
void VPhoneSetupProfilePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        UpdateList();
        const uint8_t pwr = VPowerProxy::Instance()->GetPowerState();
        if (pwr == 3 || pwr == 6 || pwr == 0x0c) VDisplayProxy::Instance()->ForceShowScreen(0x63);
    } else if (msg.sub == 7 || msg.sub == 0x35 || msg.sub == 0x36 || msg.sub == 0x37 ||
               msg.sub == 0x38 || msg.sub == 0x3b || msg.sub == 0x46 || msg.sub == 0x56) {
        UpdateList();
    }
}

// Stock 0x00099cfc (VPhoneSetupProfilePage::RemoteKeyEvent; no decompile export)
void VPhoneSetupProfilePage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// Stock 0x00099c74 (VPhoneSetupProfilePage::OnVisibilityChanged; no decompile export)
void VPhoneSetupProfilePage::OnVisibilityChanged(Item* item) {
    if (m_dropdown && item == m_dropdown && m_dropdown->IsVisible()) {
        if (m_dropdown->GetList()) m_dropdown->GetList()->TakeCursor();
    } else if (m_list) {
        m_list->TakeCursor();
    }
}

// 0x0009b964 VPhoneSetupProfilePage::UpdateList
void VPhoneSetupProfilePage::UpdateList() {
    const BtState state = VBTProxy::Instance()->GetState();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (m_list) {
        if (region < 2) m_list->RemoveItem(1, true);
        else m_list->RestoreItem(1, true);
        if ((region == 1 || region == 2) && state.in_band_ring) m_list->RemoveItem(4, true);
        else m_list->RestoreItem(4, true);
    }
    if (m_rows[1]) {
        const QString mb = VPhoneData::Instance()->GetMailboxNumber();
        if (mb.isEmpty()) m_rows[1]->SetText(1, 0x10c6d);
        else m_rows[1]->SetText(1, mb.toUtf8().constData());
    }
    if (m_rows[2]) {
        m_rows[2]->SetText(1, state.sort_method == 0 ? 0x10a91u : 0x10accu);
    }
    if (m_rows[3]) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%u/%u", static_cast<unsigned>(state.contacts.size()),
                 static_cast<unsigned>(state.contacts_total));
        m_rows[3]->SetText(1, buf);
    }
    if (m_rows[5]) {
        m_rows[5]->SetState(state.other_profiles.empty() ? 2 : 0);
    }
}

// 0x00099a18 VPhoneSetupProfilePage::OnBackButton
void VPhoneSetupProfilePage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00099a2c VPhoneSetupProfilePage::OnDropDownBtn1Clicked
void VPhoneSetupProfilePage::OnDropDownBtn1Clicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t sort = 0;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x34, &sort, 1));
    if (m_dropdown) {
        m_dropdown->SetActive(0);
        m_dropdown->ShowDropDown(false, 2, true);
    }
    if (m_list) m_list->TakeCursor();
}

// 0x00099b4c VPhoneSetupProfilePage::OnDropDownBtn2Clicked
void VPhoneSetupProfilePage::OnDropDownBtn2Clicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t sort = 1;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x34, &sort, 1));
    if (m_dropdown) {
        m_dropdown->SetActive(1);
        m_dropdown->ShowDropDown(false, 2, true);
    }
    if (m_list) m_list->TakeCursor();
}

// 0x0009d080 VPhoneSetupProfilePage::OnItemClicked
void VPhoneSetupProfilePage::OnItemClicked(Item* item, int32_t, int32_t, int32_t) {
    if (item == m_rows[0]) {
        VDisplayProxy::Instance()->PushPage(0x64);
    } else if (item == m_rows[1]) {
        VDisplayProxy::Instance()->PushPage(0x06);
    } else if (item == m_rows[2] && m_dropdown) {
        const bool show = !m_dropdown->IsVisible();
        m_dropdown->SetActive(VBTProxy::Instance()->GetState().sort_method == 0 ? 0 : 1);
        m_dropdown->ShowDropDown(show, 2, false);
    } else if (item == m_rows[3]) {
        const uint8_t again = 1;
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x36, &again, 1));
    } else if (item == m_rows[4]) {
        VDisplayProxy::Instance()->PushPage(0x65);
    } else if (item == m_rows[5] && !VBTProxy::Instance()->GetState().other_profiles.empty()) {
        VDisplayProxy::Instance()->PushPage(0x68);
    }
}
