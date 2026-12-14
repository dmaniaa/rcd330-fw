// Stock source: display/page/popup/vincomingcallpop.cpp
#include "display/page/popup/vincomingcallpop.h"

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xb9;
const uint8_t kSlot = 0x2f;

} // namespace

// 0x00126014 VIncomingCallPop::IgdtKeyHandler
unsigned VIncomingCallPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    if (MediaPopupKeyCloses(kPopupKeysApp, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        VAudioProxy* audio = VAudioProxy::Instance();
        const uint8_t mode = audio->GetAudioMode();
        if (mode == 0x0e || mode == 0x11 || mode == 9) audio->RemoveAudioMode(mode);
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
    return 0;
}

// 0x00126214 VIncomingCallPop::VIncomingCallPop
VIncomingCallPop::VIncomingCallPop()
    : m_has_incoming(0),
      m_call_state(0),
      m_mute_state(2),
      m_content_bg(0),
      m_content_divider(0),
      m_content_divider2(0),
      m_text_name(0),
      m_text_incoming(0),
      m_incoming_icon(0),
      m_button_divider1(0),
      m_button_divider2(0),
      m_btn_call(0),
      m_btn_mic_mute(0),
      m_btn_hangup(0) {
    m_content_bg = ControlCreator::CreateComposite(this, kScreen, 0x401024c3, 0x5b, 0, 0x26a, 0xd0, 3);
    if (m_content_bg) m_content_bg->SetSize(0x26a, 0xd0);
    m_content_divider = ControlCreator::CreateComposite(this, kScreen, 0x401024c4, 0xaa, 0x51, 0x1cb, 3, 1);
    if (m_content_divider) m_content_divider->SetSize(0x1cb, 3);
    m_content_divider2 = ControlCreator::CreateComposite(this, kScreen, 0x401024c5, 0xaa, 0x51, 0x1cb, 3, 0);
    if (m_content_divider2) {
        m_content_divider2->SetSize(0x1cb, 3);
        m_content_divider2->SetVisibility(false);
    }
    m_text_name = new IgdtTextItem(0x98a);
    if (m_text_name) m_text_name->SetText("", 0);
    AddChild(m_text_name);
    m_text_incoming = new IgdtTextItem(0x98b);
    if (m_text_incoming) m_text_incoming->SetText("", 0);
    AddChild(m_text_incoming);
    m_incoming_icon = ControlCreator::CreateDynamicItem(this, kScreen, 0x430002ab);
    if (m_incoming_icon) m_incoming_icon->SetDynIndex(0);
    m_button_divider1 = ControlCreator::CreateComposite(this, kScreen, 0x401024c6, 0x140, 0x5c, 3, 0x29, 2);
    if (m_button_divider1) m_button_divider1->SetSize(3, 0x29);
    m_button_divider2 = ControlCreator::CreateComposite(this, kScreen, 0x401024c7, 0x1d9, 0x5c, 3, 0x29, 2);
    if (m_button_divider2) m_button_divider2->SetSize(3, 0x29);
    m_btn_call = ControlCreator::CreateButton(this, kScreen, 0x401024c8, 0xab, 0x54, 0x98, 0x39, 0);
    if (m_btn_call) {
        m_btn_call->SetVisibility(true);
        connect(m_btn_call, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCallClicked()));
    }
    m_btn_mic_mute = ControlCreator::CreateSelectButton(this, kScreen, 0x401024cc, 0x143, 0x54, 0x99, 0x39, 0);
    if (m_btn_mic_mute) {
        m_btn_mic_mute->SetVisibility(true);
        m_btn_mic_mute->SetSelectIndex(1);
        connect(m_btn_mic_mute, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnMicMuteClicked()));
    }
    m_btn_hangup = ControlCreator::CreateButton(this, kScreen, 0x401024d0, 0x1dc, 0x54, 0x98, 0x39, 0);
    if (m_btn_hangup) {
        m_btn_hangup->SetVisibility(true);
        connect(m_btn_hangup, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnHangupClicked()));
    }
}

// 0x00126b14 VIncomingCallPop::~VIncomingCallPop
VIncomingCallPop::~VIncomingCallPop() {}

// 0x00126b98 VIncomingCallPop::Start
void VIncomingCallPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_set_state(0x3001342, 0);
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x00126bd0 VIncomingCallPop::Stop
void VIncomingCallPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// Stock 0x00126c04 (VIncomingCallPop::OnReceiveMsg; no decompile export)
void VIncomingCallPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f && msg.len == 4) {
        UpdatePopup();
    } else if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20)) {
        if (msg.sub == 0x07 || msg.sub == 0x08) {
            UpdatePopup();
        } else if (msg.sub == 0x09) {
            VBTProxy::Instance()->SetRejectingFlag(false);
            UpdatePopup();
            if (VBTProxy::Instance()->GetCallNum() == 0) VDisplayProxy::Instance()->ClosePage(kSlot);
        }
    }
}

// 0x00126cb0 VIncomingCallPop::OnCallClicked
bool VIncomingCallPop::OnCallClicked() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const BtCall* incoming = state.IncomingCall();
    bt->SendCommand(BtIncomingCallCommand(incoming ? incoming->state : 5, true));
    bt->SetAcceptingFlag(true);
    return true;
}

// 0x00126cd4 VIncomingCallPop::OnMicMuteClicked
bool VIncomingCallPop::OnMicMuteClicked() {
    m_mute_state = (m_mute_state == 1) ? 2 : 1;
    if (m_btn_mic_mute) m_btn_mic_mute->SetSelectIndex(m_mute_state == 1 ? 1 : 0);
    VAudioProxy* audio = VAudioProxy::Instance();
    const uint8_t mode = audio->GetAudioMode();
    if (mode == 0x0e || mode == 0x11 || mode == 9) audio->RemoveAudioMode(mode);
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00126d6c VIncomingCallPop::OnHangupClicked
bool VIncomingCallPop::OnHangupClicked() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const BtCall* incoming = state.IncomingCall();
    bt->SendCommand(BtIncomingCallCommand(incoming ? incoming->state : 5, false));
    bt->SetRejectingFlag(true);
    UpdatePopup();
    bt->SetRejectingFlag(false);
    return true;
}

// 0x00126110 VIncomingCallPop::InitDataToDynamicWare
void VIncomingCallPop::InitDataToDynamicWare() {
    if (m_text_name) m_text_name->SetText("", 0);
    if (m_text_incoming) m_text_incoming->SetText("", 0);
    const bool muted = VAudioProxy::Instance()->GetMuteStatus() == 0;
    m_mute_state = muted ? 1 : 2;
    if (m_btn_mic_mute) m_btn_mic_mute->SetSelectIndex(muted ? 1 : 0);
    UpdatePopup();
}

// 0x00125d48 VIncomingCallPop::UpdatePopup
void VIncomingCallPop::UpdatePopup() {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const BtCall* call = state.IncomingCall();
    if (!call) call = state.CurrentCall();
    m_has_incoming = (state.Connected(kBtProfileHfp) != 0) ? 1 : 0;
    m_call_state = call ? call->state : 0;
    if (!m_has_incoming || !call) return;
    const std::string& label = !call->name.empty() ? call->name : call->number;
    if (m_text_name) {
        if (label.empty()) m_text_name->SetText(0x10097);
        else m_text_name->SetText(label.c_str(), 0);
    }
    if (m_text_incoming && m_call_state == 5) {
        m_text_incoming->SetText(bt->GetRejectingFlag() ? 0x0fdf6u : 0x0ff23u);
    }
    if (m_incoming_icon) m_incoming_icon->SetDynIndex(0);
    const bool muted = VAudioProxy::Instance()->GetMuteStatus() == 0;
    m_mute_state = muted ? 1 : 2;
    if (m_btn_mic_mute) m_btn_mic_mute->SetSelectIndex(muted ? 1 : 0);
}
