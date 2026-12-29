// Stock source: display/page/popup/vprogressbtbondingpkverifypop.cpp
#include "display/page/popup/vprogressbtbondingpkverifypop.h"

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

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xd0;
const uint8_t kSlot = 0x54;
const unsigned kLineTextIds[6] = {0x9ff, 0xa00, 0xa01, 0xa02, 0xa03, 0xa04};

} // namespace

unsigned VBTBondingPkVerifyPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00180f90 VBTBondingPkVerifyPop::VBTBondingPkVerifyPop
VBTBondingPkVerifyPop::VBTBondingPkVerifyPop()
    : m_backgroundline(0), m_background(0), m_btnCancel(0), m_DImgWaiting(0) {
    uint32_t color = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
    }
    for (uint32_t tag = 0x4210558f; tag <= 0x4210559a; ++tag) hmi_wrapper_igdt_set_color(tag, color);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102541, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102542, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102543, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_DImgWaiting = new VLoadingCtrl(12, 1000, 0x10078e, 0x30014a0);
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

// 0x001819f8 VBTBondingPkVerifyPop::~VBTBondingPkVerifyPop
VBTBondingPkVerifyPop::~VBTBondingPkVerifyPop() {}

// 0x00181a7c VBTBondingPkVerifyPop::Start
void VBTBondingPkVerifyPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x00181aa4 VBTBondingPkVerifyPop::End
void VBTBondingPkVerifyPop::Stop() {
    VBasePage::Stop();
    if (m_DImgWaiting) m_DImgWaiting->SetActive(false);
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00181b50 VBTBondingPkVerifyPop::OnCancelClicked
bool VBTBondingPkVerifyPop::OnCancelClicked() {
    VBTProxy::Instance()->ConfirmPair(false);
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x001807c4 VBTBondingPkVerifyPop::InitDataToDynamicWare
void VBTBondingPkVerifyPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x1604a);
    }
    const QByteArray pin = VBTProxy::Instance()->GetPasskeyString().toUtf8();
    if (m_lines[0]) m_lines[0]->SetText(pin.constData(), 0);
    if (m_lines[1]) m_lines[1]->SetText(0x16059);
    if (m_lines[2]) m_lines[2]->SetText(0x160cc);
    if (VDisplayProxy::Instance()->GetLanguage() == 1) {
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    } else {
        if (m_lines[3]) m_lines[3]->SetText(0x16140);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnCancel) m_btnCancel->SetY(0xb1);
    }
}
