// Stock source: display/page/media/vpopup_com.cpp
#include "display/page/media/vpopup_com.h"

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const char kFile[] = "display/page/media/vpopup_com.cpp";
const uint8_t kScreen = 0x00;
const int kTickMs = 1000;
const char* const kLineNames[6] = {
    "m_Textline1", "m_Textline2", "m_Textline3", "m_Textline4", "m_Textline5", "m_Textline6",
};
const int kLineLogLines[6] = {0x199, 0x19d, 0x1a1, 0x1a5, 0x1a9, 0x1ad};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x00140358 vpopup_com::IgdtKeyHandler
// Name is ours. Unlike the other media popups, the key goes back to IGDT
// only when the current message has a popup to close.
unsigned vpopup_com::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    const int platform = VPowerProxy::Instance()->GetPlatformType();
    if (!MediaPopupKeyCloses(kPopupKeysCommon, key, state, platform)) return 0;
    const uint8_t pop = PopupComPopForMessage(VPageManager::Instance()->GetPopupMessage());
    if (pop == 0) return 0;
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ForceClosePage(pop);
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00141a08 vpopup_com::vpopup_com
vpopup_com::vpopup_com()
    : m_msg(VPageManager::Instance()->GetPopupMessage()), m_counting(0), m_count(0), m_background(0), m_timer(0) {
    ControlCreator::CreateCompositeBackground(this, kScreen, 0x40100000, 0, 0, 800, 0x1e0, 3);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40100001, 0, -3, 800, 0x5a, 3);
    if (!m_background) {
        LogNull("m_background", "vpopup_com", 0x18e);
    } else {
        m_background->SetSize(800, 0x5a);
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(static_cast<unsigned>(i));
    }
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) {
            LogNull(kLineNames[i], "vpopup_com", kLineLogLines[i]);
            continue;
        }
        m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00141fe4 vpopup_com::~vpopup_com
vpopup_com::~vpopup_com() {
    delete m_timer;
    m_timer = 0;
}

// 0x00142098 vpopup_com::Start
void vpopup_com::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    delete m_timer;
    m_timer = new QTimer(0);
    connect(m_timer, SIGNAL(timeout()), this, SLOT(OnTimeOut()));
    m_timer->start(kTickMs);
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// 0x0014213c vpopup_com::Stop
void vpopup_com::Stop() {
    VBasePage::Stop();
    m_counting = 0;
    m_count = 0;
    if (m_timer && m_timer->isActive()) m_timer->stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00142194 vpopup_com::TouchScreenHandler
// A release anywhere closes the message's popup.
void vpopup_com::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    if (type != 5 || !IsActive()) return;
    const uint8_t pop = PopupComPopForMessage(m_msg);
    if (pop != 0) VDisplayProxy::Instance()->ForceClosePage(pop);
}

// Stock 0x00142188 (no decompile export): empty.
void vpopup_com::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// Stock 0x00142f04 (no decompile export): empty (no status line).
void vpopup_com::UpdateHeadlineDisplay() {}

// 0x001404c0 vpopup_com::InitDataToDynamicWare
void vpopup_com::InitDataToDynamicWare() {
    ShowMessage(false);
}

// 0x00142238 vpopup_com::RefreshDataToDynamicWare
// Name is ours.
void vpopup_com::RefreshDataToDynamicWare() {
    ShowMessage(true);
}

// The shared body of 0x001404c0 / 0x00142238 (texts from
// PopupComMessageText). Name is ours.
void vpopup_com::ShowMessage(bool refresh) {
    if (m_background) m_background->SetSize(800, 0x5a);
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    const PopupComText t = PopupComMessageText(m_msg, VDisplayProxy::Instance()->GetLanguage(), refresh);
    m_counting = 1;
    m_count = t.count;
    for (int i = 0; i < 2; ++i) {
        if (t.line_id[i] != 0 && m_lines[i]) m_lines[i]->SetText(t.line_id[i]);
    }
    for (int i = 0; i < 3; ++i) {
        if (t.utf8[i] != 0 && m_lines[i]) m_lines[i]->SetText(t.utf8[i], 0);
    }
    if (t.bg_height != 0x5a && m_background) m_background->SetSize(800, t.bg_height);
}

// 0x00142f08 vpopup_com::OnTimeOut
void vpopup_com::OnTimeOut() {
    if (m_counting == 0) return;
    if (--m_count > 0) return;
    VPageManager* pages = VPageManager::Instance();
    m_msg = pages->GetPopupMessage();
    VAudioProxy* audio = VAudioProxy::Instance();
    const PopupComTimeout r = PopupComOnTimeout(m_msg, audio->IsMediaDeviceAvailable(3) != 0,
                                                audio->IsMediaDeviceAvailable(2) != 0,
                                                audio->IsMediaDeviceAvailable(1) != 0);
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (r.new_message != 0) {
        pages->SetPopupMessage(r.new_message);
        m_msg = r.new_message;
        RefreshDataToDynamicWare();
        display->ShowPopPage(r.show_pop);
    }
    if (r.close_pop != 0) display->ClosePage(r.close_pop);
}
