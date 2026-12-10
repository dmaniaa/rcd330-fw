// Stock source: display/page/popup/vconfirmmixrepeatsubfolder.cpp
#include "display/page/popup/vconfirmmixrepeatsubfolder.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"
#include "display/page/media/vmediabrwpage.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const char kFile[] = "display/page/popup/vconfirmmixrepeatsubfolder.cpp";
const uint8_t kScreen = 0xb5;
const uint8_t kScrMediaBrowse = 0x4f;
const uint8_t kPopMixRepeatSubfolder = 0x1f;
const uint32_t kStrCancel = 0xd15a;
const uint32_t kStrActivate = 0xe972;
const uint32_t kStrLine1 = 0xd169;
const uint32_t kStrLine2 = 0xd22d;
const uint32_t kStrLine3 = 0xd2e0;

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return bg ? static_cast<ButtonBackground*>(bg) : 0;
}

// Languages 2, 3 and 4 lay the popup out lower, with a fourth line.
bool TallLanguage(int language) {
    return language == 2 || language == 3 || language == 4;
}

} // namespace

// 0x002bcce0 VComfirmMixRepeatSubfolder::IgdtKeyHandler
// Stock name: scr_popup_confirm_mix_repeat_subfolder_event_handler.
unsigned VComfirmMixRepeatSubfolder::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    log_simple("INFO", " ==== HMI ==== INFO: button_id = %d", key);
    printlog(3, "INFO", kFile, "scr_popup_confirm_mix_repeat_subfolder_event_handler", 0x3e,
             " ==== HMI ==== INFO: button_id = %d", key);
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysSetupShort, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kPopMixRepeatSubfolder);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x002bcf20 VComfirmMixRepeatSubfolder::VComfirmMixRepeatSubfolder
VComfirmMixRepeatSubfolder::VComfirmMixRepeatSubfolder()
    : m_pBtnCancel(0),
      m_pBtnActive(0),
      m_pTextline1(0),
      m_pTextline2(0),
      m_pTextline3(0),
      m_pTextline4(0),
      m_background(0),
      m_line(0) {
    ControlCreator::CreateComposite(this, kScreen, 0x40102480, 0, 0, 800, 0x1e0, 0);
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102482, 0, 0, 800, 0x10c, 3);
    m_line = ControlCreator::CreateComposite(this, kScreen, 0x40102484, 0x4e, 0x8c, 0x283, 3, 1);

    // STOCK-QUIRK: both button texts are children of the page as well as
    // of their button.
    CompositeBackground* cancel_bg =
        ControlCreator::CreateCompositeBackground(kScreen, 0x40102488, 0x47, 0x89, 0x149, 0x45, 1);
    IgdtTextItem* pTextCancel =
        new IgdtTextItem(0x4f, 0x8f, 0x139, 0x30, 0x971, 2, 0x42103ad9, 0x42103ada, 0x42103adb, 0x4510096b, 0, 0);
    AddChild(pTextCancel);
    m_pBtnCancel = new IgdtButton(0x47, 0x89, 0x149, 0x45, 0x40102486, 0, 0x40102487, 0x41000088,
                                  AsBackground(cancel_bg), pTextCancel, 0, 0x40102486);
    m_pBtnCancel->SetText(0, kStrCancel);
    connect(m_pBtnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnCancelClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_pBtnCancel);

    CompositeBackground* active_bg =
        ControlCreator::CreateCompositeBackground(kScreen, 0x40102491, 400, 0x89, 0x149, 0x45, 1);
    IgdtTextItem* pTextActive =
        new IgdtTextItem(0x198, 0x8f, 0x139, 0x30, 0x972, 2, 0x421053e9, 0x421053ea, 0x421053eb, 0x4510096c, 0, 0);
    AddChild(pTextActive);
    m_pBtnActive = new IgdtButton(400, 0x89, 0x149, 0x45, 0x4010248f, 0, 0x40102490, 0x41000089,
                                  AsBackground(active_bg), pTextActive, 0, 0x4010248f);
    m_pBtnActive->SetText(0, kStrActivate);
    connect(m_pBtnActive, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnActiveClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_pBtnActive);

    m_pTextline1 = new IgdtTextItem(0x970);
    m_pTextline1->SetText(kStrLine1);
    AddChild(m_pTextline1);
    m_pTextline2 = new IgdtTextItem(0x96f);
    m_pTextline2->SetText(kStrLine2);
    AddChild(m_pTextline2);
    const int language = VDisplayProxy::Instance()->GetLanguage();
    m_pTextline3 = new IgdtTextItem(0x96e);
    if (language == 0 || language == 1) {
        m_pTextline3->SetText(kStrLine3);
    } else {
        m_pTextline3->SetText("", 0);
    }
    AddChild(m_pTextline3);

    if (!TallLanguage(language)) {
        if (!m_background || !m_line) return;
        m_background->SetSize(800, 0x10c);
        m_line->SetY(0x8c);
        m_pBtnActive->SetY(0x89);
        m_pBtnCancel->SetY(0x89);
        return;
    }
    m_pTextline4 = new IgdtTextItem(0x96d);
    m_pTextline4->SetText("", 0);
    AddChild(m_pTextline4);
    if (!m_background || !m_line) return;
    m_background->SetSize(800, 0xe4);
    m_line->SetY(100);
    m_pBtnActive->SetY(0x61);
    m_pBtnCancel->SetY(0x61);
}

// 0x002bd938 VComfirmMixRepeatSubfolder::~VComfirmMixRepeatSubfolder
VComfirmMixRepeatSubfolder::~VComfirmMixRepeatSubfolder() {}

// Stock 0x002bd9bc (no decompile export).
int VComfirmMixRepeatSubfolder::GetScreenId() const {
    return kScreen;
}

// Stock 0x002bd9c4 (no decompile export): empty.
void VComfirmMixRepeatSubfolder::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// Stock 0x002bce00 (no decompile export).
void VComfirmMixRepeatSubfolder::OnBtnCancelClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->ClosePage(kPopMixRepeatSubfolder);
}

// 0x002bce14 VComfirmMixRepeatSubfolder::OnBtnActiveClicked
// Subfolders on, then the browser's Mix / Repeat request again with
// subfolders. No PSS write on this path.
void VComfirmMixRepeatSubfolder::OnBtnActiveClicked(Item*, int32_t, int32_t, int32_t) {
    VMediaBrwPage* browse = dynamic_cast<VMediaBrwPage*>(VPageManager::Instance()->FindPage(kScrMediaBrowse));
    if (browse) {
        VMediaProxy* media = VMediaProxy::Instance();
        media->OnAutoModeScopeCmd(true);
        // Stock null-checks the list info (0x000d5a3c), a member address.
        const MixRepeatReplay replay = MixRepeatSubfolderReplay(media->GetPlayModeButton());
        const uint8_t dev = static_cast<uint8_t>(browse->GetDevice());
        if (replay.cmd == kReplayShuffle) {
            media->OnBrowseReqShuffle(dev, replay.mode, 0);
            browse->SetPlayFromBrowse();
        } else if (replay.cmd == kReplayRepeat) {
            media->OnBrowseReqRepeat(dev, replay.mode, 0);
            browse->SetPlayFromBrowse();
        }
        browse->StartPlayModeTimer();
    }
    VDisplayProxy::Instance()->ClosePage(kPopMixRepeatSubfolder);
}
