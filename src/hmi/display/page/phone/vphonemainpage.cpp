// Stock source: display/page/phone/vphonemainpage.cpp
#include "display/page/phone/vphonemainpage.h"

#include <stdio.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vcallinteractivectrl.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/veditfavoritebuttonctrl.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/controls/controlparts/vwidthvariablebuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::ButtonContainer;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::DynamicItemContainer;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ImageItemContainer;
using STDPlusLogicalControlLibrary::LoadingCtrlContainer;
using STDPlusLogicalControlLibrary::TextItemContainer;
using STDPlusLogicalControlLibrary::VCallInterActiveCtrl;
using STDPlusLogicalControlLibrary::VDynamicItem;
using STDPlusLogicalControlLibrary::VEditFavoriteButtonCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;
using STDPlusLogicalControlLibrary::VWidthVariableButton;

namespace {

const uint8_t kScreen = 0x63;

struct MainFavSpec {
    int32_t x, y;
    uint32_t bg_tag;
    uint32_t btn_tag, vis_id, touch_id, dyn_id;
    uint32_t img0, glow0;
    uint32_t txt0, txt1, txt2, txt3;
};

const MainFavSpec kFavSpecs[4] = {
    {436, 54, 0x40101f02, 0x40101f00, 0x1000af9, 0x40101f01, 0x1000afa, 0x4300027c, 0x4300027d,
     0x45100689, 0x4510068a, 0x4510068b, 0x4510068c},
    {602, 54, 0x40101efe, 0x40101efc, 0x1000af7, 0x40101efd, 0x1000af8, 0x4300027a, 0x4300027b,
     0x45100685, 0x45100686, 0x45100687, 0x45100688},
    {436, 219, 0x40101efa, 0x40101ef8, 0x1000af5, 0x40101ef9, 0x1000af6, 0x43000278, 0x43000279,
     0x45100681, 0x45100682, 0x45100683, 0x45100684},
    {602, 219, 0x40101ef6, 0x40101ef4, 0x1000af3, 0x40101ef5, 0x1000af4, 0x43000276, 0x43000277,
     0x4510067d, 0x4510067e, 0x4510067f, 0x45100680}
};

} // namespace

// 0x0007a430 VPhoneMainPage::IgdtKeyHandler
unsigned VPhoneMainPage::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}

// 0x000824e0 VPhoneMainPage::VPhoneMainPage
VPhoneMainPage::VPhoneMainPage()
    : m_btn_link(0),
      m_btn_carplay(0),
      m_btn_dial(0),
      m_btn_pb(0),
      m_btn_call_list(0),
      m_btn_sms(0),
      m_btn_voice(0),
      m_btn_setup(0),
      m_btn_tel_phone(0),
      m_btn_discon_phone(0),
      m_btn_no_phone(0),
      m_img_roaming(0),
      m_img_handset(0),
      m_txt_loading1(0),
      m_txt_loading2(0),
      m_loading_conn(0),
      m_right_container(0),
      m_left_call_container(0),
      m_unavailable_branch(0),
      m_right_call(0),
      m_left_call(0) {
    for (int i = 0; i < 4; ++i) m_presets[i] = 0;
    for (int i = 0; i < 6; ++i) {
        m_right_call_btns[i] = 0;
        m_left_call_btns[i] = 0;
    }

    const uint32_t tint = PhoneThemeTint();
    for (uint32_t t = 0x42104855; t <= 0x42104860; ++t) hmi_wrapper_igdt_set_color(t, tint);
    hmi_wrapper_igdt_set_color(0x42104a16, tint);
    hmi_wrapper_igdt_set_color(0x42104a17, tint);
    hmi_wrapper_igdt_set_color(0x42104a18, tint);

    // Bottom control bar chrome & buttons.
    ControlCreator::CreateComposite(this, kScreen, 0x40101e36, 0, 386, 800, 94, 3);
    ControlCreator::CreateComposite(this, kScreen, 0x40101e37, 0, 386, 800, 94, 1);
    ControlCreator::CreateComposite(this, kScreen, 0x40101f36, 0, 386, 800, 94, 1);

    m_btn_link = ControlCreator::CreateSelectButton(this, kScreen, 0x40101e38, 0, 0x18c, 0x7c, 0x54, 3);
    if (m_btn_link) {
        if (IgdtTextItem* t = m_btn_link->GetTextItem(0)) t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        connect(m_btn_link, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnMirrlinkClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_carplay = ControlCreator::CreateSelectButton(this, kScreen, 0x40101e44, 0, 0x18c, 0xac, 0x54, 3);
    if (m_btn_carplay) {
        m_btn_carplay->SetText(0, 0x2cf);
        if (IgdtTextItem* t = m_btn_carplay->GetTextItem(0)) t->SetGlowIds(0x42104750, 0x42104751, 0x42104752);
        connect(m_btn_carplay, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnMirrlinkClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_setup = ControlCreator::CreateButton(this, kScreen, 0x40101e8c, 0x2ac, 0x18c, 0x74, 0x54, 3);
    if (m_btn_setup) {
        m_btn_setup->SetText(0, 0x10163);
        if (IgdtTextItem* t = m_btn_setup->GetTextItem(0)) t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        connect(m_btn_setup, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnSetupClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_dial = ControlCreator::CreateButton(this, kScreen, 0x40101e50, 0x7c, 0x18c, 0x70, 0x54, 3);
    if (m_btn_dial) {
        m_btn_dial->SetText(0, 0x10114);
        if (IgdtTextItem* t = m_btn_dial->GetTextItem(0)) t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        connect(m_btn_dial, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnDialClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_pb = ControlCreator::CreateButton(this, kScreen, 0x40101e5c, 0xec, 0x18c, 0x70, 0x54, 3);
    if (m_btn_pb) {
        m_btn_pb->SetText(0, 0x10105);
        if (IgdtTextItem* t = m_btn_pb->GetTextItem(0)) t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        connect(m_btn_pb, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnPbClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_call_list = ControlCreator::CreateSelectButton(this, kScreen, 0x40101e68, 0x15c, 0x18c, 0x70, 0x54, 3);
    if (m_btn_call_list) {
        m_btn_call_list->SetText(0, 0x100ed);
        if (IgdtTextItem* t = m_btn_call_list->GetTextItem(0)) t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        if (IgdtTextItem* t1 = m_btn_call_list->GetTextItem(1)) t1->SetGlowIds(0x421047a4, 0x421047a5, 0x421047a6);
        connect(m_btn_call_list, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallListClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_sms = ControlCreator::CreateSelectButton(this, kScreen, 0x40101e75, 0x1cc, 0x18c, 0x70, 0x54, 3);
    if (m_btn_sms) {
        m_btn_sms->SetText(0, 0xf870);
        if (IgdtTextItem* t = m_btn_sms->GetTextItem(0)) t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        connect(m_btn_sms, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnSmsClicked(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_voice = ControlCreator::CreateButton(this, kScreen, 0x40101e80, 0x23c, 0x18c, 0x70, 0x54, 3);
    if (m_btn_voice) {
        m_btn_voice->SetText(0, 0xfa27);
        if (IgdtTextItem* t = m_btn_voice->GetTextItem(0)) t->SetGlowIds(0x421047dd, 0x421047de, 0x421047df);
        connect(m_btn_voice, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnVoiceClicked(Item*, int32_t, int32_t, int32_t)));
    }

    // 4 speed-dial favorite tiles.
    static const char* const kFavClickSlots[4] = {
        SLOT(OnPreset1Clicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnPreset2Clicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnPreset3Clicked(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnPreset4Clicked(Item*, int32_t, int32_t, int32_t))
    };
    static const char* const kFavLongSlots[4] = {
        SLOT(OnPreset1LongPress(Item*, int32_t, int32_t)),
        SLOT(OnPreset2LongPress(Item*, int32_t, int32_t)),
        SLOT(OnPreset3LongPress(Item*, int32_t, int32_t)),
        SLOT(OnPreset4LongPress(Item*, int32_t, int32_t))
    };
    for (int i = 0; i < 4; ++i) {
        const MainFavSpec& s = kFavSpecs[i];
        CompositeBackground* bg = ControlCreator::CreateCompositeBackground(kScreen, s.bg_tag, s.x, s.y, 163, 163, 0);
        TextItemContainer texts;
        IgdtTextItem* t0 = ControlCreator::CreateText(kScreen, s.txt0);
        IgdtTextItem* t1 = ControlCreator::CreateText(kScreen, s.txt1);
        IgdtTextItem* t2 = ControlCreator::CreateText(kScreen, s.txt2);
        IgdtTextItem* t3 = ControlCreator::CreateText(kScreen, s.txt3);
        if (t0) t0->SetGlowIds(0x4210492c, 0x4210492d, 0x4210492e);
        if (t1) t1->SetGlowIds(0x4210492f, 0x42104930, 0x42104931);
        if (t2) t2->SetGlowIds(0x42104932, 0x42104933, 0x42104934);
        texts.push_back(t0);
        texts.push_back(t1);
        texts.push_back(t2);
        texts.push_back(t3);
        ImageItemContainer imgs;
        ImageItemContainer glows;
        imgs.push_back(ControlCreator::CreateImage(kScreen, s.img0));
        glows.push_back(ControlCreator::CreateImage(kScreen, s.glow0));
        VEditFavoriteButtonCtrl* tile = new VEditFavoriteButtonCtrl(
            s.x, s.y, 163, 163, s.btn_tag, s.vis_id, s.touch_id, s.dyn_id, bg, texts, imgs, glows, 0);
        connect(tile, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kFavClickSlots[i]);
        connect(tile, SIGNAL(SigLongPress(Item*, int32_t, int32_t)), this, kFavLongSlots[i]);
        AddChild(tile);
        m_presets[i] = tile;
    }

    // Left-panel phone selector, disconnected label, and find-phone button.
    CompositeBackground* tel_bg = ControlCreator::CreateCompositeBackground(kScreen, 0x40101e99, 0x13, 0x2f, 0x1bd, 0x3c, 3);
    IgdtTextItem* tel_txt = ControlCreator::CreateText(kScreen, 0x40101ea3);
    IgdtImageItem* tel_img = ControlCreator::CreateImage(kScreen, 0x4300026e);
    m_btn_tel_phone = new VWidthVariableButton(0x13, 0x2f, 0x1bd, 0x3c, 0x40101e97, 0x1000ace, 0x40101e98, 0x1000acf,
                                               tel_bg, tel_txt, 0, 0x300117b, 0x300117c, tel_img, 0x40101e97);
    connect(m_btn_tel_phone, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnUserBtnClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_btn_tel_phone);

    m_btn_no_phone = ControlCreator::CreateButton(this, kScreen, 0x40101ea4, 0x13, 0x2f, 0x1bd, 0x3c, 3);
    if (m_btn_no_phone) {
        m_btn_no_phone->SetText(0, 0x103d6);
        connect(m_btn_no_phone, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnNoPhoneBtnClicked(Item*, int32_t, int32_t, int32_t)));
    }

    CompositeBackground* dis_bg = ControlCreator::CreateCompositeBackground(kScreen, 0x40101eb3, 0x13, 0x130, 0x1bd, 0x3c, 3);
    IgdtTextItem* dis_txt = ControlCreator::CreateText(kScreen, 0x40101ebd);
    IgdtImageItem* dis_img = ControlCreator::CreateImage(kScreen, 0x43000270);
    m_btn_discon_phone = new VWidthVariableButton(0x13, 0x130, 0x1bd, 0x3c, 0x40101eb1, 0x1000ad2, 0x40101eb2, 0x1000ad3,
                                                  dis_bg, dis_txt, 0, 0x300118f, 0x3001190, dis_img, 0x40101e97);
    m_btn_discon_phone->SetMaxWidth(0);
    connect(m_btn_discon_phone, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnFindPhoneBtnClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_btn_discon_phone);

    // Status icons, loading texts, and containers.
    m_img_roaming = ControlCreator::CreateImage(this, kScreen, 0x42104854);
    if (m_img_roaming) m_img_roaming->SetVisibility(false);
    m_img_handset = ControlCreator::CreateImage(this, kScreen, 0x43000283);
    if (m_img_handset) m_img_handset->SetVisibility(false);
    m_txt_loading1 = ControlCreator::CreateText(this, kScreen, 0x45100668);
    m_txt_loading2 = ControlCreator::CreateText(this, kScreen, 0x45100669);
    m_loading_conn = new VLoadingCtrl(12, 1000, 0x40101ebe, 0x3001191);
    AddChild(m_loading_conn);

    m_right_container = ControlCreator::CreateDynamicItem(this, kScreen, 0x1000af2);
    m_left_call_container = ControlCreator::CreateDynamicItem(this, kScreen, 0x1000acc);
    m_unavailable_branch = ControlCreator::CreateDynamicItem(this, kScreen, 0x1000aba);

    // Right active call interactive overlay buttons (single-call layout).
    m_right_call_btns[0] = ControlCreator::CreateSelectButton(this, kScreen, 0x40101f10, 0x179, 0x10e, 0x81, 0x45, 1);
    m_right_call_btns[1] = ControlCreator::CreateSelectButton(this, kScreen, 0x40101f15, 0x1fa, 0x10e, 0x81, 0x45, 1);
    m_right_call_btns[2] = ControlCreator::CreateSelectButton(this, kScreen, 0x40101f1a, 0x27b, 0x10e, 0x81, 0x45, 0);
    m_right_call_btns[3] = ControlCreator::CreateSelectButton(this, kScreen, 0x40101f08, 0x179, 0x10e, 0xc2, 0x45, 1);
    m_right_call_btns[4] = ControlCreator::CreateSelectButton(this, kScreen, 0x40101f0d, 0x23b, 0x10e, 0xc1, 0x45, 0);
    m_right_call_btns[5] = ControlCreator::CreateSelectButton(this, kScreen, 0x40101f05, 0x179, 0x10e, 0x183, 0x45, 0);
    if (m_right_call_btns[0]) {
        connect(m_right_call_btns[0], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallHoldClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_right_call_btns[1]) {
        connect(m_right_call_btns[1], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallMuteClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_right_call_btns[2]) {
        connect(m_right_call_btns[2], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallHangupClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_right_call_btns[3]) {
        connect(m_right_call_btns[3], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallPrivateClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_right_call_btns[4]) {
        connect(m_right_call_btns[4], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallHangupClicked(Item*, int32_t, int32_t, int32_t)));
    }
    if (m_right_call_btns[5]) {
        connect(m_right_call_btns[5], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallHangupClicked(Item*, int32_t, int32_t, int32_t)));
    }

    // Build VCallInterActiveCtrl for right active call overlay.
    TextItemContainer r_names[2];
    r_names[0].push_back(new IgdtTextItem(0x683));
    r_names[0].push_back(new IgdtTextItem(0x684));
    r_names[1].push_back(new IgdtTextItem(0x688));
    r_names[1].push_back(new IgdtTextItem(0x689));
    ImageItemContainer r_types;
    r_types.push_back(ControlCreator::CreateImage(kScreen, 0x4300027e));
    r_types.push_back(ControlCreator::CreateImage(kScreen, 0x43000280));
    DynamicItemContainer r_dur_infos;
    r_dur_infos.push_back(ControlCreator::CreateDynamicItem(kScreen, 0x1000afc));
    r_dur_infos.push_back(ControlCreator::CreateDynamicItem(kScreen, 0x1000b0a));
    TextItemContainer r_dur_times;
    r_dur_times.push_back(new IgdtTextItem(0x687));
    r_dur_times.push_back(new IgdtTextItem(0x68c));
    LoadingCtrlContainer r_anims;
    r_anims.push_back(new VLoadingCtrl(0x17, 0x398, 0x40101f04, 0x30011cf));
    r_anims.push_back(new VLoadingCtrl(0x17, 0x398, 0x40101f1d, 0x30011e9));
    ButtonContainer r_btns[2];
    for (int i = 0; i < 6; ++i) r_btns[0].push_back(m_right_call_btns[i]);
    DynamicItemContainer r_btn_nums;
    r_btn_nums.push_back(ControlCreator::CreateDynamicItem(kScreen, 0x1000afd));
    r_btn_nums.push_back(ControlCreator::CreateDynamicItem(kScreen, 0x1000b0b));
    VDynamicItem* r_cont = ControlCreator::CreateDynamicItem(kScreen, 0x1000afb);
    m_right_call = new VCallInterActiveCtrl(r_names, r_types, r_dur_infos, r_dur_times, r_anims, r_btns, r_btn_nums, r_cont);
    AddChild(m_right_call);

    // Top 3rd-call overlay chrome (hidden by default).
    ControlCreator::CreateComposite(this, kScreen, 0x40101f3a, 518, 9, 3, 60, 2);
    ControlCreator::CreateComposite(this, kScreen, 0x40101f39, 0, 0, 800, 145, 3);
    IgdtButton* top_btn = ControlCreator::CreateButton(this, kScreen, 0x40101f3b, 521, 0, 208, 78, 0);
    if (top_btn) {
        connect(top_btn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCallHangupClicked(Item*, int32_t, int32_t, int32_t)));
    }
    hmi_wrapper_igdt_set_branch(0x1000b19, 1);
    hmi_wrapper_igdt_set_branch(0x1000b1a, 1);
}

// 0x00080da4 VPhoneMainPage::~VPhoneMainPage
VPhoneMainPage::~VPhoneMainPage() {}

// 0x00081fd0 VPhoneMainPage::Start
void VPhoneMainPage::Start() {
    SetScreenId(kScreen);
    VBasePage::Start();
    InitDataToDynamicWare();
    UpdateAppLinkButton();
}

// Stock 0x0007bd70 (VPhoneMainPage::End; no decompile export)
void VPhoneMainPage::Stop() {
    if (m_loading_conn) m_loading_conn->SetActive(false);
    if (m_right_call) m_right_call->SetInterActiveStatus(VCallInterActiveCtrl::kStatusHidden);
    VBasePage::Stop();
}

// Stock 0x0007bdc0 (VPhoneMainPage::PushBack; no decompile export)
void VPhoneMainPage::Pause() {
    VBasePage::Pause();
}

// 0x0007e0ec VPhoneMainPage::PopFront
void VPhoneMainPage::Resume() {
    VBasePage::Resume();
    InitDataToDynamicWare();
}

// 0x00082000 VPhoneMainPage::ReceiveMsg
void VPhoneMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20)) {
        InitDataToDynamicWare();
    } else if (msg.type == kDisplayMsgAudio) {
        UpdateCallOverlay();
    }
}

// 0x00081f64 VPhoneMainPage::InitDataToDynamicWare
void VPhoneMainPage::InitDataToDynamicWare() {
    hmi_wrapper_igdt_set_branch(0x1000aba, 0);
    UpdateUnavailableState();
    UpdateLeftHeader();
    UpdateNetworkStatus();
    UpdateControlBar();
    UpdateRightContainer();
}

// 0x0007c458 VPhoneMainPage::UpdateAppLinkButton
void VPhoneMainPage::UpdateAppLinkButton() {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region != 1 && region != 2) {
        hmi_wrapper_igdt_set_branch(0x1000abb, 0);
        if (m_btn_link) m_btn_link->SetSelectIndex(3);
        return;
    }
    hmi_wrapper_igdt_set_branch(0x1000abb, 0);
    if (m_btn_link) {
        m_btn_link->SetText(0, "");
        m_btn_link->SetSelectIndex(0);
    }
}

// 0x0007a6f0 VPhoneMainPage::UpdateUnavailableState
void VPhoneMainPage::UpdateUnavailableState() {
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    hmi_wrapper_igdt_set_text_id(0x68f, 0x10eeb);
    hmi_wrapper_igdt_set_text_id(0x690, 0x10f32);
    if (lang == 2 || lang == 3 || lang == 4) hmi_wrapper_igdt_set_text_id(0x691, 0x10f8c);
    hmi_wrapper_igdt_set_text_id(0x692, 0xfc0f);
    if (lang == 4) {
        hmi_wrapper_igdt_set_text_id(0x693, 0xfc2f);
        hmi_wrapper_igdt_set_text_id(0x694, 0xfc46);
    }
    hmi_wrapper_igdt_set_text_id(0x695, 0xfc53);
    VBTProxy* bt = VBTProxy::Instance();
    const uint16_t mode = bt->IsBtPairing() ? 1 : 0;
    if (m_unavailable_branch) m_unavailable_branch->SetDynIndex(mode);
}

// 0x0007a8c4 VPhoneMainPage::UpdateLeftHeader
void VPhoneMainPage::UpdateLeftHeader() {
    const BtState state = VBTProxy::Instance()->GetState();
    if (!state.powered) {
        if (m_txt_loading1) m_txt_loading1->SetText("", 0);
        if (m_txt_loading2) m_txt_loading2->SetText("", 0);
        if (m_loading_conn) m_loading_conn->SetActive(false);
        if (m_btn_tel_phone) m_btn_tel_phone->SetVisibility(false);
        if (m_btn_no_phone) m_btn_no_phone->SetVisibility(false);
        return;
    }
    if (m_btn_tel_phone) m_btn_tel_phone->SetVisibility(true);
    if (m_btn_no_phone) m_btn_no_phone->SetVisibility(true);
    if (const BtDevice* hfp = state.Connected(kBtProfileHfp)) {
        hmi_wrapper_igdt_set_branch(0x1000acd, 0);
        if (m_loading_conn) m_loading_conn->SetActive(false);
        if (m_btn_tel_phone) {
            m_btn_tel_phone->SetMaxWidth(0x14f);
            if (IgdtTextItem* t = m_btn_tel_phone->GetTextItem(0)) t->SetWidthDelta(static_cast<int16_t>(-110));
            m_btn_tel_phone->SetImgIndex(0);
            m_btn_tel_phone->SetText(0, hfp->name.empty() ? "Unname Phone" : hfp->name.c_str());
        }
        return;
    }
    hmi_wrapper_igdt_set_branch(0x1000acd, 1);
    if (m_btn_no_phone) m_btn_no_phone->SetText(0, 0x103d6);
    hmi_wrapper_igdt_set_x(0x45100663, 0x2b);
}

// 0x0007c6d4 VPhoneMainPage::UpdateNetworkStatus
void VPhoneMainPage::UpdateNetworkStatus() {
    const BtState state = VBTProxy::Instance()->GetState();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (!state.powered) {
        hmi_wrapper_igdt_set_branch(0x1000ad4, 3);
        hmi_wrapper_igdt_set_text_utf8(0x660, "");
        hmi_wrapper_igdt_set_text_id(0x661, 0xfd1c);
        return;
    }
    if (!state.Connected(kBtProfileHfp)) {
        if (lang == 1) {
            hmi_wrapper_igdt_set_branch(0x1000ad4, 3);
            hmi_wrapper_igdt_set_text_utf8(0x661, "");
            hmi_wrapper_igdt_set_text_id(0x660, 0x1049e);
        } else if (lang == 3) {
            hmi_wrapper_igdt_set_branch(0x1000ad4, 5);
            hmi_wrapper_igdt_set_text_id(0x665, 0x1049e);
            hmi_wrapper_igdt_set_text_id(0x666, 0x1052a);
            hmi_wrapper_igdt_set_text_id(0x667, 0x10560);
        } else if (lang == 4) {
            hmi_wrapper_igdt_set_branch(0x1000ad4, 4);
            hmi_wrapper_igdt_set_text_id(0x662, 0x1049e);
            hmi_wrapper_igdt_set_text_id(0x663, 0x1052a);
        } else {
            hmi_wrapper_igdt_set_branch(0x1000ad4, 4);
            hmi_wrapper_igdt_set_text_id(0x662, 0x1049e);
        }
        return;
    }
    if (state.signal == 0 || state.signal == 0xff) {
        hmi_wrapper_igdt_set_branch(0x1000ad4, 1);
        hmi_wrapper_igdt_set_text_id(0x65c, 0x102ab);
        hmi_wrapper_igdt_set_text_utf8(0x65d, "");
    } else {
        hmi_wrapper_igdt_set_branch(0x1000ad4, 0);
        hmi_wrapper_igdt_set_text_utf8(0x65b, "");
    }
}

// 0x0007fcb0 VPhoneMainPage::UpdateControlBar
void VPhoneMainPage::UpdateControlBar() {
    const BtState state = VBTProxy::Instance()->GetState();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    int32_t link_shift = 0;
    if (region == 0) {
        if (m_btn_link) m_btn_link->SetVisibility(true);
    } else {
        if (m_btn_link) {
            m_btn_link->SetVisibility(false);
            link_shift = m_btn_link->GetWidth() - 12;
        }
    }
    if (m_btn_setup) m_btn_setup->SetVisibility(true);
    if (m_btn_dial) m_btn_dial->SetVisibility(false);
    if (m_btn_pb) m_btn_pb->SetVisibility(false);
    if (m_btn_call_list) m_btn_call_list->SetVisibility(false);
    if (m_btn_sms) m_btn_sms->SetVisibility(false);
    if (m_btn_voice) m_btn_voice->SetVisibility(false);

    const bool hfp = state.powered && state.Connected(kBtProfileHfp) != 0;
    if (!hfp) {
        if (m_btn_setup) m_btn_setup->SetTouchArea(0x84 - link_shift, 0x18c, 0x29c + link_shift, 0x54);
        return;
    }

    int32_t x = 0x7c - link_shift;
    if (m_btn_dial) {
        m_btn_dial->SetVisibility(true);
        m_btn_dial->SetX(x);
        m_btn_dial->SetTouchArea(x, 0x18c, 0x70, 0x54);
        x += 0x70;
    }
    if (m_btn_pb && (state.Connected(0x10) != 0 || !state.contacts.empty())) {
        m_btn_pb->SetVisibility(true);
        m_btn_pb->SetX(x);
        m_btn_pb->SetTouchArea(x, 0x18c, 0x70, 0x54);
        x += 0x70;
    }
    if (m_btn_call_list) {
        m_btn_call_list->SetVisibility(true);
        m_btn_call_list->SetX(x);
        m_btn_call_list->SetTouchArea(x, 0x18c, 0x70, 0x54);
        m_btn_call_list->SetSelectIndex(1);
        m_btn_call_list->SetText(1, "");
        x += 0x70;
    }
    if (m_btn_voice && state.voice_dial) {
        m_btn_voice->SetVisibility(true);
        m_btn_voice->SetX(x);
        m_btn_voice->SetTouchArea(x, 0x18c, 0x70, 0x54);
        x += 0x70;
    }
    if (m_btn_setup) {
        m_btn_setup->SetTouchArea(x, 0x18c, 800 - x, 0x54);
    }
}

// 0x00081f00 VPhoneMainPage::UpdateRightContainer
void VPhoneMainPage::UpdateRightContainer() {
    const BtState state = VBTProxy::Instance()->GetState();
    if (!state.powered) {
        if (m_right_container) m_right_container->SetDynIndex(0);
        if (m_btn_discon_phone) {
            m_btn_discon_phone->SetVisibility(true);
            m_btn_discon_phone->SetImgIndex(static_cast<uint32_t>(-1));
            m_btn_discon_phone->SetText(0, 0xfcc3);
        }
        if (m_left_call_container) m_left_call_container->SetDynIndex(0);
        return;
    }
    if (!state.Connected(kBtProfileHfp)) {
        if (m_right_container) m_right_container->SetDynIndex(0);
        if (m_btn_discon_phone) {
            m_btn_discon_phone->SetVisibility(true);
            m_btn_discon_phone->SetImgIndex(0);
            m_btn_discon_phone->SetText(0, 0x10455);
        }
        if (m_left_call_container) m_left_call_container->SetDynIndex(0);
        return;
    }
    if (m_btn_discon_phone) m_btn_discon_phone->SetVisibility(false);
    const BtCall* call = state.CurrentCall();
    if (!call || call->state == 5) {
        UpdatePresetButtons();
        if (m_right_container) m_right_container->SetDynIndex(1);
        if (m_left_call_container) m_left_call_container->SetDynIndex(0);
        if (m_right_call) m_right_call->SetInterActiveStatus(VCallInterActiveCtrl::kStatusHidden);
    } else {
        if (m_right_container) m_right_container->SetDynIndex(2);
        UpdateCallOverlay();
    }
}

// 0x000812a0 VPhoneMainPage::UpdatePresetButtons
void VPhoneMainPage::UpdatePresetButtons() {
    const BtState state = VBTProxy::Instance()->GetState();
    for (int i = 0; i < 4; ++i) {
        VEditFavoriteButtonCtrl* tile = m_presets[i];
        if (!tile) continue;
        const BtContact* fav = 0;
        for (size_t j = 0; j < state.favorites.size(); ++j) {
            if (state.favorites[j].index == static_cast<uint16_t>(i + 1)) {
                fav = &state.favorites[j];
                break;
            }
        }
        if (fav && (!fav->name.empty() || !fav->numbers.empty())) {
            tile->SetImg(0, 0);
            tile->SetText(2, "");
            const QString name = QString::fromUtf8(fav->name.c_str());
            const QString num = fav->numbers.empty() ? QString() : QString::fromUtf8(fav->numbers[0].c_str());
            tile->SetText(name, QString(), num, state.sort_method);
        } else {
            tile->SetImg(0, static_cast<uint32_t>(-1));
            char idx_str[8];
            snprintf(idx_str, sizeof(idx_str), "%d", i + 1);
            tile->SetText(2, idx_str);
            tile->SetText(0, 0x10394);
            tile->SetText(1, 0x103b3);
        }
    }
}

// Stock 0x0007c740 (VPhoneMainPage::DoUpdateCallOverlay; no decompile export)
void VPhoneMainPage::UpdateCallOverlay() {
    const BtState state = VBTProxy::Instance()->GetState();
    const BtCall* call = state.CurrentCall();
    if (!call || !m_right_call) return;
    m_right_call->SetInterActiveStatus(VCallInterActiveCtrl::kStatusSingle);
    m_right_call->SetBtnNum(call->state == 1 ? 2 : 0);
    m_right_call->SetCallNumType(-1);
    const QString name = QString::fromUtf8(call->name.c_str());
    const QString num = QString::fromUtf8(call->number.c_str());
    m_right_call->SetCallName(1, num, name, QString(), num, state.sort_method);
    char dur[16] = "";
    if (call->seconds > 0) {
        snprintf(dur, sizeof(dur), "%u:%02u", static_cast<unsigned>(call->seconds / 60),
                 static_cast<unsigned>(call->seconds % 60));
    }
    m_right_call->SetDurationInfo(call->state, dur);
    if (m_right_call_btns[0]) m_right_call_btns[0]->SetSelectIndex(2);
    if (m_right_call_btns[1]) {
        m_right_call_btns[1]->SetSelectIndex(
            state.private_audio ? (VAudioProxy::Instance()->GetMuteStatus() == 0 ? 3 : 2) : 4);
    }
}

// 0x0007aee8 VPhoneMainPage::OnMirrlinkClicked
void VPhoneMainPage::OnMirrlinkClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->InsertPage(8);
}

// Stock 0x0007a65c (VPhoneMainPage::OnDialClicked; no decompile export)
void VPhoneMainPage::OnDialClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x06);
}

// Stock 0x0007a6ac (VPhoneMainPage::OnPbClicked; no decompile export)
void VPhoneMainPage::OnPbClicked(Item*, int32_t, int32_t, int32_t) {
    VPhoneData::Instance()->SetFavoriteEditMode(false, 0);
    VDisplayProxy::Instance()->PushPage(VPhoneData::Instance()->GetPhoneContactPageId());
}

// Stock 0x0007a738 (VPhoneMainPage::OnCallListClicked; no decompile export)
void VPhoneMainPage::OnCallListClicked(Item*, int32_t, int32_t, int32_t) {
    VPhoneData::Instance()->SetFavoriteEditMode(false, 0);
    VDisplayProxy::Instance()->PushPage(VPhoneData::Instance()->GetPhoneCallstackPageId());
}

// Stock 0x0007a7b4 (VPhoneMainPage::OnSmsClicked; no decompile export)
void VPhoneMainPage::OnSmsClicked(Item*, int32_t, int32_t, int32_t) {}

// Stock 0x0007a804 (VPhoneMainPage::OnVoiceClicked; no decompile export)
void VPhoneMainPage::OnVoiceClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x25));
    VDisplayProxy::Instance()->PushPage(0x6c);
}

// Stock 0x0007a820 (VPhoneMainPage::OnSetupClicked; no decompile export)
void VPhoneMainPage::OnSetupClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x66);
}

// Stock 0x0007a968 (VPhoneMainPage::OnUserBtnClicked; no decompile export)
void VPhoneMainPage::OnUserBtnClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x6a);
}

// Stock 0x0007aa38 (VPhoneMainPage::OnNoPhoneBtnClicked; no decompile export)
void VPhoneMainPage::OnNoPhoneBtnClicked(Item*, int32_t, int32_t, int32_t) {
    OnFindPhoneBtnClicked(0, 0, 0, 0);
}

// Stock 0x0007aa68 (VPhoneMainPage::OnFindPhoneBtnClicked; no decompile export)
void VPhoneMainPage::OnFindPhoneBtnClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    if (!state.powered) {
        VDisplayProxy::Instance()->PushPage(0x5d);
        return;
    }
    if (state.paired.empty()) {
        bt->SetBtSourcePage(kScreen);
        VDisplayProxy::Instance()->PushPage(0x07);
    } else {
        VDisplayProxy::Instance()->PushPage(0x6a);
    }
}

void VPhoneMainPage::DialFavorite(int slot) {
    const BtState state = VBTProxy::Instance()->GetState();
    for (size_t j = 0; j < state.favorites.size(); ++j) {
        if (state.favorites[j].index == static_cast<uint16_t>(slot) && !state.favorites[j].numbers.empty()) {
            VBTProxy::Instance()->SendCommand(BtDialCommand(state.favorites[j].numbers[0]));
            return;
        }
    }
    EditFavorite(slot);
}

void VPhoneMainPage::EditFavorite(int slot) {
    VPhoneData::Instance()->SetFavoriteEditMode(true, slot);
    VDisplayProxy::Instance()->PushPage(VPhoneData::Instance()->GetPhoneContactPageId());
}

void VPhoneMainPage::OnPreset1Clicked(Item*, int32_t, int32_t, int32_t) { DialFavorite(1); }
void VPhoneMainPage::OnPreset2Clicked(Item*, int32_t, int32_t, int32_t) { DialFavorite(2); }
void VPhoneMainPage::OnPreset3Clicked(Item*, int32_t, int32_t, int32_t) { DialFavorite(3); }
void VPhoneMainPage::OnPreset4Clicked(Item*, int32_t, int32_t, int32_t) { DialFavorite(4); }
void VPhoneMainPage::OnPreset1LongPress(Item*, int32_t, int32_t) { EditFavorite(1); }
void VPhoneMainPage::OnPreset2LongPress(Item*, int32_t, int32_t) { EditFavorite(2); }
void VPhoneMainPage::OnPreset3LongPress(Item*, int32_t, int32_t) { EditFavorite(3); }
void VPhoneMainPage::OnPreset4LongPress(Item*, int32_t, int32_t) { EditFavorite(4); }

// 0x0007bc08 VPhoneMainPage::OnCallHangupClicked
void VPhoneMainPage::OnCallHangupClicked(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x0c));
}

// 0x0007e570 VPhoneMainPage::OnCallMuteClicked
void VPhoneMainPage::OnCallMuteClicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t next = (VAudioProxy::Instance()->GetMuteStatus() == 0) ? 0 : 1;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x10, &next, 1));
}

void VPhoneMainPage::OnCallPrivateClicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t next = VBTProxy::Instance()->GetState().private_audio ? 0 : 1;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x11, &next, 1));
}

void VPhoneMainPage::OnCallHoldClicked(Item*, int32_t, int32_t, int32_t) {
    const uint8_t next = VBTProxy::Instance()->GetState().private_audio ? 0 : 1;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x11, &next, 1));
}
