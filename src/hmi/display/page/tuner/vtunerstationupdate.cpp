// Stock source: display/page/tuner/vtunerstationupdate.cpp
#include "display/page/tuner/vtunerstationupdate.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/tuner/vtunerdata.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const char kFile[] = "display/page/tuner/vtunerstationupdate.cpp";
const uint8_t kScrStationList = 0xfb;
const uint8_t kScreen = 0xfc;
const int kDisplayTimerMs = 120000;

// Hard keys (VKeyDriver codes).
const int kKeyRadio = 1;
const int kKeyMedia = 2;
const int kKeyVoice = 3;
const int kKeySetup = 4;
const int kKeyPhone = 5;

const uint32_t kStrTitleFm = 0x1aa73;
const uint32_t kStrTitleAm = 0x1a121;
const uint32_t kStrUpdating = 0x1a112;

// The 15 IGDT colour tags tinted by region / platform in the ctor (0x001738c8).
const uint32_t kTintTags[] = {0x42106ac1, 0x42106ac2, 0x42106ac3, 0x42106ac4, 0x42106ac5,
                              0x42106ac6, 0x42106ac7, 0x42106ac8, 0x42106ac9, 0x42106aca,
                              0x42106acb, 0x42106acc, 0x42106ab5, 0x42106ab6, 0x42106ab7};
const uint32_t kTintRegion2Platform1 = 0xffc00010;
const uint32_t kTintRegion2 = 0xff1e5aff;
const uint32_t kTintDefault = 0xffe6be00;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x001738c8 VTunerStationUpdatePage::VTunerStationUpdatePage
VTunerStationUpdatePage::VTunerStationUpdatePage()
    : mBtnBack(0), mBtnCancel(0), mLoading(0), m_back_pressed(0), m_cancel_on_stop(0) {
    uint32_t tint = kTintDefault;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kTintTags[i], tint);
    }

    ControlCreator::CreateComposite(this, kScreen, 0x40102fcc, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateComposite(this, kScreen, 0x40102fd3, 0, 0x3d, 800, 0xc, 1);

    mBtnBack = ControlCreator::CreateButton(this, kScreen, 0x40102fcd, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (!mBtnBack) {
        LogNull("mBtnBack", "VTunerStationUpdatePage", 0xf4);
    } else {
        connect(mBtnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    }

    mBtnCancel = ControlCreator::CreateButton(this, kScreen, 0x40102fd4, 0x275, 1, 0x5a, 0x3d, 1);
    if (!mBtnCancel) {
        LogNull("mBtnCancel", "VTunerStationUpdatePage", 0xfa);
    } else {
        connect(mBtnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnCancelClicked()));
    }

    IgdtTextItem* txt_head = new IgdtTextItem(0xda5);
    if (!txt_head) {
        LogNull("TxtHead", "VTunerStationUpdatePage", 0xff);
    } else {
        AddChild(txt_head);
        txt_head->SetText(VTunerData::Instance()->StationListFm() ? kStrTitleFm : kStrTitleAm);
    }

    mLoading = new VLoadingCtrl(0xc, 1000, 0x40102fda, 0x3001ac5);
    AddChild(mLoading);

    IgdtTextItem* txt_loading = new IgdtTextItem(0xda6);
    IgdtTextItem* txt_sub = new IgdtTextItem(0xda7);
    AddChild(txt_sub);
    if (!txt_loading) {
        LogNull("TxtLoading", "VTunerStationUpdatePage", 0x118);
    } else {
        AddChild(txt_loading);
        txt_loading->SetText(kStrUpdating);
        hmi_wrapper_igdt_set_y(0x45100d91, 0xdf);
    }

    connect(&m_display_timer, SIGNAL(timeout()), this, SLOT(OnDisplayTimeout()));
}

// 0x00173ff4 VTunerStationUpdatePage::~VTunerStationUpdatePage
VTunerStationUpdatePage::~VTunerStationUpdatePage() {}

// 0x00174090 VTunerStationUpdatePage::Start
void VTunerStationUpdatePage::Start() {
    VBasePage::Start();
    if (!mLoading) {
        LogNull("mLoading", "Start", 0x14e);
    } else {
        mLoading->SetActive(true);
    }
    m_display_timer.setSingleShot(true);
    m_display_timer.start(kDisplayTimerMs);
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// 0x00174154 VTunerStationUpdatePage::Stop
void VTunerStationUpdatePage::Stop() {
    VBasePage::Stop();
    if (m_cancel_on_stop != 0) {
        VAMFMProxy::Instance()->OnAutoStoreCancelOpera();
    }
    if (m_display_timer.isActive()) m_display_timer.stop();
    if (!mLoading) {
        LogNull("mLoading", "Stop", 0x16d);
    } else {
        mLoading->SetActive(false);
    }
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00174230 VTunerStationUpdatePage::OnReceiveMsg
void VTunerStationUpdatePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != 0x6f || msg.sub != 0) return;
    if (msg.data[0] != 0x40 || msg.len < 16) return;
    if (msg.data[13] == 2 && m_cancel_on_stop == 0) {
        if (m_back_pressed != 0) {
            VDisplayProxy::Instance()->RemovePage(kScrStationList);
        }
        if (VAudioProxy::Instance()->GetTunerMainPagePending() == 0) {
            VDisplayProxy::Instance()->RemovePage(kScreen);
        }
    }
}

// 0x001742f8 VTunerStationUpdatePage::OnBtnBackClicked
void VTunerStationUpdatePage::OnBtnBackClicked() {
    VAMFMProxy::Instance()->OnAutoStoreCancelOpera();
    m_back_pressed = 1;
}

// 0x00174314 VTunerStationUpdatePage::OnBtnCancelClicked
void VTunerStationUpdatePage::OnBtnCancelClicked() {
    if (!IsActive()) return;
    VAMFMProxy::Instance()->OnAutoStoreCancelOpera();
}

// 0x00174330 VTunerStationUpdatePage::OnDisplayTimeout
void VTunerStationUpdatePage::OnDisplayTimeout() {
    VDisplayProxy::Instance()->RemovePage(kScrStationList);
}

// 0x0017375c VTunerStationUpdatePage::IgdtKeyHandler
unsigned VTunerStationUpdatePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    if (key == kKeyRadio) {
        if (state == 4 || state == 6 || state == 8 || state == 9) {
            if (state == 4 || state == 9) {
                VAMFMProxy* amfm = VAMFMProxy::Instance();
                amfm->OnStationlistBackOpera();
                amfm->SetStationListFlag(0);
                VDisplayProxy::Instance()->RemovePage(kScrStationList);
            }
            VDisplayProxy::Instance()->RemovePage(kScreen);
            VAMFMProxy::Instance()->OnAutoStoreCancelOpera();
            return 0;
        }
    } else if (key == kKeyMedia) {
        VTunerStationUpdatePage* page =
            dynamic_cast<VTunerStationUpdatePage*>(VPageManager::Instance()->FindPage(kScreen));
        if (page && (state == 4 || state == 6 || state == 8 || state == 10)) {
            if (!VDisplayProxy::Instance()->GetPopupConsumedKey()) {
                page->SetCancelOnStop(1);
            }
        }
    } else if (key == kKeySetup) {
        VTunerStationUpdatePage* page =
            dynamic_cast<VTunerStationUpdatePage*>(VPageManager::Instance()->FindPage(kScreen));
        if (page) page->SetCancelOnStop(1);
        return 0;
    } else if (key == kKeyPhone) {
        if (VBTProxy::Instance()->IsPhoneFunctionAvailable()) {
            VTunerStationUpdatePage* page =
                dynamic_cast<VTunerStationUpdatePage*>(VPageManager::Instance()->FindPage(kScreen));
            if (page) page->SetCancelOnStop(1);
        } else {
            VAMFMProxy::Instance()->OnAutoStoreCancelOpera();
        }
    } else if (key == kKeyVoice) {
        if (VPowerProxy::Instance()->GetPlatformType() == 2) {
            VTunerStationUpdatePage* page =
                dynamic_cast<VTunerStationUpdatePage*>(VPageManager::Instance()->FindPage(kScreen));
            if (page) page->SetCancelOnStop(1);
            return 0;
        }
    }
    return 0;
}
