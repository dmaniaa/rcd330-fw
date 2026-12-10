// Stock source: display/page/media/vmedia_btactivecall_pop.cpp
#include "display/page/media/vmedia_btactivecall_pop.h"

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

const char kFile[] = "display/page/media/vmedia_btactivecall_pop.cpp";
const uint8_t kScreen = 0x7f;
const uint8_t kPopActiveCall = 0x1c;
const int kAutoCloseTicks = 0xfa;
const uint32_t kStrCallInProgress = 0xd534;  // "This function is not available when a call is in progress."
const uint32_t kStrCallInProgress2 = 0xd5f4;
const unsigned kLineTextIds[6] = {0x7be, 0x7bf, 0x7c0, 0x7c1, 0x7c2, 0x7c3};
const char* const kLineNames[6] = {
    "m_Textline1", "m_Textline2", "m_Textline3", "m_Textline4", "m_Textline5", "m_Textline6",
};
const int kLineLogLines[6] = {0xb4, 0xb8, 0xbc, 0xc0, 0xc4, 200};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x00249c1c vmedia_btactivecall_pop::IgdtKeyHandler
// Name is ours.
unsigned vmedia_btactivecall_pop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kPopActiveCall);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00249e38 vmedia_btactivecall_pop::vmedia_btactivecall_pop
vmedia_btactivecall_pop::vmedia_btactivecall_pop() : m_counting(0), m_ticks(0), m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401021cc, 0, -3, 800, 0x5a, 3);
    if (!m_background) {
        LogNull("m_background", "vmedia_btactivecall_pop", 0xa9);
    } else {
        m_background->SetSize(800, 0x5a);
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
    }
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) {
            LogNull(kLineNames[i], "vmedia_btactivecall_pop", kLineLogLines[i]);
            continue;
        }
        m_lines[i]->SetText("", 0);
    }
    for (int i = 0; i < 6; ++i) {
        AddChild(m_lines[i]);
    }
}

// 0x00249b00 vmedia_btactivecall_pop::~vmedia_btactivecall_pop
vmedia_btactivecall_pop::~vmedia_btactivecall_pop() {}

// 0x00249e10 vmedia_btactivecall_pop::Start
void vmedia_btactivecall_pop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x00249ad8 (no decompile export).
void vmedia_btactivecall_pop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00249b90 vmedia_btactivecall_pop::TouchScreenHandler
void vmedia_btactivecall_pop::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    if (type != 5 || !IsActive()) return;
    VDisplayProxy::Instance()->ForceClosePage(kPopActiveCall);
}

// Stock 0x00249ac8 (no decompile export): empty.
void vmedia_btactivecall_pop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x00249bb8 vmedia_btactivecall_pop::UpdateHeadlineDisplay
void vmedia_btactivecall_pop::UpdateHeadlineDisplay() {
    if (m_counting == 0) return;
    if (++m_ticks == kAutoCloseTicks) VDisplayProxy::Instance()->ClosePage(kPopActiveCall);
}

// 0x00249c98 vmedia_btactivecall_pop::InitDataToDynamicWare
void vmedia_btactivecall_pop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    const int language = VDisplayProxy::Instance()->GetLanguage();
    if (language == 0 || language == 1) {
        m_lines[0]->SetText(kStrCallInProgress);
        m_background->SetSize(800, 0x5a);
    } else if (language == 2 || language == 3 || language == 4) {
        m_lines[0]->SetText(kStrCallInProgress);
        m_lines[1]->SetText(kStrCallInProgress2);
        m_background->SetSize(800, 0x82);
    }
    m_counting = 1;
}
