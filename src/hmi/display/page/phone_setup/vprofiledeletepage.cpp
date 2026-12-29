// Stock source: display/page/phone_setup/vprofiledeletepage.cpp
#include "display/page/phone_setup/vprofiledeletepage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;

namespace {

const uint8_t kScreen = 0x68;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {0x42104bb0, 0x42104bb1, 0x42104bb2, 0x42104be0, 0x42104be1, 0x42104be2};
const uint32_t kRowTags[4] = {0x40102011, 0x40102018, 0x4010201f, 0x40102026};

} // namespace

// 0x0012b5f8 VProfileDelPage::IgdtKeyHandler
unsigned VProfileDelPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x0012c0c8 VProfileDelPage::VProfileDelPage
VProfileDelPage::VProfileDelPage() : m_del_index(-1), m_list(0) {
    for (int i = 0; i < 4; ++i) m_rows[i] = 0;
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40102009, 0, 61, 800, 12, 1);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40102003, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }
    IgdtButton* del_all = ControlCreator::CreateButton(this, kScreen, 0x4010200a, 469, 1, 250, 61, 1);
    if (del_all) {
        del_all->SetText(0, 0x10a0d);
        if (IgdtTextItem* t = del_all->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(del_all, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnDelButton(Item*, int32_t, int32_t, int32_t)));
    }

    static const char* const kSlots[4] = {
        SLOT(OnItem0Button(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem1Button(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem2Button(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem3Button(Item*, int32_t, int32_t, int32_t))
    };
    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x4010202d, 22, 63, 758, 86, 1);
    ItemContainer items;
    for (int i = 0; i < 4; ++i) {
        IgdtButton* btn = ControlCreator::CreateButton(kScreen, kRowTags[i], 22, 63 + i * 83, 758, 86, 1);
        m_rows[i] = btn;
        if (!btn) continue;
        btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t0 = btn->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = btn->GetTextItem(1)) t1->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        if (cursor) btn->SetCursor(cursor);
        connect(btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kSlots[i]);
        AddChild(btn);
        items.push_back(btn);
    }

    m_list = new StaticList(22, 63, 758, 418, items, 0, 0x40102010, 0, 83, -3);
    AddChild(m_list);
}

// 0x0012b6d0 VProfileDelPage::~VProfileDelPage
VProfileDelPage::~VProfileDelPage() {}

// 0x0012c030 VProfileDelPage::Start
void VProfileDelPage::Start() {
    SetScreenId(kScreen);
    hmi_wrapper_igdt_set_text_id(0x6c2, 0x10a1c);
    UpdateListData();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Stock 0x0012b7b4 (VProfileDelPage::End; no decompile export)
void VProfileDelPage::Stop() {
    VBasePage::Stop();
}

// Stock 0x0012b7bc (VProfileDelPage::PopFront; no decompile export)
void VProfileDelPage::Resume() {
    VBasePage::Resume();
    UpdateListData();
    if (m_list) m_list->TakeCursor();
}

// 0x0012bf10 VProfileDelPage::ReceiveMsg
void VProfileDelPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        const uint8_t pwr = VPowerProxy::Instance()->GetPowerState();
        if (pwr == 3 || pwr == 6 || pwr == 0x0c) VDisplayProxy::Instance()->ForceShowScreen(0x63);
    } else if (msg.sub == 0x3b) {
        UpdateListData();
        if (m_profiles.empty()) VDisplayProxy::Instance()->RemovePage(kScreen);
    }
}

// Stock 0x0012b920 (VProfileDelPage::RemoteKeyEvent; no decompile export)
void VProfileDelPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x0012b948 VProfileDelPage::UpdateListData
void VProfileDelPage::UpdateListData() {
    m_profiles = VBTProxy::Instance()->GetState().other_profiles;
    if (m_profiles.size() > 4) m_profiles.resize(4);
    for (int i = 0; i < 4; ++i) {
        if (static_cast<size_t>(i) < m_profiles.size()) {
            if (m_list) m_list->RestoreItem(i, true);
            if (m_rows[i]) {
                m_rows[i]->SetText(0, m_profiles[static_cast<size_t>(i)].name.c_str());
                m_rows[i]->SetText(1, "");
            }
        } else if (m_list) {
            m_list->RemoveItem(i, true);
        }
    }
}

// 0x0012b6ac VProfileDelPage::GetDeleteProfileIndex
int VProfileDelPage::GetDeleteProfileIndex() const {
    return (m_del_index >= 0 && m_del_index < 0x1e) ? m_del_index : 0xff;
}

void VProfileDelPage::DeleteProfile(int idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= m_profiles.size()) return;
    m_del_index = idx;
    VDisplayProxy::Instance()->ShowPopPage(0x2d);
}

// 0x0012b8c0 VProfileDelPage::OnBackButton
void VProfileDelPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0012b8d4 VProfileDelPage::OnDelButton
void VProfileDelPage::OnDelButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->ShowPopPage(0x2e);
}

void VProfileDelPage::OnItem0Button(Item*, int32_t, int32_t, int32_t) { DeleteProfile(0); }
void VProfileDelPage::OnItem1Button(Item*, int32_t, int32_t, int32_t) { DeleteProfile(1); }
void VProfileDelPage::OnItem2Button(Item*, int32_t, int32_t, int32_t) { DeleteProfile(2); }
void VProfileDelPage::OnItem3Button(Item*, int32_t, int32_t, int32_t) { DeleteProfile(3); }
