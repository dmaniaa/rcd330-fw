// Stock source: display/page/phone/vphonecontactupdatepage.cpp
#include "display/page/phone/vphonecontactupdatepage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x61;

} // namespace

// Stock 0x002139a0 (VPhoneContactUpdatePage::IgdtKeyHandler; no decompile export)
unsigned VPhoneContactUpdatePage::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}

// 0x002139a8 VPhoneContactUpdatePage::VPhoneContactUpdatePage
VPhoneContactUpdatePage::VPhoneContactUpdatePage() : m_loading(0), m_btn_import(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x42101443, tint);
    hmi_wrapper_igdt_set_color(0x42101444, tint);
    hmi_wrapper_igdt_set_color(0x42101445, tint);
    hmi_wrapper_igdt_set_color(0x4210470d, tint);
    for (uint32_t t = 0x42103e35; t <= 0x42103e40; ++t) hmi_wrapper_igdt_set_color(t, tint);

    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0x10001d, 0, 0x10001d, 0x1000391, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(back);

    ControlCreator::CreateComposite(this, kScreen, 0x40100a32, 0, 61, 800, 12, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x40101e34, 0, 400, 800, 12, 0);
    m_btn_import = ControlCreator::CreateButton(this, kScreen, 0x40101e2e, 11, 410, 778, 70, 1);
    if (m_btn_import) {
        m_btn_import->SetText(0, 0xede9);
        m_btn_import->SetTextColor(0xffffffffu, 0x73737373u);
        if (IgdtTextItem* t = m_btn_import->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_import, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnProCeedButton(Item*, int32_t, int32_t, int32_t)));
    }
    m_loading = new VLoadingCtrl(12, 1000, 0x40101e35, 0x3000ed5);
    AddChild(m_loading);
}

// 0x002140ac VPhoneContactUpdatePage::~VPhoneContactUpdatePage
VPhoneContactUpdatePage::~VPhoneContactUpdatePage() {}

// 0x00214130 VPhoneContactUpdatePage::ShowUpdateScreen
void VPhoneContactUpdatePage::ShowUpdateScreen() {
    const int type = VPhoneData::Instance()->GetPhoneContactScrType();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (type == 0) {
        hmi_wrapper_igdt_set_branch(0x1000ab5, 0xffff);
        hmi_wrapper_igdt_set_text_id(0x634, 0xee9c);
        if (m_loading) m_loading->SetActive(false);
        return;
    }
    if (type == 2) {
        hmi_wrapper_igdt_set_text_id(0x634, 0xee9c);
        hmi_wrapper_igdt_set_branch(0x1000ab5, 1);
        if (m_loading) m_loading->SetActive(true);
        if (lang == 1) {
            hmi_wrapper_igdt_set_branch(0x1000ab9, 0);
            hmi_wrapper_igdt_set_text_id(0x642, 0xf17f);
            hmi_wrapper_igdt_set_text_id(0x643, 0xf1fb);
            hmi_wrapper_igdt_set_text_id(0x644, 0xf299);
        } else if (lang == 0) {
            hmi_wrapper_igdt_set_branch(0x1000ab9, 1);
            hmi_wrapper_igdt_set_text_id(0x645, 0xf17f);
            hmi_wrapper_igdt_set_text_id(0x646, 0xf1fb);
            hmi_wrapper_igdt_set_text_id(0x647, 0xf299);
            hmi_wrapper_igdt_set_text_id(0x648, 0xf33c);
        } else {
            hmi_wrapper_igdt_set_branch(0x1000ab9, 2);
            hmi_wrapper_igdt_set_text_id(0x649, 0xf17f);
            hmi_wrapper_igdt_set_text_id(0x64a, 0xf1fb);
            hmi_wrapper_igdt_set_text_id(0x64b, 0xf299);
            hmi_wrapper_igdt_set_text_id(0x64c, 0xf33c);
            hmi_wrapper_igdt_set_text_id(0x64d, 0xf3a6);
        }
        return;
    }
    if (m_loading) m_loading->SetActive(false);
    hmi_wrapper_igdt_set_text_id(0x634, 0xeeab);
    hmi_wrapper_igdt_set_branch(0x1000ab5, 0);
    if (lang == 1) {
        hmi_wrapper_igdt_set_branch(0x1000ab6, 2);
        hmi_wrapper_igdt_set_text_id(0x63e, 0xeeba);
        hmi_wrapper_igdt_set_text_id(0x63f, 0xef6e);
        hmi_wrapper_igdt_set_text_id(0x640, 0xf025);
        hmi_wrapper_igdt_set_text_id(0x641, 0xf0e9);
    } else if (lang == 0) {
        hmi_wrapper_igdt_set_branch(0x1000ab6, 0);
        hmi_wrapper_igdt_set_text_id(0x635, 0xeeba);
        hmi_wrapper_igdt_set_text_id(0x636, 0xef6e);
        hmi_wrapper_igdt_set_text_id(0x637, 0xf025);
    } else {
        hmi_wrapper_igdt_set_branch(0x1000ab6, 1);
        hmi_wrapper_igdt_set_text_id(0x639, 0xeeba);
        hmi_wrapper_igdt_set_text_id(0x63a, 0xef6e);
        hmi_wrapper_igdt_set_text_id(0x63b, 0xf025);
        hmi_wrapper_igdt_set_text_id(0x63c, 0xf0e9);
        hmi_wrapper_igdt_set_text_id(0x63d, 0xf168);
    }
}

// 0x00214614 VPhoneContactUpdatePage::Start
void VPhoneContactUpdatePage::Start() {
    SetScreenId(kScreen);
    VBTProxy::Instance()->SendCommand(BtContactsCommand(0, 7, 1));
    ShowUpdateScreen();
    VBasePage::Start();
}

// 0x0021463c VPhoneContactUpdatePage::End
void VPhoneContactUpdatePage::Stop() {
    if (m_loading) m_loading->SetActive(false);
    VBasePage::Stop();
}

// Stock 0x002146ec (VPhoneContactUpdatePage::ReceiveMsg; no decompile export)
void VPhoneContactUpdatePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 0x20) {
        if (!VBTProxy::Instance()->GetState().contacts.empty()) {
            VDisplayProxy::Instance()->PushPage(0x60);
        } else {
            VPhoneData::Instance()->SetPhoneContactScrType(1);
            ShowUpdateScreen();
        }
    } else if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
}

// Stock 0x002147c8 (VPhoneContactUpdatePage::RemoteKeyEvent; no decompile export)
void VPhoneContactUpdatePage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBtnBackClicked(0, 0, 0, 0);
}

// 0x0021478c VPhoneContactUpdatePage::OnBtnBackClicked
void VPhoneContactUpdatePage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x002147b4 VPhoneContactUpdatePage::OnProCeedButton
void VPhoneContactUpdatePage::OnProCeedButton(Item*, int32_t, int32_t, int32_t) {
    const uint8_t again = 0;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x36, &again, 1));
    VPhoneData::Instance()->SetPhoneContactScrType(2);
    ShowUpdateScreen();
}
