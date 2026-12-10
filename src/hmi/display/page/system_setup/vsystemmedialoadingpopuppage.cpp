// Stock source: display/page/system_setup/vsystemmedialoadingpopuppage.cpp
#include "display/page/system_setup/vsystemmedialoadingpopuppage.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const char kFile[] = "display/page/system_setup/vsystemmedialoadingpopuppage.cpp";
const uint8_t kScreen = 0xc9;
const uint8_t kPopLoading = 0x5f;
const uint32_t kIpodDevice = 4;          // mount popup device of the iPod
const int kIpodLoadingMs = 2000;
const uint32_t kStrLoadingDevice = 0xcf12;  // "Loading %1..."
const uint32_t kStrLoading = 0xcf03;        // "Loading..."

// The 12 IGDT colour tags tinted by region / platform in the ctor.
const uint32_t kTintTags[] = {0x42105521, 0x42105522, 0x42105523, 0x42105524, 0x42105525, 0x42105526,
                              0x42105527, 0x42105528, 0x42105529, 0x4210552a, 0x4210552b, 0x4210552c};
const uint32_t kTintRegion2Platform1 = 0xffc00010;
const uint32_t kTintRegion2 = 0xff1e5aff;
const uint32_t kTintDefault = 0xffe6be00;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x0015ee2c VSystemMediaLoadingPopupPage::IgdtKeyHandler
// Name is ours.
unsigned VSystemMediaLoadingPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysApp, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kPopLoading);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0015efc8 VSystemMediaLoadingPopupPage::VSystemMediaLoadingPopupPage
// DEVIATION: the brief expected VPopupLoading (0x00337110); stock builds a
// plain VLoadingCtrl here, and so does ours.
VSystemMediaLoadingPopupPage::VSystemMediaLoadingPopupPage()
    : m_unused70(1), m_background(0), m_DImgWaiting(0), m_Textline1(0), m_ipod_timer(0) {
    uint32_t tint = kTintDefault;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kTintTags[i], tint);
    }
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102525, 0, -3, 800, 0x5a, 3);
    if (!m_background) {
        LogNull("m_background", "VSystemMediaLoadingPopupPage", 0xf7);
    } else {
        m_background->SetSize(800, 0x5a);
    }
    m_DImgWaiting = new VLoadingCtrl(0xc, 1000, 0x10075e, 0x3001495);
    m_DImgWaiting->SetActive(true);
    AddChild(m_DImgWaiting);
    m_Textline1 = new IgdtTextItem(0x9e7);
    m_Textline1->SetText("", 0);
    AddChild(m_Textline1);
    VMediaProxy* media = VMediaProxy::Instance();
    if (media->GetIpodLoading() != 0 && media->GetMountPopupDevice() == kIpodDevice) {
        m_ipod_timer = new QTimer(0);
        connect(m_ipod_timer, SIGNAL(timeout()), this, SLOT(OnIpodLoadingTimeOut()));
    }
}

// 0x0015f50c VSystemMediaLoadingPopupPage::~VSystemMediaLoadingPopupPage
VSystemMediaLoadingPopupPage::~VSystemMediaLoadingPopupPage() {
    delete m_ipod_timer;
    m_ipod_timer = 0;
}

// 0x0015f654 VSystemMediaLoadingPopupPage::Start
void VSystemMediaLoadingPopupPage::Start() {
    VBasePage::Start();
    VDisplayProxy::Instance()->AddPopupRect(0, -3, 800, 0x5a);
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
    StartIpodLoadingTimer();
}

// 0x0015f700 VSystemMediaLoadingPopupPage::Stop
void VSystemMediaLoadingPopupPage::Stop() {
    VBasePage::Stop();
    if (!m_DImgWaiting) {
        LogNull("m_DImgWaiting", "Stop", 0x148);
    } else {
        m_DImgWaiting->SetActive(false);
    }
    VDisplayProxy::Instance()->ClearPopupRects();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
    StopIpodLoading();
}

// 0x0015f5d4 VSystemMediaLoadingPopupPage::TouchScreenHandler
void VSystemMediaLoadingPopupPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    if (type != 5 || !IsActive()) return;
    VMediaProxy::Instance()->SetMountPopupDevice(0);
    VDisplayProxy::Instance()->ForceClosePage(kPopLoading);
}

// Stock 0x0015f5c8 (no decompile export): empty.
void VSystemMediaLoadingPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// Stock 0x0015f60c (no decompile export): empty (no status line).
void VSystemMediaLoadingPopupPage::UpdateHeadlineDisplay() {}

// 0x0015eeac VSystemMediaLoadingPopupPage::InitDataToDynamicWare
// Name is ours.
void VSystemMediaLoadingPopupPage::InitDataToDynamicWare() {
    m_Textline1->SetText("", 0);
    const uint32_t device = LoadingPopupDeviceName(VMediaProxy::Instance()->GetMountPopupDevice());
    if (device != 0) {
        m_Textline1->SetTextArgIds(kStrLoadingDevice, device, kIgdtNoArg, kIgdtNoArg);
        return;
    }
    m_Textline1->SetText(kStrLoading);
    VDisplayProxy::Instance()->ForceClosePage(kPopLoading);
}

// 0x0015f610 VSystemMediaLoadingPopupPage::StartIpodLoadingTimer
// Name is ours.
void VSystemMediaLoadingPopupPage::StartIpodLoadingTimer() {
    if (!m_ipod_timer) return;
    if (m_ipod_timer->isActive()) m_ipod_timer->stop();
    if (VMediaProxy::Instance()->GetIpodLoading() == 0) return;
    m_ipod_timer->start(kIpodLoadingMs);
}

// 0x0015f6a8 VSystemMediaLoadingPopupPage::StopIpodLoading
// Name is ours.
void VSystemMediaLoadingPopupPage::StopIpodLoading() {
    if (m_ipod_timer && m_ipod_timer->isActive()) m_ipod_timer->stop();
    VMediaProxy* media = VMediaProxy::Instance();
    if (media->GetIpodLoading() == 0) return;
    media->SetIpodLoading(0);
    if (media->GetMountPopupDevice() == kIpodDevice) media->SendIpodLoadingEnd();
}

// 0x0015f7b0 VSystemMediaLoadingPopupPage::OnIpodLoadingTimeOut
void VSystemMediaLoadingPopupPage::OnIpodLoadingTimeOut() {
    StopIpodLoading();
    VDisplayProxy::Instance()->ForceClosePage(kPopLoading);
}
