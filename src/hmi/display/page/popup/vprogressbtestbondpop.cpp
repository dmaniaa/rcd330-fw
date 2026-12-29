// Stock source: display/page/popup/vprogressbtestbondpop.cpp
#include "display/page/popup/vprogressbtestbondpop.h"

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

const uint8_t kScreen = 0xd2;
const uint8_t kSlot = 0x56;
const unsigned kLineTextIds[6] = {0xa0d, 0xa0e, 0xa0f, 0xa10, 0xa11, 0xa12};

} // namespace

unsigned VProgressBTEstBondPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0017fb3c VProgressBTEstBondPop::VProgressBTEstBondPop
VProgressBTEstBondPop::VProgressBTEstBondPop()
    : m_backgroundline(0), m_background(0), m_btnCancel(0), m_DImgWaiting(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x421055c7; tag <= 0x421055d2; ++tag) hmi_wrapper_igdt_set_color(tag, color);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102551, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102552, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102553, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10078e, 0x30014a8);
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

// 0x001805c8 VProgressBTEstBondPop::~VProgressBTEstBondPop
VProgressBTEstBondPop::~VProgressBTEstBondPop() {}

// 0x0018064c VProgressBTEstBondPop::Start
void VProgressBTEstBondPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x00180674 VProgressBTEstBondPop::End
void VProgressBTEstBondPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0018076c VProgressBTEstBondPop::OnCancelClicked
bool VProgressBTEstBondPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0017f288 VProgressBTEstBondPop::InitDataToDynamicWare
void VProgressBTEstBondPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x16278);
    }
    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(0x16287);
    if (m_lines[1]) m_lines[1]->SetText(name.constData(), 0);
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    if (m_btnCancel) m_btnCancel->SetY(0x61);
}
