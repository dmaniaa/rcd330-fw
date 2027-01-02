// Stock source: display/page/etm/vetmmain.cpp
#include "display/page/etm/vetmmain.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmMain = 0x39;

void StyleEtmButton(IgdtButton* btn, CompositeItem* cursor) {
    if (!btn) return;
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (cursor) btn->SetCursor(cursor);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x001b277c VETMMainPage::VETMMainPage
VETMMainPage::VETMMainPage()
    : m_list(0),
      m_title(0),
      m_btn_back(0),
      m_btn_restore(0),
      m_btn_cancel(0),
      m_scrollbar(0),
      m_screenshot_mode(1),
      m_restore_prompt(0) {
    SetScreenId(kScrEtmMain);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42102032, 3, tint);
    TintSoundItems(0x42102028, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmMain, 0x40100578, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateComposite(this, kScrEtmMain, 0x40100f7f, 0, 0, 800, 0xbc, 3);
    ControlCreator::CreateComposite(this, kScrEtmMain, 0x40100f80, 0x4e, 0x3c, 0x283, 3, 0);

    m_btn_cancel = ControlCreator::CreateButton(this, kScrEtmMain, 0x40100f81, 0x47, 0x39, 0x149, 0x45, 1);
    m_btn_restore = ControlCreator::CreateButton(this, kScrEtmMain, 0x40100f87, 400, 0x39, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCancelClicked()));
    }
    if (m_btn_restore) {
        if (IgdtTextItem* t = m_btn_restore->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_restore, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnRestoreClicked()));
    }

    ControlCreator::CreateComposite(this, kScrEtmMain, 0x40100f7d, 0, 0x3d, 800, 0x0c, 1);
    m_title = new IgdtTextItem(0x34b);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000571,
                                static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateComposite(this, kScrEtmMain, 0x40100d66, 0, 0x3f, 800, 0x19b, 3);
    m_scrollbar = Scrollbar::CreateDefault();
    if (m_scrollbar) AddChild(m_scrollbar);

    CompositeItem* cursor = ControlCreator::CreateComposite(kScrEtmMain, 0x40100f7c, 0x16, 0x3f, 0x2ad, 0x47, 3);
    if (cursor) AddChild(cursor);

    static const uint32_t kBtnTags[7] = {
        0x40100f4c, 0x40100f52, 0x40100f58, 0x40100f5e, 0x40100f64, 0x40100f6a, 0x40100f70
    };
    static const int32_t kBtnY[7] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193, 0x1d7};
    static const char* const kSlots[8] = {
        SLOT(OnBtnVersionsClicked()),
        SLOT(OnBtnHardwareClicked()),
        SLOT(OnBtnRadioMonitorClicked()),
        SLOT(OnBtnMediaMonitorClicked()),
        SLOT(OnBtnSoftSystemClicked()),
        SLOT(OnBtnResetPersistenceClicked()),
        SLOT(OnBtnResetEngineeringClicked()),
        SLOT(OnBtnScreenShotModeClicked()),
    };

    ItemContainer items;
    for (int i = 0; i < 7; ++i) {
        IgdtButton* btn = ControlCreator::CreateButton(kScrEtmMain, kBtnTags[i], 0x16, kBtnY[i], 0x2ad, 0x47, 1);
        StyleEtmButton(btn, cursor);
        if (btn) {
            connect(btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kSlots[i]);
            items.push_back(btn);
        }
    }
    VSelectButtonCtrl* shot =
        ControlCreator::CreateSelectButton(kScrEtmMain, 0x40100f76, 0x16, 0x21b, 0x2ad, 0x47, 1);
    StyleEtmButton(shot, cursor);
    if (shot) {
        connect(shot, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kSlots[7]);
        items.push_back(shot);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x40100f4b, 0x40100d66, 0x44, -3);
    AddChild(m_list);
}

// 0x001b11c8 VETMMainPage::~VETMMainPage
VETMMainPage::~VETMMainPage() {}

// 0x001b1c44 VETMMainPage::UpdateData
void VETMMainPage::UpdateData() {
    hmi_wrapper_igdt_set_branch(0x1000572, 0);
    hmi_wrapper_igdt_set_branch(0x1000574, 1);
    hmi_wrapper_igdt_set_branch(0x1000576, 1);

    UpdateButtonState();

    if (m_title) m_title->SetText("Engineering Testmode", 0);
    static const char* const kLabels[8] = {
        "Versions",
        "Hardware",
        "Radio Monitor",
        "Media Monitor",
        "Software System",
        "Reset Persistence Memory",
        "Reset Engineering Settings",
        "Screen Shot Mode",
    };
    if (m_list) {
        for (int i = 0; i < 8; ++i) {
            if (IgdtButton* btn = dynamic_cast<IgdtButton*>(m_list->GetItem(i))) {
                btn->SetText(0, kLabels[i]);
            }
        }
    }
    if (m_btn_cancel) m_btn_cancel->SetText(0, "Cancel");
    if (m_btn_restore) m_btn_restore->SetText(0, "Restore");
    m_restore_prompt = 0;
}

// 0x001b1728 VETMMainPage::UpdateScreenShot
void VETMMainPage::UpdateScreenShot() {
    // Stock 0x00050b88 reads VDisplayProxy +0x4e (mapped to GetPopupConsumedKey in this port).
    m_screenshot_mode = VDisplayProxy::Instance()->GetPopupConsumedKey() ? 1 : 0;
    if (!m_list) return;
    if (VSelectButtonCtrl* shot = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(7))) {
        shot->SetSelectIndex(m_screenshot_mode ? 1 : 0);
    }
}

// 0x001b1a4c VETMMainPage::UpdateButtonState
void VETMMainPage::UpdateButtonState() {
    if (!m_list) return;
    // TODO(phase3i): pass real VCarPlayProxy call state (0x0032d4f0) once ported.
    const bool disabled = EtmRadioMonitorDisabled(
        VAudioProxy::Instance()->GetAudioMode(),
        VBTProxy::Instance()->GetCallNum(),
        0);
    if (IgdtButton* radio = dynamic_cast<IgdtButton*>(m_list->GetItem(2))) {
        radio->SetState(disabled ? 2 : 0);
    }
}

// 0x001b2544 VETMMainPage::Start
void VETMMainPage::Start() {
    SetActive(true);
    if (m_list) m_list->UpdateList();
    UpdateData();
    UpdateScreenShot();
    VCursorLogic::Instance()->ClearCursor(true);
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x001b16e4 (outside Ghidra export): VETMMainPage::Stop
void VETMMainPage::Stop() {
    VBasePage::Stop();
}

// 0x001b1a4c VETMMainPage::ReceiveMsg
void VETMMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt) {
        if ((msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 9) {
            UpdateButtonState();
        }
    } else if (msg.type == kDisplayMsgAudio || msg.type == 0x10) {
        if (msg.grp == 0xc3 && msg.sub >= 9 && msg.sub <= 12) {
            UpdateButtonState();
        }
    }
}

// Vtable slot 0x10c at 0x001b2678 (outside Ghidra export): VETMMainPage::RREUpHandler
void VETMMainPage::RREUpHandler() {
    if (m_restore_prompt) return;
    VBasePage::RREUpHandler();
}

// Vtable slot 0x110 at 0x001b26cc (outside Ghidra export): VETMMainPage::RREDnHandler
void VETMMainPage::RREDnHandler() {
    if (m_restore_prompt) return;
    VBasePage::RREDnHandler();
}

// 0x001b2720 VETMMainPage::RREPushHandler
void VETMMainPage::RREPushHandler(int state) {
    if (m_restore_prompt) return;
    VBasePage::RREPushHandler(state);
}

// 0x001b1254 VETMMainPage::OnBtnBackClicked
void VETMMainPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->ReturnFromEtm();
}

// 0x001b1508 VETMMainPage::OnBtnVersionsClicked
void VETMMainPage::OnBtnVersionsClicked() {
    VDisplayProxy::Instance()->PushPage(EtmMainTargetScreen(0));
}

// 0x001b151c VETMMainPage::OnBtnHardwareClicked
void VETMMainPage::OnBtnHardwareClicked() {
    VPowerProxy::Instance()->onSendGetHardwareInfo();
    VDisplayProxy::Instance()->PushPage(EtmMainTargetScreen(1));
}

// 0x001b1538 VETMMainPage::OnBtnRadioMonitorClicked
void VETMMainPage::OnBtnRadioMonitorClicked() {
    VDisplayProxy::Instance()->PushPage(EtmMainTargetScreen(2));
}

// 0x001b154c VETMMainPage::OnBtnMediaMonitorClicked
void VETMMainPage::OnBtnMediaMonitorClicked() {
    VDisplayProxy::Instance()->PushPage(EtmMainTargetScreen(3));
}

// 0x001b1560 VETMMainPage::OnBtnSoftSystemClicked
void VETMMainPage::OnBtnSoftSystemClicked() {
    VDisplayProxy::Instance()->PushPage(EtmMainTargetScreen(4));
}

// 0x001b1574 VETMMainPage::OnBtnResetPersistenceClicked
void VETMMainPage::OnBtnResetPersistenceClicked() {
    hmi_wrapper_igdt_set_branch(0x1000572, 1);
    hmi_wrapper_igdt_set_branch(0x1000573, 0);
    m_restore_prompt = 1;
}

// 0x001b15a8 VETMMainPage::OnBtnResetEngineeringClicked
void VETMMainPage::OnBtnResetEngineeringClicked() {
    hmi_wrapper_igdt_set_branch(0x1000572, 1);
    hmi_wrapper_igdt_set_branch(0x1000573, 1);
    m_restore_prompt = 1;
}

// 0x001b15dc VETMMainPage::OnBtnScreenShotModeClicked
void VETMMainPage::OnBtnScreenShotModeClicked() {
    m_screenshot_mode ^= 1;
    VDisplayProxy::Instance()->SetPopupConsumedKey(m_screenshot_mode != 0);
    if (!m_list) return;
    if (VSelectButtonCtrl* shot = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(7))) {
        shot->SetSelectIndex(m_screenshot_mode ? 1 : 0);
    }
}

// 0x001b1264 VETMMainPage::OnBtnCancelClicked
void VETMMainPage::OnBtnCancelClicked() {
    hmi_wrapper_igdt_set_branch(0x1000572, 0);
    m_restore_prompt = 0;
}

// 0x001b1288 VETMMainPage::OnBtnRestoreClicked
void VETMMainPage::OnBtnRestoreClicked() {
    const int clicked = m_list ? m_list->GetClickedIndex() : -1;
    if (clicked == 5) {
        VPSSProxy::Instance()->ResetFactoryCategory(1);
    } else if (clicked == 6) {
        static const uint8_t kDefaultEtmSetting[0x1a] = {
            0x01, 0x01, 0x06, 0x06, 0x0a, 0xe8, 0x0e, 0x5c, 0x24, 0x00,
            0x0f, 0x00, 0x3c, 0x28, 0x21, 0x50, 0x01, 0x32, 0x78, 0x00,
            0xf4, 0x01, 0x06, 0x0a, 0x0a, 0x00,
        };
        VAudioProxy::Instance()->onSetLoudnessCmd(1);
        VBTProxy::Instance()->onSetEtmAuthBlockCmd(1);
        VDisplayProxy::Instance()->SetPopupConsumedKey(true);
        VPowerProxy::Instance()->onSendResetEtmSettingCmd();
        VAMFMProxy::Instance()->OnSendItem32Opera(kDefaultEtmSetting, 0x1a);
        VDisplayProxy::Instance()->SetMeasurementMode(true);
        m_screenshot_mode = 1;
        // TODO(phase3i): reset VAndroidAutoProxy (0x00384fd0/0x00384fc0) and
        // VMirrorLinkProxy (0x000dd700/0x000dd580/0x000dd570) flags once ported.
        VDisplayProxy::Instance()->SetCarPlayDds(true);
        VPowerProxy::Instance()->onSendBrightnessValueToVIP(0xff);
        if (m_list) {
            if (VSelectButtonCtrl* shot = dynamic_cast<VSelectButtonCtrl*>(m_list->GetItem(7))) {
                shot->SetSelectIndex(1);
            }
        }
    }
    hmi_wrapper_igdt_set_branch(0x1000572, 0);
    m_restore_prompt = 0;
}

// 0x001b1104 VETMMainPage::IgdtKeyHandler
unsigned VETMMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmMain, ev->code);
}
