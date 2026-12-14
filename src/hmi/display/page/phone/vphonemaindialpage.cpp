// Stock source: display/page/phone/vphonemaindialpage.cpp
#include "display/page/phone/vphonemaindialpage.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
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
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vigdteditfieldctrl.h"
#include "display/controls/controlparts/vkeypadctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::DynamicList;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Scrollbar;
using STDPlusLogicalControlLibrary::Slider;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VDynamicItem;
using STDPlusLogicalControlLibrary::VIgdtEditFieldCtrl;
using STDPlusLogicalControlLibrary::VKeyPadCtrl;

namespace {

const uint8_t kScreen = 0x06;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kKeyTags[12] = {
    0x401001ff, 0x40100205, 0x40100208,
    0x4010020b, 0x4010020e, 0x40100211,
    0x40100214, 0x40100217, 0x4010021a,
    0x4010021d, 0x40100220, 0x40100223
};

const char* const kKeyLabels[12] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#"
};

// 0x0008d858 VPhoneMainDialPage::CreateScrollbar (name ours)
Scrollbar* CreateDialScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1000098, 0, 0x1000098, 0x1000098, 0, no_text, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1000099, 0, 0x1000099, 0x1000099, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100000a, 0, 0x4100000a, 0x100009a, 0, no_text, 0,
                                      0x4100000a);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x421003d7, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x421003d8, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x421003d9, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x4010023d, 0,
                                            static_cast<ButtonBackground*>(track), no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x4010023c, 0x4010023c, up, down, indicator, background, 0, 100, 6);
}

} // namespace

// 0x0008affc VPhoneMainDialPage::IgdtKeyHandler
unsigned VPhoneMainDialPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x0008dc7c VPhoneMainDialPage::VPhoneMainDialPage
VPhoneMainDialPage::VPhoneMainDialPage()
    : m_edit(0), m_keypad(0), m_btn_dial(0), m_match_list(0), m_mailbox_list(0) {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const uint32_t tint = PhoneThemeTint();
    for (uint32_t t = 0x42100341; t <= 0x42100349; ++t) hmi_wrapper_igdt_set_color(t, tint);
    for (uint32_t t = 0x42100355; t <= 0x42100357; ++t) hmi_wrapper_igdt_set_color(t, tint);
    if (region == 2) {
        for (uint32_t t = 0x421003eb; t <= 0x421003f3; ++t) hmi_wrapper_igdt_set_color(t, tint);
    }

    IgdtTextItem* title = new IgdtTextItem(0x41);
    title->SetText(0x10172);
    AddChild(title);
    ControlCreator::CreateComposite(this, kScreen, 0x401001f1, 0, 61, 800, 12, 1);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x401001eb, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    }

    // Edit field & backspace.
    ControlCreator::CreateComposite(this, kScreen, 0x401001f2, 22, 70, 319, 70, 3);
    IgdtTextItem* edit_txt = ControlCreator::CreateText(kScreen, 0x45100080);
    VDynamicItem* edit_cur = ControlCreator::CreateDynamicItem(kScreen, 0x430000a9);
    m_edit = new VIgdtEditFieldCtrl(edit_txt, 0x42, edit_cur, 30);
    connect(m_edit, SIGNAL(SigString(QString)), this, SLOT(OnString(QString)));
    connect(m_edit, SIGNAL(SigKeyChar(uint32_t)), this, SLOT(OnKeyChar(uint32_t)));
    AddChild(m_edit);

    IgdtButton* sub_arrow =
        new IgdtButton(0x16, 0x46, 0x13f, 0x46, 0x401001f3, 0x1000070, 0x100036, 0x1000071, 0,
                       static_cast<IgdtTextItem*>(0), 0, 0x401001f3);
    AddChild(sub_arrow);
    sub_arrow->SetVisibility(true);
    sub_arrow->SetState(2);

    IgdtButton* bs = ControlCreator::CreateButton(this, kScreen, 0x401001f4, 341, 70, 91, 70, 3);
    if (bs) {
        bs->SetState(2);
        connect(bs, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_edit,
                SLOT(OnBackSpaceClick(Item*, int32_t, int32_t, int32_t)));
        connect(bs, SIGNAL(SigLongPress(Item*, int32_t, int32_t)), m_edit,
                SLOT(OnBackSpaceLongPress(Item*, int32_t, int32_t)));
    }

    // 3x4 keypad grid.
    ItemContainer keys;
    for (int i = 0; i < 12; ++i) {
        const uint32_t tag = (i == 0 && region != 2) ? 0x40100202u : kKeyTags[i];
        const int32_t x = 22 + (i % 3) * 105;
        const int32_t y = 139 + (i / 3) * 88;
        IgdtButton* key = ControlCreator::CreateButton(kScreen, tag, x, y, 105, 88, 0);
        if (key) {
            key->SetText(0, kKeyLabels[i]);
            if (IgdtTextItem* t = key->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            keys.push_back(key);
        }
    }
    m_keypad = new VKeyPadCtrl(keys, VKeyPadCtrl::kTypeDialer, 0, 0);
    connect(m_keypad, SIGNAL(SigKeyClicked(uint32_t)), m_edit, SLOT(OnKeyClicked(uint32_t)));
    AddChild(m_keypad);

    // Cyrillic legend states for Russian in Region 2.
    const uint16_t ru = (region == 2 && VDisplayProxy::Instance()->GetLanguage() == 3) ? 1 : 0;
    for (uint32_t st = 0x30000f1; st <= 0x3000100; ++st) hmi_wrapper_igdt_set_state(st, ru);

    m_btn_dial = ControlCreator::CreateButton(this, kScreen, 0x40100229, 348, 302, 90, 179, 3);
    if (m_btn_dial) {
        connect(m_btn_dial, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnDialClicked(Item*, int32_t, int32_t, int32_t)));
    }
    IgdtButton* voice = ControlCreator::CreateButton(this, kScreen, 0x40100226, 348, 139, 90, 88, 0);
    if (voice) {
        voice->SetState(2);
        connect(voice, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnVoiceClicked(Item*, int32_t, int32_t, int32_t)));
    }

    // Stock keypad grid dividers (0x8dc7c lines 857..947).
    ControlCreator::CreateComposite(this, kScreen, 0x4010022c, 0x7b, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x4010022d, 0xe1, 0x8d, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x4010022e, 0x7b, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x4010022f, 0xe1, 0xe2, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100230, 0x7b, 0x14b, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100231, 0xe1, 0x14b, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100232, 0x7b, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100233, 0xe1, 0x18c, 3, 0x53, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100234, 8, 0x3c, 3, 0x1a8, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100235, 0x1b9, 0x3c, 3, 0x1a8, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100236, 0x153, 0x88, 3, 0x15c, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40100237, 0x1b, 0xdf, 299, 3, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x40100238, 0x1b, 0x134, 299, 3, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x40100239, 0x1b, 0x189, 299, 3, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x4010023a, 0x164, 0xdf, 0x4a, 3, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x4010023b, 0x164, 0x134, 0x4a, 3, 1);

    // Matched contacts list.
    Scrollbar* sb = CreateDialScrollbar();
    if (sb) AddChild(sb);
    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x401001ea, 459, 63, 319, 82, 3);
    if (cursor) cursor->SetVisibility(false);
    ItemContainer rows;
    for (uint32_t i = 0; i < 15; ++i) {
        IgdtButton* row = ControlCreator::CreateButton(kScreen, 0x40100190 + i * 6, 459, 63 + static_cast<int32_t>(i) * 82, 319, 82, 1);
        if (!row) continue;
        row->SetTextColor(kTextColorNormal, kTextColorDisabled);
        if (cursor) row->SetCursor(cursor);
        rows.push_back(row);
    }
    StaticList* pool = new StaticList(459, 63, 319, 413, rows, sb, 0x4010018f, 0, 82, -3, true);
    m_match_list = new DynamicList(pool, this, 0);
    connect(m_match_list, SIGNAL(SigItemClicked(Item*, int32_t, int32_t)), this,
            SLOT(OnItemClicked(Item*, int32_t, int32_t)));
    AddChild(m_match_list);

    // Region 2 mailbox button.
    hmi_wrapper_igdt_set_branch(0x1000079, region == 2 ? 0 : 1);
    IgdtButton* mb = ControlCreator::CreateButton(kScreen, 0x4010023f, 0x1cb, 0x3f, 0x13f, 0x47, 0);
    if (mb) {
        mb->SetText(0, 0xf912);
        if (IgdtTextItem* t = mb->GetTextItem(0)) t->SetGlowIds(0x421003dc, 0x421003dd, 0x421003de);
        ControlCreator::CreateComposite(this, kScreen, 0x40100242, 0x1cb, 0x82, 0x13f, 3, 1);
        connect(mb, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnMailboxClicked(Item*, int32_t, int32_t, int32_t)));
        ItemContainer mb_items;
        mb_items.push_back(mb);
        CompositeItem* mb_cur = ControlCreator::CreateComposite(this, kScreen, 0x40100244, 0x1cb, 0x3f, 0x13f, 0x47, 3);
        if (mb_cur) {
            mb_cur->SetVisibility(false);
            mb->SetCursor(mb_cur);
        }
        m_mailbox_list = new StaticList(0x1cb, 0x3f, 0x13f, 0x47, mb_items, 0, 0x4010023e, 0, 0x44, -3);
        AddChild(m_mailbox_list);
    }
    hmi_wrapper_igdt_set_branch(0x1000074, 0);
    hmi_wrapper_igdt_set_branch(0x100004e, 0);
    hmi_wrapper_igdt_set_branch(0x100004f, 0);
}

// 0x0008b0c0 VPhoneMainDialPage::~VPhoneMainDialPage
VPhoneMainDialPage::~VPhoneMainDialPage() {}

// 0x0008cd20 VPhoneMainDialPage::Start
void VPhoneMainDialPage::Start() {
    SetScreenId(kScreen);
    VBasePage::Start();
    RefreshMatches(m_edit ? m_edit->GetString() : QString());
}

// 0x0008c988 VPhoneMainDialPage::End
void VPhoneMainDialPage::Stop() {
    if (m_edit) m_edit->End();
    VBasePage::Stop();
}

// Stock 0x0008c9b4 (VPhoneMainDialPage::PopFront; no decompile export)
void VPhoneMainDialPage::Resume() {
    VBasePage::Resume();
}

// 0x0008d198 VPhoneMainDialPage::ReceiveMsg
void VPhoneMainDialPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 8 &&
        !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
}

// Stock 0x0008d060 (VPhoneMainDialPage::RemoteKeyEvent; no decompile export)
void VPhoneMainDialPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBtnBackClicked(0, 0, 0, 0);
}

// 0x0008bf8c VPhoneMainDialPage::RREUpHandler
void VPhoneMainDialPage::RREUpHandler() {
    if (!m_matches.empty() && m_match_list) m_match_list->RREUpHandler();
    else if (m_mailbox_list) m_mailbox_list->RREUpHandler();
}

// 0x0008c278 VPhoneMainDialPage::RREDnHandler
void VPhoneMainDialPage::RREDnHandler() {
    if (!m_matches.empty() && m_match_list) m_match_list->RREDnHandler();
    else if (m_mailbox_list) m_mailbox_list->RREDnHandler();
}

// 0x0008c560 VPhoneMainDialPage::RREPushHandler
void VPhoneMainDialPage::RREPushHandler(int state) {
    if (!m_matches.empty() && m_match_list) m_match_list->RREPushHandler(state);
    else if (m_mailbox_list) m_mailbox_list->RREPushHandler(state);
}

// Stock 0x0008b41c (VPhoneMainDialPage::GetListCount; no decompile export)
int32_t VPhoneMainDialPage::GetItemCount() {
    return static_cast<int32_t>(m_matches.size());
}

// 0x0008b23c VPhoneMainDialPage::BindDataToItem
void VPhoneMainDialPage::BindDataToItem(int32_t index, Item* item) {
    IgdtButton* btn = dynamic_cast<IgdtButton*>(item);
    if (!btn || index < 0 || static_cast<size_t>(index) >= m_matches.size()) return;
    const BtContact& c = m_matches[static_cast<size_t>(index)];
    btn->SetText(0, c.name.c_str());
    if (!c.numbers.empty()) btn->SetText(1, c.numbers[0].c_str());
}

void VPhoneMainDialPage::RefreshMatches(const QString& digits) {
    m_matches.clear();
    if (digits.isEmpty()) {
        hmi_wrapper_igdt_set_branch(0x100004f, 2);
        if (m_match_list) m_match_list->UpdateList();
        return;
    }
    const std::string needle = digits.toUtf8().constData();
    const BtState state = VBTProxy::Instance()->GetState();
    for (size_t i = 0; i < state.contacts.size(); ++i) {
        const BtContact& c = state.contacts[i];
        bool hit = false;
        for (size_t j = 0; j < c.numbers.size(); ++j) {
            if (c.numbers[j].find(needle) != std::string::npos) {
                hit = true;
                break;
            }
        }
        if (hit) m_matches.push_back(c);
    }
    if (m_matches.empty()) {
        hmi_wrapper_igdt_set_branch(0x100004f, 1);
        hmi_wrapper_igdt_set_text_id(0x3f, 0xf94f);
        hmi_wrapper_igdt_set_text_id(0x40, 0xf9ab);
    } else {
        hmi_wrapper_igdt_set_branch(0x100004f, 0);
    }
    if (m_match_list) m_match_list->UpdateList();
}

// 0x0008b42c VPhoneMainDialPage::OnBtnBackClicked
void VPhoneMainDialPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// Stock 0x0008b838 (VPhoneMainDialPage::OnBtnDialClicked; no decompile export)
void VPhoneMainDialPage::OnBtnDialClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_edit) return;
    const QString num = m_edit->GetString();
    if (num.isEmpty()) return;
    VBTProxy::Instance()->SendCommand(BtDialCommand(num.toUtf8().constData()));
}

// Stock 0x0008bb68 (VPhoneMainDialPage::OnBtnVoiceClicked; no decompile export)
void VPhoneMainDialPage::OnBtnVoiceClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x25));
    VDisplayProxy::Instance()->PushPage(0x6c);
}

// Stock 0x0008be24 (VPhoneMainDialPage::OnMailboxClicked; no decompile export)
void VPhoneMainDialPage::OnMailboxClicked(Item*, int32_t, int32_t, int32_t) {
    const QString mb = VPhoneData::Instance()->GetMailboxNumber();
    if (!mb.isEmpty()) VBTProxy::Instance()->SendCommand(BtDialCommand(mb.toUtf8().constData()));
}

// Stock 0x0008bbb8 (VPhoneMainDialPage::OnItemClicked; no decompile export)
void VPhoneMainDialPage::OnItemClicked(Item*, int32_t index, int32_t) {
    if (index < 0 || static_cast<size_t>(index) >= m_matches.size()) return;
    const BtContact& c = m_matches[static_cast<size_t>(index)];
    if (!c.numbers.empty()) VBTProxy::Instance()->SendCommand(BtDialCommand(c.numbers[0]));
}

// Stock 0x0008b66c (VPhoneMainDialPage::OnString; no decompile export)
void VPhoneMainDialPage::OnString(QString text) {
    RefreshMatches(text);
}

// Stock 0x0008b7e8 (VPhoneMainDialPage::OnKeyChar; no decompile export)
void VPhoneMainDialPage::OnKeyChar(uint32_t ch) {
    const BtState state = VBTProxy::Instance()->GetState();
    if (state.CurrentCall() && ch < 128) {
        const uint8_t dtmf = static_cast<uint8_t>(ch);
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x0f, &dtmf, 1));
    }
}
