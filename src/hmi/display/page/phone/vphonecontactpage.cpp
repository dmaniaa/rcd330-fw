// Stock source: display/page/phone/vphonecontactpage.cpp
#include "display/page/phone/vphonecontactpage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vphonecontactlistbuttonctrl.h"
#include "display/controls/controlparts/vphonecontactlistctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Scrollbar;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VPhoneContactListCtrl;

namespace {

const uint8_t kScreen = 0x60;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;

} // namespace

// 0x000f6340 VPhoneContactPage::IgdtKeyHandler
unsigned VPhoneContactPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x000fa0e8 VPhoneContactPage::VPhoneContactPage
VPhoneContactPage::VPhoneContactPage()
    : m_fav_mode(VPhoneData::Instance()->IsFavoriteEditMode()),
      m_search_active(false),
      m_btn_search(0),
      m_btn_reset_search(0),
      m_list(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x421046e5, tint);
    hmi_wrapper_igdt_set_color(0x421046e6, tint);
    hmi_wrapper_igdt_set_color(0x421046e7, tint);
    for (uint32_t t = 0x421043db; t <= 0x421043e3; ++t) hmi_wrapper_igdt_set_color(t, tint);
    hmi_wrapper_igdt_set_color(0x421046e2, tint);
    hmi_wrapper_igdt_set_color(0x421046e3, tint);
    hmi_wrapper_igdt_set_color(0x421046e4, tint);

    IgdtTextItem* title = new IgdtTextItem(0x633);
    title->SetText(m_fav_mode ? 0x10caeu : 0xee6eu);
    AddChild(title);

    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0x10001d, 0, 0x10001d, 0x1000ab4, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(back);

    m_btn_search = ControlCreator::CreateButton(this, kScreen, 0x40101e22, 629, 1, 90, 61, 1);
    if (m_btn_search) {
        connect(m_btn_search, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnSearchClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_reset_search = ControlCreator::CreateButton(this, kScreen, 0x40101e28, 629, 1, 90, 61, 1);
    if (m_btn_reset_search) {
        connect(m_btn_reset_search, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnResetSearchClicked(Item*, int32_t, int32_t, int32_t)));
    }

    ControlCreator::CreateComposite(this, kScreen, 0x40101e21, 0, 61, 800, 12, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x40101e1f, 0, 63, 800, 418, 3);
    Scrollbar* sb = Scrollbar::CreateDefault();

    hmi_wrapper_igdt_set_branch(0x100097d, m_fav_mode ? 1 : 0);
    hmi_wrapper_igdt_set_branch(0x1000aaf, 0);

    if (m_fav_mode) {
        IgdtButton* call_btn = ControlCreator::CreateButton(this, kScreen, 0x40101d07, 22, 63, 343, 86, 1);
        if (call_btn) {
            call_btn->SetText(0, 0xf7f8);
            call_btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
            connect(call_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                    SLOT(OnBtnCallStackClicked(Item*, int32_t, int32_t, int32_t)));
        }
        IgdtButton* new_btn = ControlCreator::CreateButton(this, kScreen, 0x40101d0c, 365, 63, 342, 86, 1);
        if (new_btn) {
            new_btn->SetText(0, 0xf807);
            new_btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
            connect(new_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                    SLOT(OnBtnNewNumberClicked(Item*, int32_t, int32_t, int32_t)));
        }
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, m_fav_mode ? 0x40101e20 : 0x40101d05,
                                                            22, 63, 758, 85, 3);
    ItemContainer rows;
    const int32_t pitch = m_fav_mode ? 83 : 82;
    const uint32_t base_row_tag = m_fav_mode ? 0x40101d11u : 0x40101acau;
    const uint32_t row_stride = m_fav_mode ? 0x12u : 0x26u;
    for (uint32_t i = 0; i < 15; ++i) {
        IgdtButton* row = ControlCreator::CreateButton(kScreen, base_row_tag + i * row_stride, 22,
                                                       63 + static_cast<int32_t>(i) * pitch, 685, 85, 1);
        if (!row) continue;
        row->SetTextColor(m_fav_mode ? kTextColorNormal : 0xffffffffu, m_fav_mode ? kTextColorDisabled : 0x73737373u);
        if (IgdtTextItem* t0 = row->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = row->GetTextItem(1)) t1->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        if (cursor) row->SetCursor(cursor);
        rows.push_back(row);
    }
    if (!rows.empty()) {
        StaticList* pool = new StaticList(22, 63, 758, m_fav_mode ? 418 : 413, rows, sb,
                                          m_fav_mode ? 0x40101d06 : 0x40101ac8, 0, pitch, -3, true);
        m_list = new VPhoneContactListCtrl(pool, this, m_fav_mode ? 1 : 0);
        connect(m_list, SIGNAL(SigItemClicked(Item*, int32_t, int32_t)), this,
                SLOT(OnItemClicked(Item*, int32_t, int32_t)));
        AddChild(m_list);
    }
}

// 0x000f7778 VPhoneContactPage::~VPhoneContactPage
VPhoneContactPage::~VPhoneContactPage() {}

// 0x000f9548 VPhoneContactPage::Start
void VPhoneContactPage::Start() {
    SetScreenId(kScreen);
    UpdateDisplay();
    if (m_list) m_list->CaptureCursor();
    VBasePage::Start();
}

// 0x000f8278 VPhoneContactPage::End
void VPhoneContactPage::Stop() {
    if (m_list) m_list->FoldItem();
    m_search_active = false;
    VBasePage::Stop();
}

// 0x000f92e0 VPhoneContactPage::PopFront
void VPhoneContactPage::Resume() {
    VBasePage::Resume();
    UpdateDisplay();
    if (m_list) m_list->CaptureCursor();
}

// 0x000f82b8 VPhoneContactPage::ReceiveMsg
void VPhoneContactPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    } else if (msg.sub == 0x20 || msg.sub == 0x49) {
        UpdateDisplay();
    }
}

// Stock 0x000f9644 (VPhoneContactPage::RemoteKeyEvent; no decompile export)
void VPhoneContactPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBtnBackClicked(0, 0, 0, 0);
}

// 0x000f7bac VPhoneContactPage::RREUpHandler
void VPhoneContactPage::RREUpHandler() {
    if (m_list) m_list->RREUpHandler();
}

// 0x000f7ea0 VPhoneContactPage::RREDnHandler
void VPhoneContactPage::RREDnHandler() {
    if (m_list) m_list->RREDnHandler();
}

// 0x000f8074 VPhoneContactPage::RREPushHandler
void VPhoneContactPage::RREPushHandler(int state) {
    if (m_list) m_list->RREPushHandler(state);
}

// 0x000f6460 VPhoneContactPage::GetListCount
int32_t VPhoneContactPage::GetItemCount() {
    return static_cast<int32_t>(m_contacts.size());
}

// 0x000f9690 VPhoneContactPage::BindDataToItem
void VPhoneContactPage::BindDataToItem(int32_t index, Item* item) {
    IgdtButton* btn = dynamic_cast<IgdtButton*>(item);
    if (!btn || index < 0 || static_cast<size_t>(index) >= m_contacts.size()) return;
    const BtContact& c = m_contacts[static_cast<size_t>(index)];
    btn->SetText(0, c.name.c_str());
    if (c.numbers.size() > 1) btn->SetText(1, 0xf3eb);
    else if (!c.numbers.empty()) btn->SetText(1, c.numbers[0].c_str());
    else btn->SetText(1, "");
}

// 0x000f8ec4 VPhoneContactPage::UpdateDisplay
void VPhoneContactPage::UpdateDisplay() {
    m_contacts = VBTProxy::Instance()->GetState().contacts;
    hmi_wrapper_igdt_set_branch(0x1000aaf, m_search_active ? 1 : 0);
    if (m_btn_search) m_btn_search->SetState(m_contacts.empty() ? 2 : 0);
    if (m_list) m_list->UpdateList();
}

// 0x000f6490 VPhoneContactPage::OnBtnBackClicked
void VPhoneContactPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x000f64cc VPhoneContactPage::OnBtnSearchClicked
void VPhoneContactPage::OnBtnSearchClicked(Item*, int32_t, int32_t, int32_t) {
    VPhoneData::Instance()->SetSpellerMode(0, 3);
    VDisplayProxy::Instance()->PushPage(0xf5);
}

// 0x000f915c VPhoneContactPage::OnBtnResetSearchClicked
void VPhoneContactPage::OnBtnResetSearchClicked(Item*, int32_t, int32_t, int32_t) {
    m_search_active = false;
    UpdateDisplay();
}

// 0x000f6530 VPhoneContactPage::OnBtnCallStackClicked
void VPhoneContactPage::OnBtnCallStackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(VPhoneData::Instance()->GetPhoneCallstackPageId());
}

// 0x000f6638 VPhoneContactPage::OnBtnNewNumberClicked
void VPhoneContactPage::OnBtnNewNumberClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x06);
}

// 0x000f73a4 VPhoneContactPage::OnItemClicked
void VPhoneContactPage::OnItemClicked(Item*, int32_t index, int32_t) {
    if (index < 0 || static_cast<size_t>(index) >= m_contacts.size()) return;
    const BtContact& c = m_contacts[static_cast<size_t>(index)];
    const std::string num = c.numbers.empty() ? std::string() : c.numbers[0];
    if (m_fav_mode) {
        VBTProxy::Instance()->SendCommand(
            BtAddFavoriteCommand(static_cast<uint8_t>(VPhoneData::Instance()->GetFavoriteSlot()), c.name, num));
        VPhoneData::Instance()->SetFavoriteEditMode(false, 0);
        VDisplayProxy::Instance()->RemovePage(kScreen);
        return;
    }
    if (!num.empty()) {
        VBTProxy::Instance()->SendCommand(BtDialCommand(num));
    } else {
        VPhoneData::Instance()->SetUnknownNumFlag(true);
        VBTProxy::Instance()->SetDialFailedStatus(3);
        VDisplayProxy::Instance()->ShowPopPage(0x27);
    }
}
