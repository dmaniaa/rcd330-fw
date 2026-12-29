// Stock source: display/page/popup/vprogresspkreqpop.cpp
#include "display/page/popup/vprogresspkreqpop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xcf;
const uint8_t kSlot = 0x53;
const unsigned kLineTextIds[6] = {0x9f8, 0x9f9, 0x9fa, 0x9fb, 0x9fc, 0x9fd};

} // namespace

// 0x001a3574 VProgressPKReqPop::IgdtKeyHandler
unsigned VProgressPKReqPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001a4238 VProgressPKReqPop::VProgressPKReqPop
VProgressPKReqPop::VProgressPKReqPop()
    : m_backgroundline(0), m_background(0), m_btnCancel(0), m_DImgWaiting(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x42105573; tag <= 0x4210557e; ++tag) hmi_wrapper_igdt_set_color(tag, color);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102539, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010253a, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x4010253b, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10078e, 0x300149c);
    if (m_DImgWaiting) {
        m_DImgWaiting->SetActive(true);
        AddChild(m_DImgWaiting);
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001a4cb4 VProgressPKReqPop::~VProgressPKReqPop
VProgressPKReqPop::~VProgressPKReqPop() {}

// 0x001a4d38 VProgressPKReqPop::Start
void VProgressPKReqPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x001a4d60 VProgressPKReqPop::End
void VProgressPKReqPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001a4e58 VProgressPKReqPop::OnCancelClicked
bool VProgressPKReqPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// Inlined into 0x001a4d38 VProgressPKReqPop::Start in stock.
void VProgressPKReqPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x15f51);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x19e);
    if (m_lines[1]) m_lines[1]->SetText(0x15f60);
    if (m_lines[2]) m_lines[2]->SetText(0x1a1);
    if (m_lines[3]) m_lines[3]->SetText(0x15fcb);
    if (m_background) m_background->SetSize(800, 0x134);
    if (m_backgroundline) m_backgroundline->SetY(0xb4);
    if (m_btnCancel) m_btnCancel->SetY(0xb1);
}
