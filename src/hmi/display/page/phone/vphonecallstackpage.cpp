// Stock source: display/page/phone/vphonecallstackpage.cpp
#include "display/page/phone/vphonecallstackpage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/dynamiclist.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::DynamicList;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ImageItemContainer;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Scrollbar;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::TextItemContainer;
using STDPlusLogicalControlLibrary::VCallStackListButton;
using STDPlusLogicalControlLibrary::VDropdownCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0x5e;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kFilterStrs[4] = {0xec71, 0xec4b, 0xec1e, 0xebee};
const uint32_t kDdTags[4] = {0x40101ab3, 0x40101ab8, 0x40101abd, 0x40101ac2};
const uint32_t kDdDivs[3] = {0x40101ab7, 0x40101abc, 0x40101ac1};

} // namespace

// 0x000ff144 VPhoneCallStackPage::IgdtKeyHandler
unsigned VPhoneCallStackPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x0010a810 VPhoneCallStackPage::VPhoneCallStackPage
VPhoneCallStackPage::VPhoneCallStackPage()
    : m_fav_mode(VPhoneData::Instance()->IsFavoriteEditMode()), m_btn_header(0), m_dropdown(0), m_list(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x42103dfa, tint);
    hmi_wrapper_igdt_set_color(0x42103dfb, tint);
    hmi_wrapper_igdt_set_color(0x42103dfc, tint);
    for (uint32_t t = 0x42103e2c; t <= 0x42103e34; ++t) hmi_wrapper_igdt_set_color(t, tint);
    for (uint32_t t = 0x42103c80; t <= 0x42103c88; ++t) hmi_wrapper_igdt_set_color(t, tint);
    hmi_wrapper_igdt_set_color(0x42103de2, tint);
    hmi_wrapper_igdt_set_color(0x42103de3, tint);
    hmi_wrapper_igdt_set_color(0x42103de4, tint);

    Scrollbar* sb = Scrollbar::CreateDefault();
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

    // Build 15 row pool (normal mode layout).
    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, m_fav_mode ? 0x40101a9f : 0x40101a16,
                                                            22, 63, 756, 85, 3);
    ItemContainer rows;
    const int32_t pitch = m_fav_mode ? 83 : 82;
    for (uint32_t i = 0; i < 15; ++i) {
        const int32_t y = 63 + static_cast<int32_t>(i) * pitch;
        CompositeBackground* bg = ControlCreator::CreateCompositeBackground(kScreen, 0x4010199f + i * 8, 22, y, 756, 85, 0);
        CompositeItem* div = ControlCreator::CreateComposite(kScreen, 0x401019a4 + i * 8, 22, y + 81, 756, 3, 1);
        TextItemContainer texts;
        IgdtTextItem* t0 = ControlCreator::CreateText(kScreen, 0x45100551 + i * 2);
        IgdtTextItem* t1 = ControlCreator::CreateText(kScreen, 0x45100552 + i * 2);
        if (t0) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (t1) t1->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        texts.push_back(t0);
        texts.push_back(t1);
        ImageItemContainer imgs;
        ImageItemContainer glows;
        imgs.push_back(ControlCreator::CreateImage(kScreen, 0x430001f6 + i * 4));
        imgs.push_back(ControlCreator::CreateImage(kScreen, 0x430001f7 + i * 4));
        glows.push_back(ControlCreator::CreateImage(kScreen, 0x430001f8 + i * 4));
        glows.push_back(ControlCreator::CreateImage(kScreen, 0x430001f9 + i * 4));
        VCallStackListButton* row = new VCallStackListButton(
            22, y, 756, 85, 0x4010199d + i * 8, 0x100092f + i * 2, 0x4010199e + i * 8, 0x1000930 + i * 2,
            bg, texts, imgs, glows, div, cursor, 16);
        row->SetTextColor(m_fav_mode ? kTextColorNormal : 0xffffffffu, m_fav_mode ? kTextColorDisabled : 0x73737373u);
        rows.push_back(row);
    }
    StaticList* pool = new StaticList(22, 63, 756, 413, rows, sb, m_fav_mode ? 0x40101a17 : 0x4010199c, 0, pitch, -3, true);
    m_list = new DynamicList(pool, this, 0);
    connect(m_list, SIGNAL(SigItemClicked(Item*, int32_t, int32_t)), this,
            SLOT(OnClickItem(Item*, int32_t, int32_t)));
    connect(m_list, SIGNAL(SigItemLongPress(Item*, int32_t)), this,
            SLOT(OnItemLongPress(Item*, int32_t)));
    AddChild(m_list);

    // Dropdown filter.
    ControlCreator::CreateComposite(this, kScreen, 0x40101ab0, 0, 0, 800, 480, 0);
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
}

// 0x000ff26c VPhoneCallStackPage::~VPhoneCallStackPage
VPhoneCallStackPage::~VPhoneCallStackPage() {}

// 0x000ff9e4 VPhoneCallStackPage::Start
void VPhoneCallStackPage::Start() {
    SetScreenId(kScreen);
    VBasePage::Start();
    hmi_wrapper_igdt_set_text_id(0x576, 0xecbc);
    RefreshList();
}

// Stock 0x000ffab8 (VPhoneCallStackPage::End; no decompile export)
void VPhoneCallStackPage::Stop() {
    VBasePage::Stop();
}

// 0x000ffad4 VPhoneCallStackPage::PopFront
void VPhoneCallStackPage::Resume() {
    VBasePage::Resume();
    RefreshList();
    if (m_dropdown && !m_dropdown->IsVisible() && m_list) m_list->CaptureCursor();
}

// Stock 0x000ffbec (VPhoneCallStackPage::ReceiveMsg; no decompile export)
void VPhoneCallStackPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    } else if (msg.sub == 0x21 || msg.sub == 0x57) {
        RefreshList();
    }
}

// Stock 0x001031a0 (VPhoneCallStackPage::RemoteKeyEvent; no decompile export)
void VPhoneCallStackPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x001031c8 VPhoneCallStackPage::OnVisibilityChanged
void VPhoneCallStackPage::OnVisibilityChanged(Item* item) {
    if (m_dropdown && item == m_dropdown && m_dropdown->IsVisible()) {
        if (m_dropdown->GetList()) m_dropdown->GetList()->TakeCursor();
    } else if (m_list) {
        m_list->CaptureCursor();
    }
}

void VPhoneCallStackPage::RefreshList() {
    m_entries = VBTProxy::Instance()->GetState().recent;
    const int filter = VPhoneData::Instance()->GetCallStackFilter();
    const int idx = (filter >= 1 && filter <= 4) ? (4 - filter) : 0;
    if (m_btn_header) m_btn_header->SetText(0, kFilterStrs[idx]);
    if (m_entries.empty()) {
        hmi_wrapper_igdt_set_branch(0x100092e, 2);
        hmi_wrapper_igdt_set_text_id(0x575, 0xece5);
    } else {
        hmi_wrapper_igdt_set_branch(0x100092e, m_fav_mode ? 1 : 0);
    }
    if (m_list) m_list->UpdateList();
}

// Stock 0x000ffd18 (VPhoneCallStackPage::GetListCount; no decompile export)
int32_t VPhoneCallStackPage::GetItemCount() {
    return static_cast<int32_t>(m_entries.size());
}

// 0x00102c68 VPhoneCallStackPage::BindDataToItem
void VPhoneCallStackPage::BindDataToItem(int32_t index, Item* item) {
    VCallStackListButton* row = dynamic_cast<VCallStackListButton*>(item);
    if (!row || index < 0 || static_cast<size_t>(index) >= m_entries.size()) return;
    const BtContact& entry = m_entries[static_cast<size_t>(index)];
    const std::string& num = entry.numbers.empty() ? std::string() : entry.numbers[0];
    row->SetText(0, !entry.name.empty() ? entry.name.c_str() : num.c_str());
    row->SetText(1, num.c_str());
}

// 0x000ffd24 VPhoneCallStackPage::OnItemClicked
void VPhoneCallStackPage::OnClickItem(Item*, int32_t index, int32_t) {
    if (index < 0 || static_cast<size_t>(index) >= m_entries.size()) return;
    const BtContact& entry = m_entries[static_cast<size_t>(index)];
    const std::string number = entry.numbers.empty() ? entry.name : entry.numbers[0];
    if (m_fav_mode) {
        VBTProxy::Instance()->SendCommand(
            BtAddFavoriteCommand(static_cast<uint8_t>(VPhoneData::Instance()->GetFavoriteSlot()), entry.name, number));
        VPhoneData::Instance()->SetFavoriteEditMode(false, 0);
        VDisplayProxy::Instance()->RemovePage(kScreen);
        VDisplayProxy::Instance()->RemovePage(0x60);
        return;
    }
    if (!number.empty()) VBTProxy::Instance()->SendCommand(BtDialCommand(number));
}

// 0x000fff8c VPhoneCallStackPage::OnItemLongPress
void VPhoneCallStackPage::OnItemLongPress(Item*, int32_t index) {
    if (m_fav_mode || index < 0 || static_cast<size_t>(index) >= m_entries.size()) return;
    VDisplayProxy::Instance()->PushPage(0x06);
}

// 0x00102ee4 VPhoneCallStackPage::DropDownItemClicked
void VPhoneCallStackPage::DropDownItemClicked(int idx) {
    VPhoneData::Instance()->SetCallStackFilter(static_cast<uint8_t>(4 - idx));
    if (m_btn_header) m_btn_header->SetText(0, kFilterStrs[idx]);
    if (m_dropdown) {
        m_dropdown->SetActive(idx);
        m_dropdown->ShowDropDown(false, 0, true);
    }
    VBTProxy::Instance()->SendCommand(BtHistoryCommand(static_cast<uint8_t>(4 - idx), 0, 7));
    RefreshList();
}

// 0x001000b4 VPhoneCallStackPage::OnHeaderButton
void VPhoneCallStackPage::OnHeaderButton(Item*, int32_t, int32_t, int32_t) {
    if (!m_dropdown) return;
    const int filter = VPhoneData::Instance()->GetCallStackFilter();
    const int idx = (filter >= 1 && filter <= 4) ? (4 - filter) : 0;
    m_dropdown->SetActive(idx);
    m_dropdown->ShowDropDown(!m_dropdown->IsVisible(), 0, true);
}

// 0x0010015c VPhoneCallStackPage::OnBackButton
void VPhoneCallStackPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

void VPhoneCallStackPage::OnDropDownBtn1(Item*, int32_t, int32_t, int32_t) { DropDownItemClicked(0); }
void VPhoneCallStackPage::OnDropDownBtn2(Item*, int32_t, int32_t, int32_t) { DropDownItemClicked(1); }
void VPhoneCallStackPage::OnDropDownBtn3(Item*, int32_t, int32_t, int32_t) { DropDownItemClicked(2); }
void VPhoneCallStackPage::OnDropDownBtn4(Item*, int32_t, int32_t, int32_t) { DropDownItemClicked(3); }
