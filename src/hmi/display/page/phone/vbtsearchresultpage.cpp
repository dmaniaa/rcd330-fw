// Stock source: display/page/phone/vbtsearchresultpage.cpp
#include "display/page/phone/vbtsearchresultpage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/dynamiclist.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/controls/controlparts/vsearchresultbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::DynamicList;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ImageItemContainer;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Scrollbar;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::TextItemContainer;
using STDPlusLogicalControlLibrary::VCallStackListButton;
using STDPlusLogicalControlLibrary::VDynamicItem;
using STDPlusLogicalControlLibrary::VSearchResultButtonCtrl;

namespace {

const uint8_t kScreen = 0x07;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;

} // namespace

// 0x00094710 VBtSearchResultPage::IgdtKeyHandler
unsigned VBtSearchResultPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x00096ddc VBtSearchResultPage::VBtSearchResultPage
VBtSearchResultPage::VBtSearchResultPage()
    : m_searching(false), m_state_mode(2), m_loading(0), m_headline_dyn(0), m_state_dyn(0), m_btn_search(0), m_list(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x4210063a, tint);
    hmi_wrapper_igdt_set_color(0x4210063b, tint);
    hmi_wrapper_igdt_set_color(0x4210063c, tint);
    for (uint32_t t = 0x4210061c; t <= 0x42100627; ++t) hmi_wrapper_igdt_set_color(t, tint);
    for (uint32_t i = 0; i < 18; ++i) {
        hmi_wrapper_igdt_set_color(0x421003fe + i * 0x1b, tint);
        hmi_wrapper_igdt_set_color(0x42100400 + i * 0x1b, tint);
    }
    for (uint32_t t = 0x421005da; t <= 0x421005e2; ++t) hmi_wrapper_igdt_set_color(t, tint);

    connect(&m_timer, SIGNAL(timeout()), this, SLOT(OnLoadingTimeOut()));

    Scrollbar* sb = Scrollbar::CreateDefault();
    ControlCreator::CreateComposite(this, kScreen, 0x40100368, 0, 61, 800, 12, 1);

    m_loading = new VLoadingCtrl(12, 1000, 0x4010035b, 0x30001bf);
    AddChild(m_loading);

    m_headline_dyn = new VDynamicItem(0, 0, 0, 0, 0x1000101, 0x4100001e, 1);
    AddChild(m_headline_dyn);

    m_state_dyn = ControlCreator::CreateDynamicItem(this, kScreen, 0x100009d);

    ControlCreator::CreateComposite(this, kScreen, 0x40100345, 2, 63, 798, 347, 3);
    ControlCreator::CreateComposite(this, kScreen, 0x4010034c, 2, 63, 798, 347, 3);
    ControlCreator::CreateComposite(this, kScreen, 0x40100353, 2, 63, 798, 347, 3);

    IgdtButton* proc1 = ControlCreator::CreateButton(this, kScreen, 0x40100346, 22, 403, 758, 71, 1);
    if (proc1) {
        proc1->SetText(0, 0xace);
        proc1->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = proc1->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(proc1, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnProCeedButton(Item*, int32_t, int32_t, int32_t)));
    }
    IgdtButton* proc2 = ControlCreator::CreateButton(this, kScreen, 0x4010034d, 22, 403, 758, 71, 1);
    if (proc2) {
        proc2->SetText(0, 0xace);
        proc2->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = proc2->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(proc2, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnProCeedButton(Item*, int32_t, int32_t, int32_t)));
    }
    IgdtButton* fail_btn = ControlCreator::CreateButton(this, kScreen, 0x40100354, 22, 403, 758, 71, 1);
    if (fail_btn) {
        fail_btn->SetText(0, 0xaaf);
        fail_btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (IgdtTextItem* t = fail_btn->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(fail_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnProCeedFailButton(Item*, int32_t, int32_t, int32_t)));
    }

    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x4010035c, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_search = ControlCreator::CreateButton(this, kScreen, 0x40100362, 629, 1, 90, 61, 1);
    if (m_btn_search) {
        connect(m_btn_search, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnSearchButton(Item*, int32_t, int32_t, int32_t)));
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40100342, 22, 63, 756, 71, 3);
    ItemContainer rows;
    for (uint32_t i = 0; i < 18; ++i) {
        const int32_t y = 63 + static_cast<int32_t>(i) * 68;
        CompositeBackground* bg = ControlCreator::CreateCompositeBackground(kScreen, 0x40100248 + i * 0x0e, 22, y, 756, 71, 1);
        TextItemContainer texts;
        if (IgdtTextItem* txt = ControlCreator::CreateText(kScreen, 0x4510008e + i * 2)) {
            txt->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            texts.push_back(txt);
        }
        ImageItemContainer imgs;
        ImageItemContainer glows;
        imgs.push_back(ControlCreator::CreateImage(kScreen, 0x430000aa + i * 4));
        imgs.push_back(ControlCreator::CreateImage(kScreen, 0x430000ab + i * 4));
        glows.push_back(ControlCreator::CreateImage(kScreen, 0x430000ac + i * 4));
        glows.push_back(ControlCreator::CreateImage(kScreen, 0x430000ad + i * 4));
        VCallStackListButton* dev_btn = new VCallStackListButton(
            22, y, 756, 71, 0x40100246 + i * 0x0e, 0x0100009f + i * 5, 0x40100247 + i * 0x0e, 0x010000a0 + i * 5,
            bg, texts, imgs, glows, 0, cursor, 16);
        dev_btn->SetTextColor(kTextColorNormal, kTextColorDisabled);

        IgdtButton* help_btn = ControlCreator::CreateButton(kScreen, 0x4010024f + i * 0x0e, 22, y, 756, 71, 1);
        if (help_btn) {
            help_btn->SetText(0, 0x1063);
            help_btn->SetTextColor(kTextColorNormal, kTextColorDisabled);
            if (IgdtTextItem* ht = help_btn->GetTextItem(0)) ht->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }

        VSearchResultButtonCtrl* row = new VSearchResultButtonCtrl(
            22, y, 756, 71, dev_btn, help_btn, imgs, glows, 0x0100009e + i * 5, 0x4100000b + i);
        row->SetCursor(cursor);
        rows.push_back(row);
    }

    StaticList* pool = new StaticList(22, 63, 756, 411, rows, sb, 0x40100245, 0, 68, -3, true);
    m_list = new DynamicList(pool, this, 0);
    connect(m_list, SIGNAL(SigItemClicked(Item*, int32_t, int32_t)), this,
            SLOT(OnItemClicked(Item*, int32_t, int32_t)));
    AddChild(m_list);
}

// 0x00095400 VBtSearchResultPage::~VBtSearchResultPage
VBtSearchResultPage::~VBtSearchResultPage() {}

// 0x000954c8 VBtSearchResultPage::Start
void VBtSearchResultPage::Start() {
    SetScreenId(kScreen);
    for (uint32_t t = 0x451000b2; t <= 0x451000b7; ++t) hmi_wrapper_igdt_set_fg_color(t, kTextColorNormal);
    for (uint32_t t = 0x451000b9; t <= 0x451000be; ++t) hmi_wrapper_igdt_set_fg_color(t, kTextColorNormal);
    for (uint32_t t = 0x451000c0; t <= 0x451000c7; ++t) hmi_wrapper_igdt_set_fg_color(t, kTextColorNormal);
    StartSearching();
    VBasePage::Start();
}

// 0x000956e8 VBtSearchResultPage::End
void VBtSearchResultPage::Stop() {
    m_timer.stop();
    if (m_loading) m_loading->SetActive(false);
    if (VBTProxy::Instance()->IsBtSearching()) VBTProxy::Instance()->SendCommand(BtMakeCommand(4));
    VBasePage::Stop();
}

// 0x0009581c VBtSearchResultPage::PopFront
void VBtSearchResultPage::Resume() {
    VBasePage::Resume();
    UpdateListData();
}

// Stock 0x00095a60 (VBtSearchResultPage::ReceiveMsg; no decompile export)
void VBtSearchResultPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 2 || msg.sub == 6 || msg.sub == 7 || msg.sub == 8 || msg.sub == 0x4b) {
        UpdateListData();
    } else if (msg.sub == 3) {
        m_searching = false;
        UpdateListData();
        SearchingFinished();
    }
}

// Stock 0x0009654c (VBtSearchResultPage::RemoteKeyEvent; no decompile export)
void VBtSearchResultPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x00095d60 VBtSearchResultPage::RREUpHandler
void VBtSearchResultPage::RREUpHandler() {
    if (m_state_mode == 0 && m_list) m_list->RREUpHandler();
}

// 0x00095e18 VBtSearchResultPage::RREDnHandler
void VBtSearchResultPage::RREDnHandler() {
    if (m_state_mode == 0 && m_list) m_list->RREDnHandler();
}

// 0x00095ecc VBtSearchResultPage::RREPushHandler
void VBtSearchResultPage::RREPushHandler(int state) {
    if (m_state_mode == 0 && m_list) m_list->RREPushHandler(state);
}

// Stock 0x0009634c (VBtSearchResultPage::Size; no decompile export)
int32_t VBtSearchResultPage::GetItemCount() {
    return static_cast<int32_t>(m_devices.size()) + (!m_searching && !m_devices.empty() ? 1 : 0);
}

// 0x00096094 VBtSearchResultPage::BindDataToItem
void VBtSearchResultPage::BindDataToItem(int32_t index, Item* item) {
    VSearchResultButtonCtrl* row = dynamic_cast<VSearchResultButtonCtrl*>(item);
    if (!row || index < 0) return;
    if (static_cast<size_t>(index) < m_devices.size()) {
        const BtDevice& dev = m_devices[static_cast<size_t>(index)];
        row->SetButtonType(VSearchResultButtonCtrl::kBtnDevice);
        row->SetText(dev.name.c_str());
        row->SetImgIndex(VSearchResultButtonCtrl::kIconPhone, (dev.services & kBtProfileHfp) ? 0 : 2);
        row->SetImgIndex(VSearchResultButtonCtrl::kIconAudio, (dev.services & (kBtProfileA2dp | kBtProfileAvrcp)) ? 0 : 2);
        row->SetTextMaxWidthOffset();
    } else {
        row->SetButtonType(VSearchResultButtonCtrl::kBtnHelp);
        row->SetText(0x1063);
    }
}

// 0x000950b4 VBtSearchResultPage::StartSearching
void VBtSearchResultPage::StartSearching() {
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    hmi_wrapper_igdt_set_text_id(0x8b, 0xaa0);
    hmi_wrapper_igdt_set_text_id(0x8c, 0x1054);
    hmi_wrapper_igdt_set_text_id(0x74, 0xf05);
    hmi_wrapper_igdt_set_text_id(0x75, 0xf88);
    hmi_wrapper_igdt_set_text_id(0x76, 0xbd8);
    hmi_wrapper_igdt_set_text_id(0x77, 0xccf);
    if (lang != 1) hmi_wrapper_igdt_set_text_id(0x78, 0xdd5);
    hmi_wrapper_igdt_set_text_id(0x7b, 0x1022);
    hmi_wrapper_igdt_set_text_id(0x7d, 0xbd8);
    hmi_wrapper_igdt_set_text_id(0x7e, 0xccf);
    if (lang != 1) hmi_wrapper_igdt_set_text_id(0x7f, 0xdd5);
    hmi_wrapper_igdt_set_text_id(0x82, 0x1072);
    hmi_wrapper_igdt_set_text_id(0x84, 0x1116);
    hmi_wrapper_igdt_set_text_id(0x85, 0x120f);
    hmi_wrapper_igdt_set_text_id(0x86, 0x130c);
    hmi_wrapper_igdt_set_text_id(0x87, 0x13f8);
    if (lang == 0) {
        hmi_wrapper_igdt_set_text_id(0x88, 0x14c5);
        hmi_wrapper_igdt_set_text_id(0x89, 0x14f5);
    }

    m_searching = true;
    m_devices.clear();
    const bool audio_connected = VBTProxy::Instance()->IsA2dpConnected() != 0;
    m_state_mode = audio_connected ? 1 : 2;
    if (m_state_dyn) m_state_dyn->SetDynIndex(m_state_mode);
    if (m_headline_dyn) m_headline_dyn->SetDynIndex(1);
    if (m_loading) m_loading->SetActive(true);
    if (m_btn_search) m_btn_search->SetVisibility(false);
    VBTProxy::Instance()->StartSearch();
}

// 0x0009529c VBtSearchResultPage::SearchingFinished
void VBtSearchResultPage::SearchingFinished() {
    if (m_loading) m_loading->SetActive(false);
    if (m_headline_dyn) m_headline_dyn->SetDynIndex(0);
    if (m_btn_search) m_btn_search->SetVisibility(true);
    m_state_mode = m_devices.empty() ? 3 : 0;
    if (m_state_dyn) m_state_dyn->SetDynIndex(m_state_mode);
    if (m_state_mode == 0 && m_list) m_list->CaptureCursor();
}

// 0x000947c4 VBtSearchResultPage::UpdateListData
void VBtSearchResultPage::UpdateListData() {
    m_devices = VBTProxy::Instance()->GetState().discovered;
    if (m_list) m_list->UpdateList();
}

// 0x00096d70 VBtSearchResultPage::OnItemClicked
void VBtSearchResultPage::OnItemClicked(Item*, int32_t index, int32_t) {
    if (index < 0 || static_cast<size_t>(index) >= m_devices.size()) return;
    VBTProxy* bt = VBTProxy::Instance();
    if (bt->IsBtSearching()) bt->SendCommand(BtMakeCommand(4));
    const uint8_t idx = static_cast<uint8_t>(index);
    bt->SendCommand(BtMakeCommand(6, &idx, 1));
    bt->SendCommand(BtMakeCommand(7, &idx, 1));
    VPhoneData::Instance()->SetSelectedDeviceId(m_devices[static_cast<size_t>(index)].id);
}

// 0x00096354 VBtSearchResultPage::OnBackButton
void VBtSearchResultPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x000963e0 VBtSearchResultPage::OnSearchButton
void VBtSearchResultPage::OnSearchButton(Item*, int32_t, int32_t, int32_t) {
    StartSearching();
}

// 0x000963fc VBtSearchResultPage::OnLoadingTimeOut
void VBtSearchResultPage::OnLoadingTimeOut() {
    m_timer.stop();
    SearchingFinished();
}

// 0x0009652c VBtSearchResultPage::OnProCeedButton
void VBtSearchResultPage::OnProCeedButton(Item*, int32_t, int32_t, int32_t) {
    m_state_mode = 0;
    if (m_state_dyn) m_state_dyn->SetDynIndex(0);
    if (m_list) m_list->CaptureCursor();
}

// 0x00096538 VBtSearchResultPage::OnProCeedFailButton
void VBtSearchResultPage::OnProCeedFailButton(Item*, int32_t, int32_t, int32_t) {
    StartSearching();
}
