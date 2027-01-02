// Stock source: display/page/etm/vetmandroidautomain.cpp
#include "display/page/etm/vetmandroidautomain.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/page/base/pagemanager.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmAndroidAuto = 0x29;

} // namespace

// 0x003a09e8 VETMAndroidAutoMain::VETMAndroidAutoMain
VETMAndroidAutoMain::VETMAndroidAutoMain()
    : m_list(0),
      m_headline(0),
      m_btn_back(0) {
    SetScreenId(kScrEtmAndroidAuto);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101bf0, 3, tint);
    TintSoundItems(0x42101be7, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmAndroidAuto, 0x40100d2c, 0, 0x3d, 800, 0x0c, 1);

    m_headline = new IgdtTextItem(0x2d5);
    m_headline->SetText("Android Auto", 0);
    AddChild(m_headline);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10004ab,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmAndroidAuto, 0x40100d2a, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmAndroidAuto, 0x40100d2b, 0x16, 0x3f, 0x2f6, 0x47, 3);

    ItemContainer items;
    IgdtButton* btn_ver =
        ControlCreator::CreateButton(kScrEtmAndroidAuto, 0x40100d0e, 0x16, 0x3f, 0x2f6, 0x47, 1);
    VSelectButtonCtrl* btn_video =
        ControlCreator::CreateSelectButton(kScrEtmAndroidAuto, 0x40100d14, 0x16, 0x83, 0x2f6, 0x47, 1);
    VSelectButtonCtrl* btn_dds =
        ControlCreator::CreateSelectButton(kScrEtmAndroidAuto, 0x40100d19, 0x16, 199, 0x2f6, 0x47, 1);
    IgdtButton* btn_drive =
        ControlCreator::CreateButton(kScrEtmAndroidAuto, 0x40100d1e, 0x16, 0x10b, 0x2f6, 0x47, 1);
    IgdtButton* btn_devs =
        ControlCreator::CreateButton(kScrEtmAndroidAuto, 0x40100d24, 0x16, 0x14f, 0x2f6, 0x47, 1);

    IgdtButton* rows[5] = {btn_ver, btn_video, btn_dds, btn_drive, btn_devs};
    for (int i = 0; i < 5; ++i) {
        if (!rows[i]) continue;
        rows[i]->SetCursor(cursor);
        items.push_back(rows[i]);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100d0d, 0x40100d2a, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 5; ++i) {
        if (!rows[i]) continue;
        rows[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (i >= 1) {
            if (IgdtTextItem* t0 = rows[i]->GetTextItem(0)) {
                t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
        }
    }
    if (btn_drive) {
        if (IgdtTextItem* t1 = btn_drive->GetTextItem(1)) {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
    }
    if (btn_video) {
        connect(btn_video, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnVideoClicked()));
    }
    if (btn_dds) {
        connect(btn_dds, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDDSClicked()));
    }
    if (btn_drive) {
        connect(btn_drive, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDriveLevelClicked()));
    }
    if (btn_devs) {
        connect(btn_devs, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDevicesListClicked()));
    }
}

// 0x0039f960 VETMAndroidAutoMain::~VETMAndroidAutoMain
VETMAndroidAutoMain::~VETMAndroidAutoMain() {}

// 0x0039fe9c VETMAndroidAutoMain::GetVersionText
QString VETMAndroidAutoMain::GetVersionText() const {
    return QString::fromAscii("1.6");
}

// 0x0039fec0 VETMAndroidAutoMain::GetDriveLevelText
QString VETMAndroidAutoMain::GetDriveLevelText() const {
    uint8_t drive_level = 0;
    // TODO(phase3i): read VAndroidAutoProxy::GetDriveLevel (0x00385018) directly once ported.
    if (VPSSProxy* pss = VPSSProxy::Instance()) {
        pss->GetEtmAaOptions(0, 0, &drive_level);
    }
    char bits[6];
    EtmFormatAaDriveLevelBits(drive_level, bits);
    return QString::fromAscii(bits);
}

// 0x003a02f8 VETMAndroidAutoMain::UpdateData
void VETMAndroidAutoMain::UpdateData() {
    if (!m_list) return;
    uint8_t video_focus = 1;
    uint8_t dds_control = 1;
    // TODO(phase3i): read VAndroidAutoProxy flags (0x00384fd8 / 0x00384fc8) directly once ported.
    if (VPSSProxy* pss = VPSSProxy::Instance()) {
        pss->GetEtmAaOptions(&video_focus, &dds_control, 0);
    }

    if (IgdtButton* btn_ver = dynamic_cast<IgdtButton*>(m_list->GetItem(0))) {
        btn_ver->SetText(0, "Google Android Auto Receiver Library Version:");
        btn_ver->SetText(1, GetVersionText().toAscii().constData());
    }
    if (VSelectButtonCtrl* btn_video = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(1))) {
        btn_video->SetText(0, "Accepting Video Focus Requests");
        btn_video->SetSelectIndex(video_focus ? 1 : 0);
    }
    if (VSelectButtonCtrl* btn_dds = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(2))) {
        btn_dds->SetText(0, "DDS Control");
        btn_dds->SetSelectIndex(dds_control ? 1 : 0);
    }
    if (IgdtButton* btn_drive = dynamic_cast<IgdtButton*>(m_list->GetItem(3))) {
        btn_drive->SetText(0, "Drive Level");
        btn_drive->SetText(1, GetDriveLevelText().toAscii().constData());
    }
    if (IgdtButton* btn_devs = dynamic_cast<IgdtButton*>(m_list->GetItem(4))) {
        btn_devs->SetText(0, "Devices Preference Status List");
    }
}

// 0x003a09ac VETMAndroidAutoMain::Start
void VETMAndroidAutoMain::Start() {
    SetActive(true);
    if (m_list) m_list->TakeCursor();
    UpdateData();
    VBasePage::Start();
}

// VETMAndroidAutoMain::Stop (stock 0x0039fe5c, outside Ghidra export)
void VETMAndroidAutoMain::Stop() {
    VBasePage::Stop();
}

// 0x003a0984 VETMAndroidAutoMain::PushBack
void VETMAndroidAutoMain::Resume() {
    UpdateData();
    if (m_list) m_list->TakeCursor();
    VBasePage::Resume();
}

// 0x0039fe74 VETMAndroidAutoMain::PopFront
void VETMAndroidAutoMain::Pause() {
    if (m_list) m_list->ClearCursor();
    VBasePage::Pause();
}

// 0x0039f9ec VETMAndroidAutoMain::RREUpHandler
void VETMAndroidAutoMain::RREUpHandler() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmAndroidAuto) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    VCursorLogic::Instance()->RREUpHandler();
}

// 0x0039fa7c VETMAndroidAutoMain::RREDnHandler
void VETMAndroidAutoMain::RREDnHandler() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmAndroidAuto) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    VCursorLogic::Instance()->RREDnHandler();
}

// VETMAndroidAutoMain::RREPushHandler (stock 0x0039fb0c, outside Ghidra export)
void VETMAndroidAutoMain::RREPushHandler(int state) {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmAndroidAuto) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    VCursorLogic::Instance()->RREPushHandler(state);
}

// VETMAndroidAutoMain::ReceiveMsg (stock 0x0039fe98, outside Ghidra export)
void VETMAndroidAutoMain::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0039fba4 VETMAndroidAutoMain::OnBtnBackClicked
void VETMAndroidAutoMain::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmAndroidAuto);
}

// 0x0039fbb8 VETMAndroidAutoMain::OnBtnVideoClicked
void VETMAndroidAutoMain::OnBtnVideoClicked() {
    uint8_t video_focus = 1;
    uint8_t dds_control = 1;
    uint8_t drive_level = 0;
    // TODO(phase3i): update VAndroidAutoProxy video focus flag (0x00384fd0) once ported.
    if (VPSSProxy* pss = VPSSProxy::Instance()) {
        pss->GetEtmAaOptions(&video_focus, &dds_control, &drive_level);
        video_focus = video_focus ? 0 : 1;
        pss->OnSendPSSWriteETMAAOption(video_focus, dds_control, drive_level);
    }
    if (m_list) {
        if (VSelectButtonCtrl* btn = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(1))) {
            btn->SetSelectIndex(video_focus ? 1 : 0);
        }
    }
}

// 0x0039fcf4 VETMAndroidAutoMain::OnBtnDDSClicked
void VETMAndroidAutoMain::OnBtnDDSClicked() {
    uint8_t video_focus = 1;
    uint8_t dds_control = 1;
    uint8_t drive_level = 0;
    // TODO(phase3i): update VAndroidAutoProxy DDS flag (0x00384fc0) once ported.
    if (VPSSProxy* pss = VPSSProxy::Instance()) {
        pss->GetEtmAaOptions(&video_focus, &dds_control, &drive_level);
        dds_control = dds_control ? 0 : 1;
        pss->OnSendPSSWriteETMAAOption(video_focus, dds_control, drive_level);
    }
    if (m_list) {
        if (VSelectButtonCtrl* btn = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(2))) {
            btn->SetSelectIndex(dds_control ? 1 : 0);
        }
    }
}

// 0x0039fe34 VETMAndroidAutoMain::OnBtnDriveLevelClicked
void VETMAndroidAutoMain::OnBtnDriveLevelClicked() {
    VDisplayProxy::Instance()->PushPage(0x42);
}

// 0x0039fe48 VETMAndroidAutoMain::OnBtnDevicesListClicked
void VETMAndroidAutoMain::OnBtnDevicesListClicked() {
    VDisplayProxy::Instance()->PushPage(0x33);
}

// VETMAndroidAutoMain::IgdtKeyHandler (stock 0x0039f89c, outside Ghidra export)
unsigned VETMAndroidAutoMain::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmAndroidAuto, ev->code);
}
