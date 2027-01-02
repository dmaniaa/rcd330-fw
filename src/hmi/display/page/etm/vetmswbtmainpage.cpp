// Stock source: display/page/etm/vetmswbtmainpage.cpp
#include "display/page/etm/vetmswbtmainpage.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmSwBtMain = 0x40;

uint32_t EtmBtThemeColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x0022fd48 VETMSwBtMainPage::VETMSwBtMainPage
VETMSwBtMainPage::VETMSwBtMainPage()
    : m_list(0),
      m_back(0),
      m_auth_block(0),
      m_inquiry_done(0),
      m_bt_state_str(),
      m_matched_paired(0xff),
      m_dev_name(),
      m_profile_count(0),
      m_max_range(0) {
    SetScreenId(kScrEtmSwBtMain);
    const uint32_t tint = EtmBtThemeColor();
    TintSoundItems(0x4210227e, 3, tint);
    TintSoundItems(0x42102274, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmSwBtMain, 0x4010109c, 0, 0x3d, 800, 0x0c, 1);

    m_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005c6,
                            static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_back);

    ControlCreator::CreateComposite(this, kScrEtmSwBtMain, 0x4010109a, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmSwBtMain, 0x4010109b, 0x16, 0x3f, 0x2ad, 0x47, 3);

    static const uint32_t kBtnTags[7] = {
        0x4010106a, 0x40101070, 0x40101076, 0x4010107c, 0x40101082, 0x40101088, 0x4010108e,
    };
    static const int32_t kBtnY[8] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193, 0x1d7, 0x21b};

    ItemContainer items;
    IgdtButton* buttons[7] = {};
    for (int i = 0; i < 7; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmSwBtMain, kBtnTags[i], 0x16, kBtnY[i], 0x2ad, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            items.push_back(buttons[i]);
        }
    }
    VSelectButtonCtrl* auth_btn =
        ControlCreator::CreateSelectButton(kScrEtmSwBtMain, 0x40101094, 0x16, kBtnY[7], 0x2ad, 0x47, 1);
    if (auth_btn) {
        auth_btn->SetCursor(cursor);
        items.push_back(auth_btn);
    }

    Scrollbar* scrollbar = Scrollbar::CreateDefault();
    if (scrollbar) AddChild(scrollbar);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, scrollbar, 0x40101069, 0x4010109a, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 7; ++i) {
        if (!buttons[i]) continue;
        buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (i >= 5) {
            if (IgdtTextItem* t = buttons[i]->GetTextItem(0)) {
                t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
        }
    }
    if (auth_btn) {
        auth_btn->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = auth_btn->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
    }
    if (buttons[5]) {
        connect(buttons[5], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnErrorLogClicked()));
    }
    if (buttons[6]) {
        connect(buttons[6], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDeviceRangeClicked()));
    }
    if (auth_btn) {
        connect(auth_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAuthProcedureClicked()));
    }

    VBTProxy::Instance()->StartSearch();
}

// 0x0022ea3c VETMSwBtMainPage::~VETMSwBtMainPage
VETMSwBtMainPage::~VETMSwBtMainPage() {}

// 0x0022f9b4 VETMSwBtMainPage::init_screen
void VETMSwBtMainPage::InitScreen() {
    if (m_list) {
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(5))) {
            b->SetText(0, "Error Log");
        }
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(6))) {
            b->SetText(0, "Devices in Range");
        }
        if (VSelectButtonCtrl* s = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(7))) {
            s->SetText(0, "Auth. Procedure blocking");
        }
    }
    UpdateDisplayInfo();
    if (m_list) {
        if (VSelectButtonCtrl* s = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(7))) {
            s->SetSelectIndex(VBTProxy::Instance()->GetEtmAuthBlock() ? 1 : 0);
        }
    }
}

// 0x0022ed70 VETMSwBtMainPage::refresh_screen
void VETMSwBtMainPage::RefreshScreen() {
    if (!m_list) return;
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) {
        b->SetText(1, m_bt_state_str.toUtf8().constData());
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(1))) {
        if (m_matched_paired == 0xff) b->SetText(1, "");
        else b->SetText(1, QString::number(m_matched_paired).toUtf8().constData());
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(2))) {
        b->SetText(1, m_dev_name.toUtf8().constData());
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(3))) {
        if (m_profile_count == 0xff) b->SetText(1, "");
        else b->SetText(1, QString::number(m_profile_count).toUtf8().constData());
    }
    if (IgdtButton* b = dynamic_cast<IgdtButton*>(m_list->GetItem(4))) {
        b->SetText(1, QString::number(m_max_range).toUtf8().constData());
    }
}

// 0x0022f5cc VETMSwBtMainPage::updateDisplayInfo
void VETMSwBtMainPage::UpdateDisplayInfo() {
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->IsBtPowered()) {
        m_bt_state_str = QString::fromAscii("OFF");
        m_matched_paired = m_inquiry_done ? 0 : 0xff;
    } else {
        m_bt_state_str = QString::fromAscii("ON");
        if (!m_inquiry_done) {
            m_matched_paired = 0xff;
        } else {
            EtmBtInquiryEntry entries[30];
            memset(entries, 0, sizeof(entries));
            const int inq_count = VETMData::Instance()->GetEtmBtInquiryData(entries);
            BtDevice paired[5];
            const int paired_count = bt->GetPairedList(paired);
            uint8_t matched = 0;
            for (int i = 0; i < paired_count; ++i) {
                for (int j = 0; j < inq_count; ++j) {
                    if (memcmp(paired[i].address, entries[j].bytes + 4, 3) == 0 &&
                        memcmp(paired[i].address + 4, entries[j].bytes + 8, 4) == 0) {
                        ++matched;
                        break;
                    }
                }
            }
            m_matched_paired = matched;
        }
    }

    if (!bt->GetHfpConnectState()) {
        m_dev_name = QString();
        m_profile_count = 0xff;
    } else {
        char name_buf[100];
        memset(name_buf, 0, sizeof(name_buf));
        bt->GetBTPhoneConnectDevname(name_buf);
        m_dev_name = QString::fromUtf8(name_buf);
        m_profile_count = bt->GetConnectedProfileCount();
    }
    m_max_range = 0x1e;
    m_auth_block = bt->GetEtmAuthBlock();
    RefreshScreen();
}

// VETMSwBtMainPage::Start (outside Ghidra export: 0x0022fd08)
void VETMSwBtMainPage::Start() {
    SetActive(true);
    InitScreen();
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// VETMSwBtMainPage::Stop (outside Ghidra export: 0x0022ed0c)
void VETMSwBtMainPage::Stop() {
    VBasePage::Stop();
    if (m_inquiry_done == 0) {
        VBTProxy::Instance()->StopSearch();
    }
}

// 0x0022ed34 VETMSwBtMainPage::Resume
void VETMSwBtMainPage::Resume() {
    VBasePage::Resume();
    if (m_list) {
        m_list->SetScrollBarRefresh(true);
        m_list->UpdateList();
        m_list->TakeCursor();
    }
}

// 0x0022f92c VETMSwBtMainPage::ReceiveMsg
void VETMSwBtMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt) return;
    if (msg.grp != 0x1f && msg.grp != 0x20) return;
    if (msg.sub == 7 || msg.sub == 8 || msg.sub == 0x15 || msg.sub == 0x16) {
        UpdateDisplayInfo();
    } else if (msg.sub == 3) {
        m_inquiry_done = 1;
        UpdateDisplayInfo();
    } else if (msg.sub == 2 && msg.len >= 0x92) {
        EtmBtInquiryEntry entry;
        memcpy(entry.bytes, msg.data, sizeof(entry.bytes));
        VETMData::Instance()->SetEtmBtInquiryData(&entry);
    }
}

// 0x0022eb64 VETMSwBtMainPage::OnBtnBackClicked
void VETMSwBtMainPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmSwBtMain);
}

// 0x0022eb78 VETMSwBtMainPage::OnBtnErrorLogClicked
void VETMSwBtMainPage::OnBtnErrorLogClicked() {
    VDisplayProxy::Instance()->PushPage(0x2f);
    VBTProxy::Instance()->onGetEtmErrorLogCmd();
}

// 0x0022eb94 VETMSwBtMainPage::OnBtnDeviceRangeClicked
void VETMSwBtMainPage::OnBtnDeviceRangeClicked() {
    VDisplayProxy::Instance()->PushPage(0x2e);
    VBTProxy::Instance()->onGetEtmErrorLogCmd();
}

// 0x0022ebb0 VETMSwBtMainPage::OnBtnAuthProcedureClicked
void VETMSwBtMainPage::OnBtnAuthProcedureClicked() {
    m_auth_block = m_auth_block ? 0 : 1;
    VBTProxy::Instance()->onSetEtmAuthBlockCmd(m_auth_block);
    if (m_list) {
        if (VSelectButtonCtrl* s = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(7))) {
            s->SetSelectIndex(m_auth_block ? 1 : 0);
        }
    }
}

// 0x0022e978 VETMSwBtMainPage::IgdtKeyHandler
unsigned VETMSwBtMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmSwBtMain, ev->code);
}
