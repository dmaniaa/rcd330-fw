// Stock source: display/page/phone_setup/vphonesetupinternalringtonepage.cpp
#include "display/page/phone_setup/vphonesetupinternalringtonepage.h"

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

const uint8_t kScreen = 0x65;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x42104ac8, 0x42104ac9, 0x42104aca,
    0x42104ab6, 0x42104ab7, 0x42104ab8, 0x42104ab9, 0x42104aba, 0x42104abb, 0x42104abc, 0x42104abd, 0x42104abe
};
const uint32_t kRowTags[5] = {0x40101f67, 0x40101f6c, 0x40101f71, 0x40101f76, 0x40101f7b};
const uint32_t kRowStrs[5] = {0x10722, 0x10740, 0x10765, 0x10787, 0x107af};

} // namespace

// 0x000ed13c VPhoneSetupInternalRingTonePage::IgdtKeyHandler
unsigned VPhoneSetupInternalRingTonePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x000ed600 VPhoneSetupInternalRingTonePage::VPhoneSetupInternalRingTonePage
VPhoneSetupInternalRingTonePage::VPhoneSetupInternalRingTonePage() : m_ringtone_id(1), m_list(0) {
    for (int i = 0; i < 5; ++i) m_rows[i] = 0;
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40101f82, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackBtnClicked(Item*, int32_t, int32_t, int32_t)));
    }
    ControlCreator::CreateComposite(this, kScreen, 0x40101f88, 0, 61, 800, 12, 1);
    hmi_wrapper_igdt_set_text_id(0x6ad, 0x106b0);
    ControlCreator::CreateComposite(this, kScreen, 0x40101f80, 0, 63, 800, 411, 3);

    static const char* const kSlots[5] = {
        SLOT(OnBimBtnClicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnOrchtnClicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnRingBtnClicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnSweetBtnClicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnTutBtnClicked(Item*, int32_t, int32_t, int32_t))
    };
    ItemContainer items;
    for (int i = 0; i < 5; ++i) {
        VSelectButtonCtrl* btn = ControlCreator::CreateSelectButton(kScreen, kRowTags[i], 22, 63 + i * 68, 758, 71, 1);
        m_rows[i] = btn;
        if (!btn) continue;
        btn->SetText(0, kRowStrs[i]);
        btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = btn->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kSlots[i]);
        AddChild(btn);
        items.push_back(btn);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40101f81, 22, 63, 758, 71, 3);
    if (cursor) {
        for (int i = 0; i < 5; ++i) {
            if (m_rows[i]) m_rows[i]->SetCursor(cursor);
        }
    }

    m_list = new StaticList(22, 63, 758, 411, items, 0, 0x40101f66, 0x40101f80, 68, -3);
    AddChild(m_list);

    const uint8_t cur = VBTProxy::Instance()->GetState().ringtone;
    m_ringtone_id = (cur >= 1 && cur <= 5) ? cur : 1;
    UpdateList();
}

// 0x000ed200 VPhoneSetupInternalRingTonePage::~VPhoneSetupInternalRingTonePage
VPhoneSetupInternalRingTonePage::~VPhoneSetupInternalRingTonePage() {}

// 0x000ed2a0 VPhoneSetupInternalRingTonePage::Start
void VPhoneSetupInternalRingTonePage::Start() {
    SetScreenId(kScreen);
    UpdateList();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Stock 0x000ed318 (VPhoneSetupInternalRingTonePage::End; no decompile export)
void VPhoneSetupInternalRingTonePage::Stop() {
    VBasePage::Stop();
}

// 0x000ed33c VPhoneSetupInternalRingTonePage::PopFront
void VPhoneSetupInternalRingTonePage::Resume() {
    VBasePage::Resume();
    if (m_list) m_list->TakeCursor();
}

// 0x000ed444 VPhoneSetupInternalRingTonePage::ReceiveMsg
void VPhoneSetupInternalRingTonePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        const uint8_t pwr = VPowerProxy::Instance()->GetPowerState();
        if (pwr == 3 || pwr == 6 || pwr == 0x0c) VDisplayProxy::Instance()->ForceShowScreen(0x63);
    } else if (msg.sub == 0x39) {
        const uint8_t cur = VBTProxy::Instance()->GetState().ringtone;
        if (cur >= 1 && cur <= 5) m_ringtone_id = cur;
        UpdateList();
    }
}

// Stock 0x000ed5e0 (VPhoneSetupInternalRingTonePage::RemoteKeyEvent; no decompile export)
void VPhoneSetupInternalRingTonePage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackBtnClicked(0, 0, 0, 0);
}

// 0x000ed378 VPhoneSetupInternalRingTonePage::UpdateList
void VPhoneSetupInternalRingTonePage::UpdateList() {
    for (int i = 0; i < 5; ++i) {
        if (m_rows[i]) m_rows[i]->SetSelectIndex((m_ringtone_id == static_cast<uint8_t>(i + 1)) ? 1 : 0);
    }
}

void VPhoneSetupInternalRingTonePage::SelectRingtone(uint8_t id) {
    m_ringtone_id = id;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x35, &id, 1));
    UpdateList();
}

// 0x000ed28c VPhoneSetupInternalRingTonePage::OnBackBtnClicked
void VPhoneSetupInternalRingTonePage::OnBackBtnClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x000ed5ac VPhoneSetupInternalRingTonePage::OnBimBtnClicked
void VPhoneSetupInternalRingTonePage::OnBimBtnClicked(Item*, int32_t, int32_t, int32_t) { SelectRingtone(1); }

// 0x000ed578 VPhoneSetupInternalRingTonePage::OnOrchtnClicked
void VPhoneSetupInternalRingTonePage::OnOrchtnClicked(Item*, int32_t, int32_t, int32_t) { SelectRingtone(2); }

// 0x000ed544 VPhoneSetupInternalRingTonePage::OnRingBtnClicked
void VPhoneSetupInternalRingTonePage::OnRingBtnClicked(Item*, int32_t, int32_t, int32_t) { SelectRingtone(3); }

// 0x000ed510 VPhoneSetupInternalRingTonePage::OnSweetBtnClicked
void VPhoneSetupInternalRingTonePage::OnSweetBtnClicked(Item*, int32_t, int32_t, int32_t) { SelectRingtone(4); }

// 0x000ed4dc VPhoneSetupInternalRingTonePage::OnTutBtnClicked
void VPhoneSetupInternalRingTonePage::OnTutBtnClicked(Item*, int32_t, int32_t, int32_t) { SelectRingtone(5); }
