// Stock source: display/page/tuner/vtunerautostore.cpp
#include "display/page/tuner/vtunerautostore.h"

#include <string.h>
#include <unistd.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/tuner/vtunerdata.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const char kFile[] = "display/page/tuner/vtunerautostore.cpp";
const uint8_t kScreen = 0xdd;
const uint8_t kPopAutoStore = 0x78;
const uint8_t kScrTuner = 0xf9;
const uint8_t kScrStorePreset = 0xfd;
const uint8_t kGrpAmfm = 0x6f;
const uint8_t kItemStatus = 0x3d;

const uint32_t kStrCancel = 0x1a535;              // 'Cancel'
const uint32_t kStrStoringAuto = 0x1a544;         // 'Storing automatically...'
const unsigned kLineTextIds[6] = {0xa54, 0xa55, 0xa56, 0xa57, 0xa58, 0xa59};
const char* const kLineNames[6] = {
    "m_Textline1", "m_Textline2", "m_Textline3", "m_Textline4", "m_Textline5", "m_Textline6",
};
const int kLineLogLines[6] = {0xc4, 200, 0xcc, 0xd0, 0xd4, 0xd8};

const int kInitTimeoutMs = 180000;  // 0x2bf20
const int kCancelPopupMs = 500;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

}  // namespace

// 0x001b0434 VTunerAutoStorePage::IgdtKeyHandler
// Name is ours.
unsigned VTunerAutoStorePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    if (key == 7 || key == 8 || key == 6 || key == 1) {
        return hmi_wrapper_igdt_release_key(key) ? 1u : 0u;
    }
    return 0;
}

// 0x001b05bc VTunerAutoStorePage::VTunerAutoStorePage
VTunerAutoStorePage::VTunerAutoStorePage()
    : m_bg_line(0), m_bg(0), m_btn_cancel(0), m_init_timer(0), m_cancel_timer(0) {
    memset(m_status, 0, sizeof(m_status));
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = 0;
    }

    m_bg = ControlCreator::CreateComposite(this, kScreen, 0x40102582, 0, 0, 800, 0xbc, 3);
    m_bg_line = ControlCreator::CreateComposite(this, kScreen, 0x40102583, 0x4e, 0x3c, 0x283, 3, 0);
    m_btn_cancel = ControlCreator::CreateButton(this, kScreen, 0x40102584, 0x47, 0x39, 0x292, 0x45, 1);

    if (!m_bg) {
        LogNull("m_background", "VTunerAutoStorePage", 0xaf);
    } else {
        m_bg->SetSize(800, 0xbc);
    }
    if (!m_bg_line) {
        LogNull("m_backgroundline", "VTunerAutoStorePage", 0xb4);
    } else {
        m_bg_line->SetY(0x3c);
    }
    if (!m_btn_cancel) {
        LogNull("m_btnCancel", "VTunerAutoStorePage", 0xb8);
    } else {
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }

    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (!m_lines[i]) {
            LogNull(kLineNames[i], "VTunerAutoStorePage", kLineLogLines[i]);
        } else {
            m_lines[i]->SetText("", 0);
            AddChild(m_lines[i]);
        }
    }

    m_init_timer = new QTimer(0);
    if (!m_init_timer) {
        LogNull("m_init_timer", "VTunerAutoStorePage", 0xe9);
    } else {
        m_init_timer->setSingleShot(true);
        connect(m_init_timer, SIGNAL(timeout()), this, SLOT(OnCancelClicked()));
    }
    connect(&m_cancel_timer, SIGNAL(timeout()), this, SLOT(OnCancelPopup()));
}

// 0x001b0e5c VTunerAutoStorePage::~VTunerAutoStorePage
VTunerAutoStorePage::~VTunerAutoStorePage() {
    delete m_init_timer;
    m_init_timer = 0;
}

// 0x001b0488 VTunerAutoStorePage::InitUI
// Name is ours.
void VTunerAutoStorePage::InitUI() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_cancel) {
        m_btn_cancel->SetVisibility(true);
        m_btn_cancel->SetText(0, kStrCancel);
    }
    if (m_lines[0]) {
        m_lines[0]->SetText(kStrStoringAuto);
    }
    if (m_bg) m_bg->SetSize(800, 0xbc);
    if (m_bg_line) m_bg_line->SetY(0x3c);
    if (m_btn_cancel) m_btn_cancel->SetY(0x39);
}

// 0x001b0f40 VTunerAutoStorePage::Start
void VTunerAutoStorePage::Start() {
    VBasePage::Start();
    InitUI();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    VAMFMProxy::Instance()->SetTunerPageActive(0);
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2 && m_init_timer) {
        m_init_timer->setInterval(kInitTimeoutMs);
        m_init_timer->start();
    }
}

// 0x001b0f9c VTunerAutoStorePage::Stop
void VTunerAutoStorePage::Stop() {
    VBasePage::Stop();
    if (m_init_timer && m_init_timer->isActive()) {
        m_init_timer->stop();
    }
    if (m_cancel_timer.isActive()) {
        m_cancel_timer.stop();
    }
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// Stock 0x001b0fe8 (vtable slot 0x100; no decompile export).
void VTunerAutoStorePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != kGrpAmfm || msg.sub != 0 || msg.len < 3 + kAmfmStatusLen) {
        return;
    }
    if (msg.data[0] != kItemStatus) {
        return;
    }
    const uint8_t prev_state = m_status[kAmfmStatusState];
    memcpy(m_status, msg.data + 1, kAmfmStatusLen);
    if (prev_state == 0 && m_status[kAmfmStatusState] == 0x0e) {
        VAMFMProxy::Instance()->OnInitAutoStoreCancelOpera();
        usleep(50000);
        VDisplayProxy::Instance()->ForceClosePage(kPopAutoStore);
        VDisplayProxy::Instance()->ForceShowScreen(kScrTuner);
    }
}

// 0x001b1088 VTunerAutoStorePage::OnCancelClicked
void VTunerAutoStorePage::OnCancelClicked() {
    VAMFMProxy::Instance()->OnInitAutoStoreCancelOpera();
    if (VPageManager::Instance()->IsScreenShown(kScrStorePreset)) {
        VTunerData::Instance()->SetSubPageFlag(1);
    }
    m_cancel_timer.setSingleShot(true);
    m_cancel_timer.start(kCancelPopupMs);
}

// 0x001b10d8 VTunerAutoStorePage::OnCancelPopup
void VTunerAutoStorePage::OnCancelPopup() {
    VDisplayProxy::Instance()->ForceClosePage(kPopAutoStore);
    VDisplayProxy::Instance()->ForceShowScreen(kScrTuner);
}
