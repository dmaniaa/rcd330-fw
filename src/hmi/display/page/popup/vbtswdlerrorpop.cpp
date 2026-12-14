// Stock source: display/page/popup/vbtswdlerrorpop.cpp
#include "display/page/popup/vbtswdlerrorpop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x8e;
const uint8_t kSlot = 0x42;
const unsigned kLineTextIds[6] = {0x826, 0x827, 0x828, 0x829, 0x82a, 0x82b};

} // namespace

// 0x0018b860 VBTSwdlErrorPop::IgdtKeyHandler
unsigned VBTSwdlErrorPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0018bc9c VBTSwdlErrorPop::VBTSwdlErrorPop
VBTSwdlErrorPop::VBTSwdlErrorPop() : m_backgroundline(0), m_background(0), m_btn_retry(0), m_btn_cancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010223c, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xe4);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010223d, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(100);
    m_btn_cancel = ControlCreator::CreateButton(this, kScreen, 0x4010223e, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        m_btn_cancel->SetY(0x61);
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btn_retry = ControlCreator::CreateButton(this, kScreen, 0x40102244, 400, 0x39, 0x149, 0x45, 1);
    if (m_btn_retry) {
        m_btn_retry->SetY(0x61);
        if (IgdtTextItem* t = m_btn_retry->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_retry, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnRetryClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0018c55c VBTSwdlErrorPop::~VBTSwdlErrorPop
VBTSwdlErrorPop::~VBTSwdlErrorPop() {}

// 0x0018c5e0 VBTSwdlErrorPop::Start
void VBTSwdlErrorPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// Stock 0x0018c608 (VBTSwdlErrorPop::Stop; no decompile export)
void VBTSwdlErrorPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void VBTSwdlErrorPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0018c630 VBTSwdlErrorPop::OnCancelClicked
bool VBTSwdlErrorPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0018c648 VBTSwdlErrorPop::OnRetryClicked
bool VBTSwdlErrorPop::OnRetryClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    VBTProxy::Instance()->SendSwDownloadMode(1);
    return true;
}

// 0x0018b914 VBTSwdlErrorPop::InitDataToDynamicWare
void VBTSwdlErrorPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_cancel) {
        m_btn_cancel->SetVisibility(true);
        m_btn_cancel->SetText(0, 0x1219c);
    }
    if (m_btn_retry) {
        m_btn_retry->SetVisibility(true);
        m_btn_retry->SetText(0, 0x121ab);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x121dd);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btn_retry) m_btn_retry->SetY(0x39);
        if (m_btn_cancel) m_btn_cancel->SetY(0x39);
    } else if (lang == 0 || lang == 2) {
        if (m_lines[1]) m_lines[1]->SetText(0x1226f);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btn_retry) m_btn_retry->SetY(0x61);
        if (m_btn_cancel) m_btn_cancel->SetY(0x61);
    } else if (lang == 3 || lang == 4) {
        if (m_lines[1]) m_lines[1]->SetText(0x1226f);
        if (m_lines[2]) m_lines[2]->SetText(0x122c1);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btn_retry) m_btn_retry->SetY(0x89);
        if (m_btn_cancel) m_btn_cancel->SetY(0x89);
    }
}
