// Stock source: display/page/phone_setup/vphonesetuppage.cpp
#include "display/page/phone_setup/vphonesetuppage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0x66;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x42104b0d, 0x42104b0e, 0x42104b0f,
    0x42104b04, 0x42104b05, 0x42104b06, 0x42104b07, 0x42104b08, 0x42104b09, 0x42104b0a, 0x42104b0b, 0x42104b0c
};

} // namespace

// 0x0009d48c VPhoneSetupPage::IgdtKeyHandler
unsigned VPhoneSetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x0009ef9c VPhoneSetupPage::VPhoneSetupPage
VPhoneSetupPage::VPhoneSetupPage()
    : m_in_call(false),
      m_reminder_enabled(true),
      m_btn_back(0),
      m_list(0),
      m_btn_handsfree(0),
      m_btn_select_phone(0),
      m_btn_bluetooth(0),
      m_btn_profile(0),
      m_btn_reminder(0) {
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40101f89, 0, 0, 800, 480, 3);

    IgdtTextItem* title = new IgdtTextItem(0x6b3);
    title->SetText(0x10653);
    AddChild(title);

    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0, 61, 8, 12, 0x42104b0d, 0));
    parts.push_back(new IgdtImageItem(8, 61, 14, 12, 0x42104b0e, 0));
    parts.push_back(new IgdtImageItem(22, 61, 8, 12, 0x42104b0f, 0));
    AddChild(new CompositeItem(0, 61, 800, 12, 0, 0, 1, parts, 0x40101f9a));

    m_btn_back = new IgdtButton(719, 1, 61, 61, 0x10001d, 0, 0x10001d, 0x1000b3f, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_btn_back);

    parts.clear();
    parts.push_back(new IgdtImageItem(0, 63, 8, 10, 0x42104afb, 0));
    parts.push_back(new IgdtImageItem(8, 63, 24, 10, 0x42104afc, 0));
    parts.push_back(new IgdtImageItem(32, 63, 8, 10, 0x42104afd, 0));
    parts.push_back(new IgdtImageItem(0, 73, 8, 15, 0x42104afe, 0));
    parts.push_back(new IgdtImageItem(8, 73, 24, 15, 0x42104aff, 0));
    parts.push_back(new IgdtImageItem(32, 73, 8, 15, 0x42104b00, 0));
    parts.push_back(new IgdtImageItem(0, 88, 8, 15, 0x42104b01, 0));
    parts.push_back(new IgdtImageItem(8, 88, 24, 15, 0x42104b02, 0));
    parts.push_back(new IgdtImageItem(32, 88, 8, 15, 0x42104b03, 0));
    AddChild(new CompositeItem(0, 63, 800, 411, 0, 0, 3, parts, 0));

    ItemContainer rows;
    m_btn_handsfree = ControlCreator::CreateSelectButton(kScreen, 0x40101f8b, 22, 63, 758, 71, 1);
    if (m_btn_handsfree) {
        m_btn_handsfree->SetText(0, 0x107dc);
        m_btn_handsfree->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_handsfree->GetTextItem(0)) t->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_btn_handsfree, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnHandsfreeClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_handsfree);
        rows.push_back(m_btn_handsfree);
    }

    m_btn_select_phone = ControlCreator::CreateButton(kScreen, 0x40101f8d, 22, 131, 758, 71, 1);
    if (m_btn_select_phone) {
        m_btn_select_phone->SetText(0, 0x1090a);
        m_btn_select_phone->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_select_phone->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_select_phone, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnPhoneSelectionClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_select_phone);
        rows.push_back(m_btn_select_phone);
    }

    m_btn_bluetooth = ControlCreator::CreateButton(kScreen, 0x40101f8f, 22, 199, 758, 71, 1);
    if (m_btn_bluetooth) {
        m_btn_bluetooth->SetText(0, 0x107cd);
        m_btn_bluetooth->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_bluetooth->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_bluetooth, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnBluetoothSetupClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_bluetooth);
        rows.push_back(m_btn_bluetooth);
    }

    m_btn_profile = ControlCreator::CreateButton(kScreen, 0x40101f91, 22, 267, 758, 71, 1);
    if (m_btn_profile) {
        m_btn_profile->SetText(0, 0x10827);
        m_btn_profile->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_profile->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_profile, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnUserProfileSettingsClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_profile);
        rows.push_back(m_btn_profile);
    }

    m_btn_reminder = ControlCreator::CreateSelectButton(kScreen, 0x40101f96, 22, 335, 758, 71, 1);
    if (m_btn_reminder) {
        m_btn_reminder->SetText(0, 0x10879);
        m_btn_reminder->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_reminder->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_reminder, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnPhoneReminderEnableClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_reminder);
        rows.push_back(m_btn_reminder);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40101f99, 22, 63, 758, 71, 3);
    if (cursor) {
        for (size_t i = 0; i < rows.size(); ++i) {
            if (IgdtButton* btn = dynamic_cast<IgdtButton*>(rows[i])) btn->SetCursor(cursor);
        }
    }

    m_list = new StaticList(22, 63, 758, 343, rows, 0, 0x40101f8a, 0x40101f98, 68, -3);
    AddChild(m_list);
}

// 0x0009d5d0 VPhoneSetupPage::~VPhoneSetupPage
VPhoneSetupPage::~VPhoneSetupPage() {}

// 0x0009deb0 VPhoneSetupPage::Start
void VPhoneSetupPage::Start() {
    SetScreenId(kScreen);
    UpdateList();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// 0x0009dfc0 VPhoneSetupPage::End
void VPhoneSetupPage::Stop() {
    if (m_list) m_list->ClearCursor();
    VBasePage::Stop();
}

// Stock 0x0009e064 (VPhoneSetupPage::PopFront; no decompile export)
void VPhoneSetupPage::Resume() {
    VBasePage::Resume();
    UpdateList();
    if (m_list) m_list->TakeCursor();
}

// Stock 0x0009e0fc (VPhoneSetupPage::ReceiveMsg; no decompile export)
void VPhoneSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        (msg.sub == 7 || msg.sub == 8 || msg.sub == 9 || msg.sub == 0x47)) {
        UpdateList();
    } else if (msg.type == kDisplayMsgPower && msg.grp == 0xc9 && msg.sub == 8) {
        UpdateList();
    }
}

// Stock 0x0009ef64 (VPhoneSetupPage::RemoteKeyEvent; no decompile export)
void VPhoneSetupPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBtnBackClicked(0, 0, 0, 0);
}

// 0x0009e1b4 VPhoneSetupPage::RREUpHandler
void VPhoneSetupPage::RREUpHandler() {
    if (m_list) m_list->RREUpHandler();
}

// 0x0009e2c0 VPhoneSetupPage::RREDnHandler
void VPhoneSetupPage::RREDnHandler() {
    if (m_list) m_list->RREDnHandler();
}

// 0x0009e3cc VPhoneSetupPage::RREPushHandler
void VPhoneSetupPage::RREPushHandler(int state) {
    if (m_list) m_list->RREPushHandler(state);
}

// 0x0009d65c VPhoneSetupPage::UpdateList
void VPhoneSetupPage::UpdateList() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    m_in_call = (state.calls[0].state == 1 || state.calls[0].state == 2 ||
                 state.calls[1].state == 1 || state.calls[1].state == 2);
    if (m_list && m_btn_handsfree) {
        if (m_in_call) {
            m_list->RestoreItem(0, true);
            m_btn_handsfree->SetState(0);
            m_btn_handsfree->SetSelectIndex(state.private_audio ? 0 : 1);
        } else {
            m_btn_handsfree->SetState(2);
            m_list->RemoveItem(0, true);
        }
    }
    if (m_btn_select_phone) {
        m_btn_select_phone->SetState(m_in_call ? 2 : 0);
    }
    if (m_list && m_btn_bluetooth) {
        if (!bt->IsBtFunctionAvailable() && VPowerProxy::Instance()->GetPlatformType() == 2) {
            m_list->RemoveItem(2, true);
        } else {
            m_list->RestoreItem(2, true);
            m_btn_bluetooth->SetState(m_in_call ? 2 : 0);
        }
    }
    if (m_btn_profile) {
        const bool hfp = state.Connected(kBtProfileHfp) != 0;
        m_btn_profile->SetState((hfp && !m_in_call) ? 0 : 2);
    }
    if (m_btn_reminder) {
        m_reminder_enabled = VBTProxy::Instance()->IsReminderEnabled();
        m_btn_reminder->SetSelectIndex(m_reminder_enabled ? 1 : 0);
    }
}

// Stock 0x0009e4e0 (VPhoneSetupPage::OnBtnBackClicked; no decompile export)
void VPhoneSetupPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0009e4f4 VPhoneSetupPage::OnBtnHandsfreeClicked
void VPhoneSetupPage::OnBtnHandsfreeClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy* bt = VBTProxy::Instance();
    const uint8_t next = bt->GetState().private_audio ? 0 : 1;
    bt->SendCommand(BtMakeCommand(0x11, &next, 1));
}

// 0x0009e714 VPhoneSetupPage::OnBtnPhoneSelectionClicked
void VPhoneSetupPage::OnBtnPhoneSelectionClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    if (!state.powered) {
        VDisplayProxy::Instance()->PushPage(0x5d);
        return;
    }
    if (state.paired.empty()) {
        bt->SetBtSourcePage(0);
        VDisplayProxy::Instance()->PushPage(0x07);
    } else {
        VDisplayProxy::Instance()->PushPage(0x6a);
    }
}

// 0x0009e93c VPhoneSetupPage::OnBtnBluetoothSetupClicked
void VPhoneSetupPage::OnBtnBluetoothSetupClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy* bt = VBTProxy::Instance();
    VPowerProxy* pwr = VPowerProxy::Instance();
    if (!pwr->IsAccOn() && !pwr->GetIgnitionStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0x51);
        return;
    }
    if (bt->IsBtSearching()) {
        VDisplayProxy::Instance()->ShowPopPage(0x42);
        return;
    }
    if (bt->IsBtPairing()) {
        VDisplayProxy::Instance()->ShowPopPage(0x4d);
        return;
    }
    VDisplayProxy::Instance()->PushPage(0x5d);
}

// 0x0009eb64 VPhoneSetupPage::OnBtnUserProfileSettingsClicked
void VPhoneSetupPage::OnBtnUserProfileSettingsClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x69);
}

// 0x0009ed5c VPhoneSetupPage::OnBtnPhoneReminderEnableClicked
void VPhoneSetupPage::OnBtnPhoneReminderEnableClicked(Item*, int32_t, int32_t, int32_t) {
    m_reminder_enabled = !m_reminder_enabled;
    VBTProxy::Instance()->SetReminderEnabled(m_reminder_enabled);
    if (m_btn_reminder) m_btn_reminder->SetSelectIndex(m_reminder_enabled ? 1 : 0);
}
