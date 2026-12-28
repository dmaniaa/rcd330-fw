// Stock source: display/page/keypad/vkeypad_textspellersetup.cpp
#include "display/page/keypad/vkeypad_textspellersetup.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vigdteditfieldctrl.h"
#include "display/controls/controlparts/vkeypadctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::VDynamicItem;
using STDPlusLogicalControlLibrary::VIgdtEditFieldCtrl;
using STDPlusLogicalControlLibrary::VKeyPadCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const uint8_t kScreen = 0xf5;
const uint32_t kKeyNormal = 0xff1a1a1au;
const uint32_t kKeyDisabled = 0xff828282u;

struct KeyCoord {
    uint32_t tag;
    int32_t x, y;
};

const KeyCoord kLatinKeys[28] = {
    {0x40102b2a, 0x24, 0x9b},  {0x40102b30, 0x6d, 0x9b},  {0x40102b36, 0xb6, 0x9b},  {0x40102b3c, 0xff, 0x9b},
    {0x40102b42, 0x148, 0x9b}, {0x40102b48, 0x191, 0x9b}, {0x40102b4e, 0x1da, 0x9b}, {0x40102b54, 0x223, 0x9b},
    {0x40102b5a, 0x26c, 0x9b}, {0x40102b60, 0x2b5, 0x9b},
    {0x40102b66, 0x48, 0xe5},  {0x40102b6c, 0x91, 0xe5},  {0x40102b72, 0xda, 0xe5},  {0x40102b78, 0x123, 0xe5},
    {0x40102b7e, 0x16c, 0xe5}, {0x40102b84, 0x1b5, 0xe5}, {0x40102b8a, 0x1fe, 0xe5}, {0x40102b90, 0x247, 0xe5},
    {0x40102b96, 0x290, 0xe5},
    {0x40102ba2, 0x6d, 0x12f}, {0x40102ba8, 0xb6, 0x12f}, {0x40102bae, 0xff, 0x12f}, {0x40102bb4, 0x148, 0x12f},
    {0x40102bba, 0x191, 0x12f},{0x40102bc0, 0x1da, 0x12f},{0x40102bc6, 0x223, 0x12f},{0x40102bcc, 0x26c, 0x12f},
    {0x40102bd2, 0x2b5, 0x12f}
};

} // namespace

// Stock 0x001daa20 (VKeypad_TextSpellerSetupPage::IgdtKeyHandler; no decompile export)
unsigned VKeypad_TextSpellerSetupPage::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}

// 0x001dca68 VKeypad_TextSpellerSetupPage::VKeypad_TextSpellerSetupPage
VKeypad_TextSpellerSetupPage::VKeypad_TextSpellerSetupPage()
    : m_mode(VPhoneData::Instance()->GetSpellerMode()),
      m_title_type(VPhoneData::Instance()->GetSpellerTitleType()),
      m_edit(0),
      m_keypad(0),
      m_btn_ok(0),
      m_btn_space(0),
      m_btn_bs(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x421061a1, tint);
    hmi_wrapper_igdt_set_color(0x421061a2, tint);
    hmi_wrapper_igdt_set_color(0x421061a3, tint);

    IgdtTextItem* title = new IgdtTextItem(0xc02);
    switch (m_title_type) {
    case 0: title->SetText(0x183d); break;
    case 1: title->SetText(0x1dfae); break;
    case 2: title->SetText(" ", 0); break;
    case 3: title->SetText(0xf84b); break;
    case 4: title->SetText(0x1ced); break;
    default: title->SetText(0x183d); break;
    }
    AddChild(title);

    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40102b19, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    }
    ControlCreator::CreateComposite(this, kScreen, 0x40102b1f, 0, 61, 800, 12, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x40102b18, 2, 63, 797, 415, 3);

    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    hmi_wrapper_igdt_set_branch(0x1000fa9, 0);
    hmi_wrapper_igdt_set_branch(0x1000f92, region == 2 ? 1 : 0);
    hmi_wrapper_igdt_set_branch(0x1000fa8, 1);
    hmi_wrapper_igdt_set_branch(0x1000f99, m_mode ? 1 : 0);
    hmi_wrapper_igdt_set_branch(0x1000f10, m_mode ? 1 : 0);
    hmi_wrapper_igdt_set_branch(0x1000f17, 0);
    hmi_wrapper_igdt_set_state(0x3000555, 0);

    // Edit bar (freetext vs match mode).
    ControlCreator::CreateComposite(this, kScreen, m_mode ? 0x40102b26 : 0x40102b20, 0x21, 0x49,
                                    m_mode ? 0x284 : 0x234, region == 0 ? 0x50 : 0x4f, 3);
    IgdtTextItem* edit_txt = ControlCreator::CreateText(kScreen, m_mode ? 0x45100bf5 : 0x45100bf2);
    VDynamicItem* edit_cur = ControlCreator::CreateDynamicItem(kScreen, m_mode ? 0x430002b3 : 0x430002b2);
    m_edit = new VIgdtEditFieldCtrl(edit_txt, m_mode ? 0xc06 : 0xc03, edit_cur, 20);
    connect(m_edit, SIGNAL(SigCharNum(int)), this, SLOT(OnCharNum(int)));
    AddChild(m_edit);

    m_btn_bs = ControlCreator::CreateButton(this, kScreen, m_mode ? 0x40102b27 : 0x40102b21,
                                            m_mode ? 0x2a5 : 0x255, 0x49, 0x5c, 0x4f, 3);
    if (m_btn_bs) {
        connect(m_btn_bs, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_edit,
                SLOT(OnBackSpaceClick(Item*, int32_t, int32_t, int32_t)));
        connect(m_btn_bs, SIGNAL(SigLongPress(Item*, int32_t, int32_t)), m_edit,
                SLOT(OnBackSpaceLongPress(Item*, int32_t, int32_t)));
    }

    // 28 Latin keys + Shift + Switch.
    ItemContainer keys;
    for (int i = 0; i < 28; ++i) {
        VSelectButtonCtrl* k = ControlCreator::CreateSelectButton(kScreen, kLatinKeys[i].tag, kLatinKeys[i].x,
                                                                  kLatinKeys[i].y, 73, 74, 1);
        if (!k) continue;
        k->SetSelectIndex(1);
        k->SetTextColor(kKeyNormal, kKeyDisabled);
        if (IgdtTextItem* t = k->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        keys.push_back(k);
    }
    VSelectButtonCtrl* shift = ControlCreator::CreateSelectButton(kScreen, 0x40102b9c, 0x24, 0x12f, 73, 74, 1);
    IgdtButton* sw = ControlCreator::CreateButton(kScreen, region == 2 ? 0x40102c9b : 0x40102c98, 0x24, 0x182,
                                                  region == 2 ? 0x6d : 0xb6, 0x4a, 1);
    if (sw) {
        sw->SetText(0, "123");
        sw->SetTextColor(kKeyNormal, kKeyDisabled);
        if (IgdtTextItem* t = sw->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
    if (region == 2) {
        IgdtButton* toggle = ControlCreator::CreateButton(this, kScreen, 0x40102c9e, 0x91, 0x182, 0x49, 0x4a, 1);
        if (toggle && VDisplayProxy::Instance()->GetLanguage() <= 1) toggle->SetState(2);
    }
    m_keypad = new VKeyPadCtrl(keys, m_mode ? VKeyPadCtrl::kTypeFreeSpeller : VKeyPadCtrl::kTypeMatchSpeller, shift, sw);
    connect(m_keypad, SIGNAL(SigKeyClicked(uint32_t)), m_edit, SLOT(OnKeyClicked(uint32_t)));
    AddChild(m_keypad);

    // Bottom row: Space, Left/Right, OK.
    const uint32_t space_tag = m_mode ? 0x40102ca4u : 0x40102ca1u;
    m_btn_space = ControlCreator::CreateButton(this, kScreen, space_tag, 0xda, 0x182, m_mode ? 0xdb : 0x16d, 0x4a, 1);
    if (m_btn_space) {
        connect(m_btn_space, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnSpaceClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_mode) {
        IgdtButton* left = ControlCreator::CreateButton(this, kScreen, 0x40102ca7, 0x1b5, 0x182, 0x49, 0x4a, 1);
        IgdtButton* right = ControlCreator::CreateButton(this, kScreen, 0x40102caa, 0x1fe, 0x182, 0x49, 0x4a, 1);
        if (left) {
            connect(left, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_edit,
                    SLOT(OnPreClick(Item*, int32_t, int32_t, int32_t)));
        }
        if (right) {
            connect(right, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), m_edit,
                    SLOT(OnNextClick(Item*, int32_t, int32_t, int32_t)));
        }
    }
    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x40102cb3, 0x247, 0x182, 0xb7, 0x4a, 1);
    if (m_btn_ok) {
        m_btn_ok->SetTextColor(kKeyNormal, kKeyDisabled);
        if (IgdtTextItem* t = m_btn_ok->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_ok, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnOkClicked(Item*, int32_t, int32_t, int32_t)));
    }
}

// 0x001daa38 VKeypad_TextSpellerSetupPage::~VKeypad_TextSpellerSetupPage
VKeypad_TextSpellerSetupPage::~VKeypad_TextSpellerSetupPage() {}

// 0x001dc3f4 VKeypad_TextSpellerSetupPage::Start
void VKeypad_TextSpellerSetupPage::Start() {
    SetScreenId(kScreen);
    if (m_title_type == 0 && m_edit) {
        const std::string cur = VBTProxy::Instance()->GetState().friendly_name;
        m_edit->SetString(QString::fromUtf8(cur.empty() ? "VW Radio" : cur.c_str()));
    } else if (m_title_type == 1 && m_edit) {
        const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
        const int idx = (car.persActiveUser >= 1 && car.persActiveUser <= 4) ? (car.persActiveUser - 1) : 0;
        m_edit->SetString(QString::fromUtf8(car.persUsers[idx].name));
    }
    UpdateBtnStatus(m_edit ? m_edit->GetCharCount() : 0);
    VBasePage::Start();
}

// 0x001db080 VKeypad_TextSpellerSetupPage::End
void VKeypad_TextSpellerSetupPage::Stop() {
    if (m_edit) m_edit->End();
    VBasePage::Stop();
}

// 0x001dbc98 VKeypad_TextSpellerSetupPage::ReceiveMsg
void VKeypad_TextSpellerSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 8 &&
        !VBTProxy::Instance()->GetState().powered) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
}

// Stock 0x001dc090 (VKeypad_TextSpellerSetupPage::RemoteKeyEvent; no decompile export)
void VKeypad_TextSpellerSetupPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBtnBackClicked(0, 0, 0, 0);
}

void VKeypad_TextSpellerSetupPage::UpdateBtnStatus(int count) {
    bool ok_enabled = false;
    if (m_mode == 0) {
        ok_enabled = count >= 1;
    } else if (m_title_type == 1) {
        ok_enabled = count > 0;
        if (m_btn_space) m_btn_space->SetState(count > 0 ? 0 : 2);
        if (m_btn_bs) m_btn_bs->SetState(count > 0 ? 0 : 2);
    } else {
        ok_enabled = count >= 4;
    }
    if (m_btn_ok) m_btn_ok->SetState(ok_enabled ? 0 : 2);
}

// 0x001dab88 VKeypad_TextSpellerSetupPage::OnBtnBackClicked
void VKeypad_TextSpellerSetupPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// Stock 0x001dae04 (VKeypad_TextSpellerSetupPage::OnBtnOkClicked; no decompile export)
void VKeypad_TextSpellerSetupPage::OnBtnOkClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_edit) return;
    const QByteArray utf8 = m_edit->GetString().toUtf8();
    if (m_title_type == 0 && !utf8.isEmpty()) {
        std::vector<uint8_t> payload(1 + static_cast<size_t>(utf8.size()), 0);
        payload[0] = static_cast<uint8_t>(utf8.size());
        for (int i = 0; i < utf8.size(); ++i) payload[1 + static_cast<size_t>(i)] = static_cast<uint8_t>(utf8[i]);
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x31, &payload[0], static_cast<uint16_t>(payload.size())));
    } else if (m_title_type == 1 && !utf8.isEmpty()) {
        const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
        const uint8_t idx = (car.persActiveUser >= 1 && car.persActiveUser <= 4) ? static_cast<uint8_t>(car.persActiveUser - 1) : 0;
        VBAPProxy::Instance()->OnSetCarVsPersonalizationData(idx, utf8.constData(), static_cast<uint8_t>(utf8.size()));
    }
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

void VKeypad_TextSpellerSetupPage::OnBtnSpaceClicked(Item*, int32_t, int32_t, int32_t) {
    if (m_edit) m_edit->InsertChar(' ');
}

// 0x001dc44c VKeypad_TextSpellerSetupPage::OnCharNum
void VKeypad_TextSpellerSetupPage::OnCharNum(int count) {
    UpdateBtnStatus(count);
}
