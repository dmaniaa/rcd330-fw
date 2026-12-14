// Stock source: display/page/phone/vphonevoicedialpage.cpp
#include "display/page/phone/vphonevoicedialpage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::IgdtButton;

namespace {

const uint8_t kScreen = 0x6c;

} // namespace

// Stock 0x001cc7c8 (VPhoneVoiceDialPage::IgdtKeyHandler; no decompile export)
unsigned VPhoneVoiceDialPage::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}

// 0x001cc8c4 VPhoneVoiceDialPage::VPhoneVoiceDialPage
VPhoneVoiceDialPage::VPhoneVoiceDialPage() : m_loading(0) {
    const uint32_t tint = PhoneThemeTint();
    hmi_wrapper_igdt_set_color(0x42104c2b, tint);
    hmi_wrapper_igdt_set_color(0x42104c2c, tint);
    hmi_wrapper_igdt_set_color(0x42104c2d, tint);
    for (uint32_t t = 0x42103e35; t <= 0x42103e40; ++t) hmi_wrapper_igdt_set_color(t, tint);

    ControlCreator::CreateComposite(this, kScreen, 0x4010205a, 0, 61, 800, 12, 1);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40102054, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }
    m_loading = new VLoadingCtrl(12, 1000, 0x40102142, 0x3000ed5);
    AddChild(m_loading);
    m_loading->SetActive(true);
}

// 0x001ccdf4 VPhoneVoiceDialPage::~VPhoneVoiceDialPage
VPhoneVoiceDialPage::~VPhoneVoiceDialPage() {}

// 0x001cc7d0 VPhoneVoiceDialPage::InitDataToDynamicWare
void VPhoneVoiceDialPage::InitDataToDynamicWare() {
    hmi_wrapper_igdt_set_text_id(0x6d4, 0x10fdb);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 2 || lang == 4) {
        hmi_wrapper_igdt_set_branch(0x1000bb2, 0);
        hmi_wrapper_igdt_set_text_id(0x74e, 0x11023);
        hmi_wrapper_igdt_set_text_id(0x74f, 0x110bb);
    } else if (lang == 3) {
        hmi_wrapper_igdt_set_branch(0x1000bb2, 2);
        hmi_wrapper_igdt_set_text_id(0x750, 0x11023);
        hmi_wrapper_igdt_set_text_id(0x751, 0x110bb);
        hmi_wrapper_igdt_set_text_id(0x752, 0x11104);
    } else {
        hmi_wrapper_igdt_set_branch(0x1000bb2, 1);
        hmi_wrapper_igdt_set_text_id(0x57c, 0x11023);
    }
}

// 0x001cce78 VPhoneVoiceDialPage::Start
void VPhoneVoiceDialPage::Start() {
    SetScreenId(kScreen);
    InitDataToDynamicWare();
    VBasePage::Start();
}

// 0x001ccec4 VPhoneVoiceDialPage::End
void VPhoneVoiceDialPage::Stop() {
    if (m_loading) m_loading->SetActive(false);
    VBasePage::Stop();
}

// 0x001ccf04 VPhoneVoiceDialPage::ReceiveMsg
void VPhoneVoiceDialPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    } else if (msg.sub == 9 && !VBTProxy::Instance()->GetState().voice_dial) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
}

// Stock 0x001ccfb0 (VPhoneVoiceDialPage::RemoteKeyEvent; no decompile export)
void VPhoneVoiceDialPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// 0x001ccf90 VPhoneVoiceDialPage::OnBackButton
void VPhoneVoiceDialPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x25));
    VDisplayProxy::Instance()->RemovePage(kScreen);
}
