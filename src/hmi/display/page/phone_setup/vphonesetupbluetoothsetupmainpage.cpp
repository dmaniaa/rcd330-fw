// Stock source: display/page/phone_setup/vphonesetupbluetoothsetupmainpage.cpp
#include "display/page/phone_setup/vphonesetupbluetoothsetupmainpage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/base/vpopupmanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::ListElem;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VDropdownCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0x5d;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x42103b17, 0x42103b18, 0x42103b19,
    0x42103b0e, 0x42103b0f, 0x42103b10, 0x42103b11, 0x42103b12, 0x42103b13, 0x42103b14, 0x42103b15, 0x42103b16,
    0x42103b42, 0x42103b43, 0x42103b44, 0x42103b45, 0x42103b46, 0x42103b47, 0x42103b48, 0x42103b49, 0x42103b4a
};

} // namespace

// 0x000a0750 VPhoneSetupBluetoothSetupMainPage::IgdtKeyHandler
unsigned VPhoneSetupBluetoothSetupMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x000a2b90 VPhoneSetupBluetoothSetupMainPage::VPhoneSetupBluetoothSetupMainPage
VPhoneSetupBluetoothSetupMainPage::VPhoneSetupBluetoothSetupMainPage()
    : m_btn_back(0),
      m_btn_bt_enable(0),
      m_btn_visibility(0),
      m_btn_name(0),
      m_btn_paired(0),
      m_btn_search(0),
      m_btn_audio(0),
      m_btn_dd_anchor(0),
      m_list(0),
      m_dropdown(0) {
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40101963, 0, 0, 800, 480, 3);

    IgdtTextItem* title = new IgdtTextItem(0x534);
    title->SetText(0x15a6);
    AddChild(title);

    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0, 61, 8, 12, 0x42103b17, 0));
    parts.push_back(new IgdtImageItem(8, 61, 14, 12, 0x42103b18, 0));
    parts.push_back(new IgdtImageItem(22, 61, 8, 12, 0x42103b19, 0));
    AddChild(new CompositeItem(0, 61, 800, 12, 0, 0, 1, parts, 0x40101987));

    m_btn_back = new IgdtButton(719, 1, 61, 61, 0x10001d, 0, 0x10001d, 0x1000925, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_btn_back);

    parts.clear();
    parts.push_back(new IgdtImageItem(0, 63, 8, 10, 0x42103b05, 0));
    parts.push_back(new IgdtImageItem(8, 63, 24, 10, 0x42103b06, 0));
    parts.push_back(new IgdtImageItem(32, 63, 8, 10, 0x42103b07, 0));
    parts.push_back(new IgdtImageItem(0, 73, 8, 15, 0x42103b08, 0));
    parts.push_back(new IgdtImageItem(8, 73, 24, 15, 0x42103b09, 0));
    parts.push_back(new IgdtImageItem(32, 73, 8, 15, 0x42103b0a, 0));
    parts.push_back(new IgdtImageItem(0, 88, 8, 15, 0x42103b0b, 0));
    parts.push_back(new IgdtImageItem(8, 88, 24, 15, 0x42103b0c, 0));
    parts.push_back(new IgdtImageItem(32, 88, 8, 15, 0x42103b0d, 0));
    AddChild(new CompositeItem(0, 63, 800, 411, 0, 0, 3, parts, 0));

    ItemContainer rows;
    m_btn_bt_enable = ControlCreator::CreateSelectButton(kScreen, 0x40101964, 22, 63, 758, 71, 1);
    if (m_btn_bt_enable) {
        m_btn_bt_enable->SetText(0, 0x1695);
        m_btn_bt_enable->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_bt_enable->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_bt_enable, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnBluetoothEnabledClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(m_btn_bt_enable);
    }

    m_btn_visibility = ControlCreator::CreateButton(kScreen, 0x40101966, 22, 131, 758, 71, 1);
    if (m_btn_visibility) {
        m_btn_visibility->SetText(0, 0x1796);
        m_btn_visibility->SetText(1, 0x17d5);
        m_btn_visibility->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t0 = m_btn_visibility->GetTextItem(0)) t0->SetGlowIds(0x42103ad9, 0x42103ada, 0x42103adb);
        if (IgdtTextItem* t1 = m_btn_visibility->GetTextItem(1)) t1->SetGlowIds(0x42103adc, 0x42103add, 0x42103ade);
        connect(m_btn_visibility, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnVisibilityClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(m_btn_visibility);
    }
    {
        ItemContainer div;
        div.push_back(new IgdtImageItem(364, 133, 2, 69, 0x42103adf, 0));
        AddChild(new CompositeItem(364, 133, 2, 69, 0, 0, 0, div, 0x4010196d));
    }

    m_btn_name = ControlCreator::CreateButton(kScreen, 0x4010196e, 22, 199, 758, 71, 1);
    if (m_btn_name) {
        m_btn_name->SetText(0, 0x16ae);
        m_btn_name->SetText(1, 0x16d1);
        m_btn_name->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t0 = m_btn_name->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = m_btn_name->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_btn_name, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnNameOfDeviceClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(m_btn_name);
    }
    {
        ItemContainer div;
        div.push_back(new IgdtImageItem(364, 201, 2, 69, 0x42103ae9, 0));
        AddChild(new CompositeItem(364, 201, 2, 69, 0, 0, 0, div, 0x40101975));
    }

    m_btn_paired = ControlCreator::CreateButton(kScreen, 0x40101976, 22, 267, 380, 71, 1);
    if (m_btn_paired) {
        m_btn_paired->SetText(0, 0x171e);
        m_btn_paired->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_paired->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_paired, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnPairedDevicesClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(new ListElem(m_btn_paired, 4));
    }

    m_btn_search = ControlCreator::CreateButton(kScreen, 0x4010197b, 365, 267, 378, 71, 1);
    if (m_btn_search) {
        m_btn_search->SetText(0, 0x1779);
        m_btn_search->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_search->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_search, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnSearchDevicesClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(new ListElem(m_btn_search, 5));
    }

    m_btn_audio = ControlCreator::CreateSelectButton(kScreen, 0x40101980, 22, 335, 758, 71, 1);
    if (m_btn_audio) {
        m_btn_audio->SetText(0, 0x1607);
        m_btn_audio->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = m_btn_audio->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_audio, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnAudioProfilesEnabledClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(m_btn_audio);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40101986, 22, 63, 758, 71, 3);
    if (cursor) {
        cursor->SetVisibility(false);
        if (m_btn_bt_enable) m_btn_bt_enable->SetCursor(cursor);
        if (m_btn_visibility) m_btn_visibility->SetCursor(cursor);
        if (m_btn_name) m_btn_name->SetCursor(cursor);
        if (m_btn_paired) m_btn_paired->SetCursor(cursor);
        if (m_btn_search) m_btn_search->SetCursor(cursor);
        if (m_btn_audio) m_btn_audio->SetCursor(cursor);
    }

    m_list = new StaticList(22, 63, 758, 343, rows, 0, 0x100003, 0x40101985, 68, -3);
    AddChild(m_list);

    // Visibility dropdown.
    CompositeBackground* bg0 = ControlCreator::CreateCompositeBackground(kScreen, 0x40101994, 401, 63, 376, 71, 0);
    CompositeBackground* bg1 = ControlCreator::CreateCompositeBackground(kScreen, 0x40101998, 401, 131, 376, 71, 0);
    CompositeItem* dd_div = ControlCreator::CreateComposite(this, kScreen, 0x4010199a, 412, 132, 352, 2, 1);

    IgdtTextItem* txt0 = new IgdtTextItem(472, 70, 281, 48, 0x537, 2, 0x421002c0, 0x421002c1, 0x421002c2, 0x4510054f, 0);
    const uint32_t st0[4] = {0x3000e0a, 0x3000e0b, 0, 0};
    VSelectButtonCtrl* dd0 = new VSelectButtonCtrl(401, 63, 376, 71, 0x40101992, 0x100092a, 0x40101993, 0x100092b,
                                                   bg0, txt0, 0, 0, st0, 0);
    dd0->SetText(0, 0x17f4);
    dd0->SetTextColor(kTextColorNormal, kTextColorDisabled);
    connect(dd0, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnDropdownVisibleClicked(Item*, int32_t, int32_t, int32_t)));

    IgdtTextItem* txt1 = new IgdtTextItem(472, 138, 281, 48, 0x538, 2, 0x421002c0, 0x421002c1, 0x421002c2, 0x45100550, 0);
    const uint32_t st1[4] = {0x3000e0d, 0x3000e0e, 0, 0};
    VSelectButtonCtrl* dd1 = new VSelectButtonCtrl(401, 131, 376, 71, 0x40101996, 0x100092c, 0x40101997, 0x100092d,
                                                   bg1, txt1, 0, 0, st1, dd_div);
    dd1->SetText(0, 0x182e);
    dd1->SetTextColor(kTextColorNormal, kTextColorDisabled);
    connect(dd1, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnDropdownInvisibleClicked(Item*, int32_t, int32_t, int32_t)));

    CompositeItem* dd_cursor = ControlCreator::CreateComposite(this, kScreen, 0x4010199b, 401, 63, 377, 71, 3);
    if (dd_cursor) {
        dd0->SetCursor(dd_cursor);
        dd1->SetCursor(dd_cursor);
    }

    m_btn_dd_anchor = ControlCreator::CreateButton(kScreen, 0x40101988, 22, 131, 758, 71, 1);
    if (m_btn_dd_anchor) {
        m_btn_dd_anchor->SetText(0, 0x1796);
        m_btn_dd_anchor->SetText(1, 0x17d5);
        m_btn_dd_anchor->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t0 = m_btn_dd_anchor->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = m_btn_dd_anchor->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_btn_dd_anchor, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnKeypadClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_btn_dd_anchor);
    }

    ItemContainer dd_items;
    dd_items.push_back(dd0);
    dd_items.push_back(dd1);
    StaticList* dd_list = new StaticList(401, 63, 424, 411, dd_items, 0, 0x40101990, 0, 71, -3);
    CompositeItem* dd_bg = ControlCreator::CreateComposite(kScreen, 0x40101991, 377, 40, 424, 186, 3);
    m_dropdown = new VDropdownCtrl(2, dd_list, 0x1000926, 0x1000927, dd_bg, m_btn_dd_anchor);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);
}

// 0x000a0894 VPhoneSetupBluetoothSetupMainPage::~VPhoneSetupBluetoothSetupMainPage
VPhoneSetupBluetoothSetupMainPage::~VPhoneSetupBluetoothSetupMainPage() {}

// 0x000a17d4 VPhoneSetupBluetoothSetupMainPage::Start
void VPhoneSetupBluetoothSetupMainPage::Start() {
    SetScreenId(kScreen);
    VBTProxy::Instance()->RequestPairedDevices();
    UpdateList();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// 0x000a1880 VPhoneSetupBluetoothSetupMainPage::PopFront
void VPhoneSetupBluetoothSetupMainPage::Resume() {
    VBasePage::Resume();
    UpdateList();
    if (m_dropdown && !m_dropdown->IsVisible() && m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
}

// 0x000a1948 VPhoneSetupBluetoothSetupMainPage::ReceiveMsg
void VPhoneSetupBluetoothSetupMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        (msg.sub == 0x41 || msg.sub == 0x3e || msg.sub == 0x43 || msg.sub == 0x06 || msg.sub == 0x07 || msg.sub == 0x08)) {
        UpdateList();
    }
}

// Stock 0x000a2b58 (VPhoneSetupBluetoothSetupMainPage::RemoteKeyEvent; no decompile export)
void VPhoneSetupBluetoothSetupMainPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBtnBackClicked(0, 0, 0, 0);
}

// Stock 0x000a2acc (VPhoneSetupBluetoothSetupMainPage::OnVisibilityChanged; no decompile export)
void VPhoneSetupBluetoothSetupMainPage::OnVisibilityChanged(Item* item) {
    if (m_dropdown && item == m_dropdown && m_dropdown->IsVisible()) {
        if (m_dropdown->GetList()) m_dropdown->GetList()->TakeCursor();
    } else if (m_list) {
        m_list->TakeCursor();
    }
}

// 0x000a0920 VPhoneSetupBluetoothSetupMainPage::UpdateList
void VPhoneSetupBluetoothSetupMainPage::UpdateList() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const bool on = state.powered;
    if (m_btn_bt_enable) m_btn_bt_enable->SetSelectIndex(on ? 1 : 0);
    const uint32_t vis_str = state.discoverable ? 0x17d5u : 0x1803u;
    if (m_btn_visibility) {
        m_btn_visibility->SetText(1, vis_str);
        m_btn_visibility->SetState(on ? 0 : 2);
    }
    if (m_btn_dd_anchor) m_btn_dd_anchor->SetText(1, vis_str);
    if (m_btn_name) {
        if (!state.friendly_name.empty()) m_btn_name->SetText(1, state.friendly_name.c_str());
        else m_btn_name->SetText(1, 0x16d1);
        m_btn_name->SetState(on ? 0 : 2);
    }
    if (m_btn_paired) m_btn_paired->SetState(on ? 0 : 2);
    if (m_btn_search) m_btn_search->SetState(on ? 0 : 2);
    if (m_list && m_btn_audio) {
        if (!bt->IsBtFunctionAvailable()) {
            m_list->RemoveItem(5, true);
        } else {
            m_list->RestoreItem(5, true);
            m_btn_audio->SetState(on ? 0 : 2);
            m_btn_audio->SetSelectIndex(state.ready ? 1 : 0);
        }
    }
}

// 0x000a1a80 VPhoneSetupBluetoothSetupMainPage::OnBtnBackClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x000a1b58 VPhoneSetupBluetoothSetupMainPage::OnBtnBluetoothEnabledClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnBluetoothEnabledClicked(Item*, int32_t, int32_t, int32_t) {
    const bool powered = VBTProxy::Instance()->GetState().powered;
    vpopupmanager::Instance()->setBluetoothPopType(
        powered ? vpopupmanager::kBtPopEnableEngine : vpopupmanager::kBtPopToggleEngine);
}

// 0x000a1ce0 VPhoneSetupBluetoothSetupMainPage::OnBtnVisibilityClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnVisibilityClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_dropdown) return;
    const bool vis = VBTProxy::Instance()->GetState().discoverable;
    m_dropdown->SetActive(vis ? 0 : 1);
    m_dropdown->ShowDropDown(true, 1, true);
}

// 0x000a2050 VPhoneSetupBluetoothSetupMainPage::OnBtnNameOfDeviceClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnNameOfDeviceClicked(Item*, int32_t, int32_t, int32_t) {
    VPhoneData::Instance()->SetSpellerMode(1, 0);
    VDisplayProxy::Instance()->PushPage(0xf5);
}

// 0x000a2198 VPhoneSetupBluetoothSetupMainPage::OnBtnPairedDevicesClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnPairedDevicesClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SetBtSourcePage(kScreen);
    VDisplayProxy::Instance()->PushPage(0x67);
}

// 0x000a22d4 VPhoneSetupBluetoothSetupMainPage::OnBtnSearchDevicesClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnSearchDevicesClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SetBtSourcePage(kScreen);
    VDisplayProxy::Instance()->PushPage(0x07);
}

// 0x000a2410 VPhoneSetupBluetoothSetupMainPage::OnBtnAudioProfilesEnabledClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnAudioProfilesEnabledClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->IsBtFunctionAvailable() || !bt->GetState().powered) return;
    VDisplayProxy::Instance()->ShowPopPage(bt->IsBtReady() ? 0x45 : 0x46);
}

// 0x000a2604 VPhoneSetupBluetoothSetupMainPage::OnBtnDropdownVisibleClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnDropdownVisibleClicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t vis = 1;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x30, &vis, 1));
    if (m_dropdown) {
        m_dropdown->SetActive(0);
        m_dropdown->ShowDropDown(false, 1, true);
    }
    if (m_list) m_list->TakeCursor();
}

// 0x000a27d0 VPhoneSetupBluetoothSetupMainPage::OnBtnDropdownInvisibleClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnDropdownInvisibleClicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t vis = 0;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x30, &vis, 1));
    if (m_dropdown) {
        m_dropdown->SetActive(1);
        m_dropdown->ShowDropDown(false, 1, true);
    }
    if (m_list) m_list->TakeCursor();
}

// 0x000a2998 VPhoneSetupBluetoothSetupMainPage::OnBtnKeypadClicked
void VPhoneSetupBluetoothSetupMainPage::OnBtnKeypadClicked(Item*, int32_t, int32_t, int32_t) {
    if (m_dropdown) m_dropdown->ShowDropDown(false, 1, true);
    if (m_list) m_list->TakeCursor();
}
