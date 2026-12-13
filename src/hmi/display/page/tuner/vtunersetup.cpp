// Stock source: display/page/tuner/vtunersetup.cpp
#include "display/page/tuner/vtunersetup.h"

#include <string.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/tuner/vtunerdata.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
using STDPlusLogicalControlLibrary::ComplexControl;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemBase;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VCursorLogic;
using STDPlusLogicalControlLibrary::VDropdownCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const char kFile[] = "display/page/tuner/vtunersetup.cpp";
const uint8_t kScreen = 0xfa;
const uint8_t kScrSoundSetup = 0xe6;
const uint8_t kScrDeletePresets = 0xf8;
const uint8_t kGrpAmfm = 0x6f;

const int kKeyRadio = 1;
const int kKeyTuneOk = 6;
const int kKeyTuneUp = 7;
const int kKeyTuneDown = 8;

const uint32_t kTintRegion2Platform1 = 0xffc00010u;
const uint32_t kTintRegion2 = 0xff1e5affu;
const uint32_t kTintDefault = 0xffe6be00u;

const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;

const uint32_t kStrFmSettings = 0x1aa1c;
const uint32_t kStrAmSettings = 0x1a7c5;
const uint32_t kStrScan = 0x1a441;
const uint32_t kStrSound = 0x1a455;
const uint32_t kStrArrowButtons = 0x1a9d8;
const uint32_t kStrStationList = 0x1a6f4;
const uint32_t kStrPresetList = 0x1a68e;
const uint32_t kStrDeleteFmPresets = 0x1a8da;
const uint32_t kStrDeleteAmPresets = 0x1a773;

const uint32_t kTintTags[] = {
    0x421067ea, 0x421067eb, 0x421067ec, 0x421067ed, 0x421067ee, 0x421067ef, 0x421067f0,
    0x421067f1, 0x421067f2, 0x421067f6, 0x421067f7, 0x421067f8, 0x4210681e, 0x4210681f,
    0x42106820, 0x42106821, 0x42106822, 0x42106823, 0x42106824, 0x42106825, 0x42106826,
};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return bg;
}

bool IsReleaseState(int state) {
    return state == 4 || state == 6 || state == 8;
}

} // namespace

// 0x00174344 hmi_tuner_setup_present_handler
void hmi_tuner_setup_present_handler(const uint8_t* status) {
    if (!status) {
        LogNull("p_presen_hndl_status_SP", "hmi_tuner_setup_present_handler", 0x3f);
        return;
    }
    // DEVIATION: IGDT presentation visibility is managed by
    // hmi_wrapper_igdt_insert_page / remove_page in our runtime.
}

// 0x001743cc VTunerSetupPage::IgdtKeyHandler
unsigned VTunerSetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    if (key == kKeyTuneUp) {
        VBasePage* page = VPageManager::Instance()->FindPage(kScreen);
        if (page) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(kKeyTuneUp) ? 1 : 0;
    }
    if (key == kKeyTuneDown) {
        VBasePage* page = VPageManager::Instance()->FindPage(kScreen);
        if (page) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(kKeyTuneDown) ? 1 : 0;
    }
    if (key == kKeyTuneOk) {
        VBasePage* page = VPageManager::Instance()->FindPage(kScreen);
        if (page) page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(kKeyTuneOk) ? 1 : 0;
    }
    if (key == kKeyRadio && IsReleaseState(state)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
        return 0;
    }
    return 0;
}

// 0x00176064 VTunerSetupPage::VTunerSetupPage
VTunerSetupPage::VTunerSetupPage()
    : m_scan_clicked(0),
      m_pHeadLineText(0),
      m_pBtnKeypadInDD(0),
      m_pListTunerSetup(0),
      m_pDropdown(0),
      m_seek_mode(2) {
    memset(m_status, 0, sizeof(m_status));
    m_seek_mode = VAMFMProxy::Instance()->GetSeekModeType();

    uint32_t tint = kTintDefault;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kTintTags[i], tint);
    }

    if (!ControlCreator::CreateComposite(this, kScreen, 0x40102df4, 0, 0, 800, 0x1e0, 3)) {
        LogNull("CreateControl<CompositeItem>( this , GFX_SCR_TUNER_SETUP, GFX_WDG_TUNER_SETUP_BACKGROUND_ANIM, 0, 0, 800, 480, CompositeItem::ICF_9_PARTS)",
                "VTunerSetupPage", 0xea);
    }

    m_pHeadLineText = new IgdtTextItem(0xd7a);
    m_pHeadLineText->SetText(kStrFmSettings);
    AddChild(m_pHeadLineText);

    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0xc, 0x421067f6, 0));
    parts.push_back(new IgdtImageItem(8, 0x3d, 0xe, 0xc, 0x421067f7, 0));
    parts.push_back(new IgdtImageItem(0x16, 0x3d, 8, 0xc, 0x421067f8, 0));
    CompositeItem* pHeadLineDivider = new CompositeItem(0, 0x3d, 800, 0xc, 0, 0, 1, parts, 0x40102e06);
    pHeadLineDivider->SetVisibility(true);
    AddChild(pHeadLineDivider);

    IgdtButton* pBtnBack =
        new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0x10001d, 0, 0x10001d, 0x1001033, 0, (IgdtTextItem*)0, 0, 0);
    connect(pBtnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(pBtnBack);

    parts.clear();
    parts.push_back(new IgdtImageItem(0, 0x3f, 8, 10, 0x421067e1, 0));
    parts.push_back(new IgdtImageItem(8, 0x3f, 0x18, 10, 0x421067e2, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x3f, 8, 10, 0x421067e3, 0));
    parts.push_back(new IgdtImageItem(0, 0x49, 8, 0xf, 0x421067e4, 0));
    parts.push_back(new IgdtImageItem(8, 0x49, 0x18, 0xf, 0x421067e5, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x49, 8, 0xf, 0x421067e6, 0));
    parts.push_back(new IgdtImageItem(0, 0x58, 8, 0xf, 0x421067e7, 0));
    parts.push_back(new IgdtImageItem(8, 0x58, 0x18, 0xf, 0x421067e8, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x58, 8, 0xf, 0x421067e9, 0));
    CompositeItem* pListmask = new CompositeItem(0, 0x3f, 800, 0x19b, 0, 0, 3, parts, 0);
    pListmask->SetSize(800, 0x19b);
    pListmask->SetVisibility(true);
    AddChild(pListmask);

    ItemContainer rows;

    IgdtButton* pBtnScan = ControlCreator::CreateButton(kScreen, 0x40102df6, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (!pBtnScan) {
        LogNull("pBtnScan", "VTunerSetupPage", 0x14a);
    } else {
        pBtnScan->SetText(0, kStrScan);
        pBtnScan->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnScan->GetTextItem(0);
        if (!t0) {
            LogNull("pTextScan", "VTunerSetupPage", 0x14e);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(pBtnScan, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnScanClicked()));
        rows.push_back(pBtnScan);
    }

    IgdtButton* pBtnSound = ControlCreator::CreateButton(kScreen, 0x40102df8, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (!pBtnSound) {
        LogNull("pBtnSound", "VTunerSetupPage", 0x158);
    } else {
        pBtnSound->SetText(0, kStrSound);
        pBtnSound->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnSound->GetTextItem(0);
        if (!t0) {
            LogNull("pTextSound", "VTunerSetupPage", 0x15c);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(pBtnSound, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnSoundClicked()));
        rows.push_back(pBtnSound);
    }

    IgdtButton* pBtnArrow = ControlCreator::CreateButton(kScreen, 0x40102dfa, 0x16, 199, 0x2f6, 0x47, 1);
    if (!pBtnArrow) {
        LogNull("pBtnArrow", "VTunerSetupPage", 0x169);
    } else {
        pBtnArrow->SetText(0, kStrArrowButtons);
        pBtnArrow->SetText(1, kStrStationList);
        pBtnArrow->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnArrow->GetTextItem(0);
        if (!t0) {
            LogNull("pTextArrow", "VTunerSetupPage", 0x16e);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        IgdtTextItem* t1 = pBtnArrow->GetTextItem(1);
        if (!t1) {
            LogNull("pTextArrowValue", "VTunerSetupPage", 0x172);
        } else {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        connect(pBtnArrow, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnArrowClicked()));
        connect(pBtnArrow, SIGNAL(SigPress(Item*, int32_t, int32_t)), this, SLOT(OnBtnArrowPressed()));
        rows.push_back(pBtnArrow);
    }

    VSelectButtonCtrl* pBtnDeletePresets =
        ControlCreator::CreateSelectButton(kScreen, 0x40102e02, 0x16, 0x10b, 0x2f6, 0x47, 1);
    if (!pBtnDeletePresets) {
        LogNull("pBtnDeletePresets", "VTunerSetupPage", 0x17d);
    } else {
        pBtnDeletePresets->SetText(0, kStrPresetList);
        pBtnDeletePresets->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnDeletePresets->GetTextItem(0);
        if (!t0) {
            LogNull("pTextDeletePresets", "VTunerSetupPage", 0x181);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(pBtnDeletePresets, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnDeletePresetClicked()));
        connect(pBtnDeletePresets, SIGNAL(SigPress(Item*, int32_t, int32_t)), this,
                SLOT(OnBtnDeletePresetPressed()));
        rows.push_back(pBtnDeletePresets);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40102e05, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (!cursor) {
        LogNull("cursor", "VTunerSetupPage", 0x18c);
    } else {
        for (size_t i = 0; i < rows.size(); ++i) {
            if (IgdtButton* btn = dynamic_cast<IgdtButton*>(rows[i])) btn->SetCursor(cursor);
        }
    }

    m_pListTunerSetup = new StaticList(0x16, 0x3f, 0x2f6, 0x113, rows, 0, 0x40102df5, 0x40102e04, 0x44, -3);
    AddChild(m_pListTunerSetup);

    // STOCK-QUIRK: stock omits the tag parameter on the first background call
    // (0x176d84 passes 0x191 as tag), so CreateCompositeBackground returns NULL
    // for row 0 while row 1 uses tag 0x40102e17.
    CompositeBackground* bg0 = ControlCreator::CreateCompositeBackground(kScreen, 0x191, 0x3f, 0x178, 0x47, 0, 0);
    CompositeBackground* bg1 =
        ControlCreator::CreateCompositeBackground(kScreen, 0x40102e17, 0x191, 0x83, 0x178, 0x47, 0);
    CompositeItem* divider = ControlCreator::CreateComposite(this, kScreen, 0x40102e19, 0x19c, 0x84, 0x160, 2, 1);

    ItemContainer dd_rows;

    IgdtTextItem* pTextPresetLists =
        new IgdtTextItem(0x1d8, 0x46, 0x119, 0x30, 0xd7d, 2, 0x421002c0, 0x421002c1, 0x421002c2, 0x45100d68,
                         0x10075b);
    pTextPresetLists->SetText(kStrPresetList);
    static const uint32_t kStatusPresetLists[VSelectButtonCtrl::kStatusCount] = {0x30019b8, 0x30019b9, 0, 0};
    VSelectButtonCtrl* pBtnDropdownItemPresetLists =
        new VSelectButtonCtrl(0x191, 0x3f, 0x178, 0x47, 0x40102e11, 0x1001038, 0x40102e12, 0x1001039, AsBackground(bg0),
                              pTextPresetLists, 0, 0, kStatusPresetLists, 0);
    pBtnDropdownItemPresetLists->SetTextColor(kTextColorNormal, kTextColorDisabled);
    connect(pBtnDropdownItemPresetLists, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnPresetListsClicked()));
    dd_rows.push_back(pBtnDropdownItemPresetLists);

    IgdtTextItem* pTextStationList =
        new IgdtTextItem(0x1d8, 0x8a, 0x119, 0x30, 0xd7e, 2, 0x421002c0, 0x421002c1, 0x421002c2, 0x45100d69, 0);
    pTextStationList->SetText(kStrStationList);
    static const uint32_t kStatusStationList[VSelectButtonCtrl::kStatusCount] = {0x30019bb, 0x30019bc, 0, 0};
    VSelectButtonCtrl* pBtnDropdownItemStationList =
        new VSelectButtonCtrl(0x191, 0x83, 0x178, 0x47, 0x40102e15, 0x100103a, 0x40102e16, 0x100103b, AsBackground(bg1),
                              pTextStationList, 0, 0, kStatusStationList, divider);
    pBtnDropdownItemStationList->SetTextColor(kTextColorNormal, kTextColorDisabled);
    connect(pBtnDropdownItemStationList, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnStationListClicked()));
    dd_rows.push_back(pBtnDropdownItemStationList);

    CompositeItem* dropdownCursor =
        ControlCreator::CreateComposite(this, kScreen, 0x40102e1a, 0x191, 0x3f, 0x179, 0x47, 3);
    if (!dropdownCursor) {
        LogNull("dropdownCursor", "VTunerSetupPage", 0x1ed);
    } else {
        for (size_t i = 0; i < dd_rows.size(); ++i) {
            if (IgdtButton* btn = dynamic_cast<IgdtButton*>(dd_rows[i])) btn->SetCursor(dropdownCursor);
        }
    }

    m_pBtnKeypadInDD = ControlCreator::CreateButton(kScreen, 0x40102e07, 0x16, 199, 0x2f6, 0x47, 1);
    if (!m_pBtnKeypadInDD) {
        LogNull("m_pBtnKeypadInDD", "VTunerSetupPage", 0x1f5);
    } else {
        m_pBtnKeypadInDD->SetText(0, kStrArrowButtons);
        m_pBtnKeypadInDD->SetText(1, kStrStationList);
        m_pBtnKeypadInDD->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = m_pBtnKeypadInDD->GetTextItem(0);
        if (!t0) {
            LogNull("pTextKeypadInDD", "VTunerSetupPage", 0x1fa);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        IgdtTextItem* t1 = m_pBtnKeypadInDD->GetTextItem(1);
        if (!t1) {
            LogNull("pTextKeypadInDDValue", "VTunerSetupPage", 0x1fe);
        } else {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        connect(m_pBtnKeypadInDD, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnKeypadClicked()));
        AddChild(m_pBtnKeypadInDD);
    }

    StaticList* ddList = new StaticList(0x191, 0x3f, 0x1a8, 0x19b, dd_rows, 0, 0x40102e0f, 0, 0x44, -3);
    CompositeItem* ddBg = ControlCreator::CreateComposite(kScreen, 0x40102e10, 0x179, 0x28, 0x1a8, 0xba, 3);
    if (!ddBg) LogNull("background", "VTunerSetupPage", 0x20c);

    m_pDropdown = new VDropdownCtrl(2, ddList, 0x1001034, 0x1001035, ddBg, m_pBtnKeypadInDD);
    m_pDropdown->ShowDropDown(false, 0, true);
    AddChild(m_pDropdown);

    // TODO(phase3i): connect MirrorLink / Android Auto / CarLife / CarPlay
    // navigation signals from VControlTask to OnNaviUpdateSoundState(bool).
}

// 0x001744c4 VTunerSetupPage::~VTunerSetupPage
VTunerSetupPage::~VTunerSetupPage() {}

// Stock 0x00174548 (vtable slot 0xf0; no decompile export).
int VTunerSetupPage::GetScreenId() const {
    return kScreen;
}

// 0x00175f3c VTunerSetupPage::Start
void VTunerSetupPage::Start() {
    InitiatData();
    UpdateSoundState();
    OnNaviUpdateSoundState(false);
    VBasePage::Start();
    VCursorLogic::Instance()->ClearCursor(true);
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "Start", 0x24d);
    } else {
        m_pListTunerSetup->TakeCursor();
    }
}

// 0x00174550 VTunerSetupPage::PopFront
void VTunerSetupPage::Resume() {
    VBasePage::Resume();
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "PopFront", 0x26a);
        return;
    }
    StaticList* list = m_pDropdown->IsVisible() ? m_pDropdown->GetList() : m_pListTunerSetup;
    if (list) list->TakeCursor();
}

// Stock 0x00174628 (vtable slot 0xb8; no decompile export).
void VTunerSetupPage::OnVisibilityChanged(Item* item) {
    if (!item) return;
    ComplexControl* ctrl = dynamic_cast<ComplexControl*>(item);
    if (!ctrl) return;
    VDropdownCtrl* dd = dynamic_cast<VDropdownCtrl*>(ctrl);
    if (dd == m_pDropdown && ctrl->IsVisible()) {
        if (m_pDropdown && m_pDropdown->GetList()) m_pDropdown->GetList()->TakeCursor();
        return;
    }
    if (m_pListTunerSetup) m_pListTunerSetup->TakeCursor();
}

// Stock 0x00175c9c (vtable slot 0x100; no decompile export).
void VTunerSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgVmf) {
        if (msg.grp != kGrpAmfm || msg.sub != 0) return;
        const uint8_t item = msg.data[0];
        if (item == 0x3d) {
            memset(m_status, 0, sizeof(m_status));
            memcpy(m_status, msg.data + 1, sizeof(m_status));
            UpdateDisplay();
        } else if (item == 0x43) {
            m_seek_mode = msg.data[1];
        }
        return;
    }
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        (msg.sub == 0x08 || msg.sub == 0x09 || msg.sub == 0x15)) {
        UpdateSoundState();
        return;
    }
    if (msg.type == 16 && msg.grp == 0xc3 && msg.sub >= 9 && msg.sub <= 12) {
        UpdateSoundState();
    }
}

// 0x001746c8 VTunerSetupPage::UpdateSeekModeData
void VTunerSetupPage::UpdateSeekModeData() {
    uint8_t st[kAmfmStatusLen];
    memset(st, 0, sizeof(st));
    VTunerData::Instance()->GetStationInfo(st);
    memset(m_status, 0, sizeof(m_status));
    memcpy(m_status, st, sizeof(m_status));

    const uint32_t label = (m_seek_mode == 0) ? kStrStationList : kStrPresetList;
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "UpdateSeekModeData", 0x31b);
        LogNull("pBtnArrow", "UpdateSeekModeData", 800);
    } else {
        IgdtButton* pBtnArrow = dynamic_cast<IgdtButton*>(m_pListTunerSetup->GetItem(2));
        if (!pBtnArrow) {
            LogNull("pBtnArrow", "UpdateSeekModeData", 800);
        } else {
            pBtnArrow->SetText(1, label);
        }
    }

    if (!m_pBtnKeypadInDD) {
        LogNull("m_pBtnKeypadInDD", "UpdateSeekModeData", 0x32b);
    } else {
        m_pBtnKeypadInDD->SetText(1, label);
    }
}

// 0x00175754 VTunerSetupPage::InitiatData
void VTunerSetupPage::InitiatData() {
    uint8_t st[kAmfmStatusLen];
    memset(st, 0, sizeof(st));
    VTunerData::Instance()->GetStationInfo(st);
    memset(m_status, 0, sizeof(m_status));
    memcpy(m_status, st, sizeof(m_status));

    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "InitiatData", 0x49b);
    } else {
        IgdtButton* pBtnDeletePresets = dynamic_cast<IgdtButton*>(m_pListTunerSetup->GetItem(3));
        const bool is_fm = (m_status[kAmfmStatusBand] < 3);
        if (!m_pHeadLineText) {
            LogNull("m_pHeadLineText", "InitiatData", is_fm ? 0x4a2 : 0x4ac);
        } else {
            m_pHeadLineText->SetText(is_fm ? kStrFmSettings : kStrAmSettings);
        }
        if (!pBtnDeletePresets) {
            LogNull("pBtnDeletePresets", "InitiatData", is_fm ? 0x4a6 : 0x4b0);
        } else {
            pBtnDeletePresets->SetText(0, is_fm ? kStrDeleteFmPresets : kStrDeleteAmPresets);
        }
    }
    UpdateSeekModeData();
}

// 0x00175a04 VTunerSetupPage::UpdateDisplay
void VTunerSetupPage::UpdateDisplay() {
    uint8_t st[kAmfmStatusLen];
    memset(st, 0, sizeof(st));
    VTunerData::Instance()->GetStationInfo(st);
    memset(m_status, 0, sizeof(m_status));
    memcpy(m_status, st, sizeof(m_status));
    const uint16_t freq = (uint16_t)(st[0] | (st[1] << 8));
    if (freq < 0x2a31) {
        m_status[0] = (uint8_t)(freq & 0xff);
        m_status[1] = (uint8_t)(freq >> 8);
    }
    if (m_scan_clicked != 0 && m_status[kAmfmStatusState] >= 6 && m_status[kAmfmStatusState] <= 8) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
        m_scan_clicked = 0;
    }
}

// 0x00175b10 VTunerSetupPage::UpdateSoundState
void VTunerSetupPage::UpdateSoundState() {
    // TODO(phase3i): also disable Sound during CarPlay calls and
    // MirrorLink / CarPlay / CarLife / AA navigation.
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "UpdateSoundState", 0x504);
        return;
    }
    IgdtButton* btn = dynamic_cast<IgdtButton*>(m_pListTunerSetup->GetItem(1));
    if (!btn) {
        LogNull("ib", "UpdateSoundState", 0x507);
        return;
    }
    btn->SetState(VBTProxy::Instance()->GetCallNum() != 0 ? 2 : 0);
}

// 0x00175d94 VTunerSetupPage::OnNaviUpdateSoundState
void VTunerSetupPage::OnNaviUpdateSoundState(bool active) {
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "OnNaviUpdateSoundState", 0x51a);
        return;
    }
    IgdtButton* btn = dynamic_cast<IgdtButton*>(m_pListTunerSetup->GetItem(1));
    if (!btn) {
        LogNull("ib", "OnNaviUpdateSoundState", 0x51d);
        return;
    }
    // TODO(phase3i): also check CarPlay calls and other navigation sessions.
    btn->SetState(active || VBTProxy::Instance()->GetCallNum() != 0 ? 2 : 0);
}

// Stock 0x0017490c (vtable slot 0x120; no decompile export).
void VTunerSetupPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00174920 VTunerSetupPage::OnBtnScanClicked
void VTunerSetupPage::OnBtnScanClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnScanClicked", 0x353);
        return;
    }
    if (m_pDropdown->IsVisible()) return;
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t state = amfm->GetTunerState();
    if (state != 8 && state != 6 && state != 7) {
        amfm->OnScanOpera();
        amfm->SetTunerState(8);
    } else {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
    m_scan_clicked = 1;
}

// 0x00174a20 VTunerSetupPage::OnBtnSoundClicked
void VTunerSetupPage::OnBtnSoundClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnSoundClicked", 0x36f);
        return;
    }
    if (m_pDropdown->IsVisible()) return;
    // TODO(phase3d): VSoundData::Instance()->SetSoundEntry(0) (0x00249a50 / 0x00249ab8)
    // before pushing Sound Setup screen 0xe6.
    VDisplayProxy::Instance()->PushPage(kScrSoundSetup);
}

// 0x00174adc VTunerSetupPage::OnBtnArrowClicked
void VTunerSetupPage::OnBtnArrowClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnArrowClicked", 900);
        return;
    }
    StaticList* ddList = m_pDropdown->GetList();
    if (!ddList) {
        LogNull("pDropdownList", "OnBtnArrowClicked", 0x387);
        return;
    }
    VSelectButtonCtrl* pBtnPresetlists = dynamic_cast<VSelectButtonCtrl*>(ddList->GetItem(0));
    VSelectButtonCtrl* pBtnStationList = dynamic_cast<VSelectButtonCtrl*>(ddList->GetItem(1));
    if (m_pDropdown->IsVisible()) {
        VCursorLogic::Instance()->ClearCursor(true);
        ddList->ClearCursor();
        m_pDropdown->ShowDropDown(false, 0, true);
        return;
    }
    m_pDropdown->ShowDropDown(true, 2, true);
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "OnBtnArrowClicked", 0x38e);
    } else {
        m_pListTunerSetup->SetCursorStartIndex(-1);
    }
    ddList->TakeCursor();
    if (!pBtnPresetlists) {
        LogNull("pBtnPresetlists", "OnBtnArrowClicked", 0x394);
        return;
    }
    if (!pBtnStationList) {
        LogNull("pBtnStationList", "OnBtnArrowClicked", 0x395);
        return;
    }
    const int active = (m_seek_mode == 0) ? 1 : 0;
    m_pDropdown->SetActive(active);
    ddList->SetItemSelected(active);
}

// 0x00174e54 VTunerSetupPage::OnBtnDeletePresetClicked
void VTunerSetupPage::OnBtnDeletePresetClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnDeletePresetClicked", 0x3bd);
        return;
    }
    if (m_pDropdown->IsVisible()) return;
    VDisplayProxy::Instance()->PushPage(kScrDeletePresets);
}

// 0x00174f04 VTunerSetupPage::OnBtnPresetListsClicked
void VTunerSetupPage::OnBtnPresetListsClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnPresetListsClicked", 0x3d0);
        return;
    }
    StaticList* ddList = m_pDropdown->GetList();
    if (!ddList) {
        LogNull("pDropdownList", "OnBtnPresetListsClicked", 0x3d3);
    } else {
        VSelectButtonCtrl* pBtnPresetlists = dynamic_cast<VSelectButtonCtrl*>(ddList->GetItem(0));
        const int prev = m_seek_mode;
        if (prev != 1) {
            if (!pBtnPresetlists) {
                LogNull("pBtnPresetlists", "OnBtnPresetListsClicked", 0x3dd);
            } else {
                VAMFMProxy* amfm = VAMFMProxy::Instance();
                amfm->OnSetSeekmodeOpera(1);
                amfm->OnGetSeekmodeOpera();
                // STOCK-QUIRK: temporarily updates label to Preset list then
                // restores m_seek_mode until the VIP's 0x43 reply arrives.
                m_seek_mode = 1;
                UpdateSeekModeData();
                m_seek_mode = prev;
            }
        }
        m_pDropdown->SetVisibility(false);
    }
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "OnBtnPresetListsClicked", 0x3f2);
        return;
    }
    if (ddList) ddList->ClearCursor();
    m_pListTunerSetup->TakeCursor();
}

// 0x0017512c VTunerSetupPage::OnBtnStationListClicked
void VTunerSetupPage::OnBtnStationListClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnStationListClicked", 0x406);
        return;
    }
    StaticList* ddList = m_pDropdown->GetList();
    if (!ddList) {
        LogNull("pDropdownList", "OnBtnStationListClicked", 0x409);
    } else {
        VSelectButtonCtrl* pBtnStationList = dynamic_cast<VSelectButtonCtrl*>(ddList->GetItem(1));
        const int prev = m_seek_mode;
        if (prev != 0) {
            if (!pBtnStationList) {
                LogNull("pBtnStationList", "OnBtnStationListClicked", 0x412);
            } else {
                VAMFMProxy* amfm = VAMFMProxy::Instance();
                amfm->OnSetSeekmodeOpera(2);
                amfm->OnGetSeekmodeOpera();
                m_seek_mode = 0;
                UpdateSeekModeData();
                m_seek_mode = prev;
            }
        }
        m_pDropdown->SetVisibility(false);
    }
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "OnBtnStationListClicked", 0x426);
        return;
    }
    if (ddList) ddList->ClearCursor();
    m_pListTunerSetup->TakeCursor();
}

// 0x00175358 VTunerSetupPage::OnBtnKeypadClicked
void VTunerSetupPage::OnBtnKeypadClicked() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnKeypadClicked", 0x439);
        return;
    }
    m_pDropdown->ShowDropDown(false, 0, true);
    VCursorLogic::Instance()->ClearCursor(true);
}

// 0x0017544c VTunerSetupPage::OnBtnArrowPressed
void VTunerSetupPage::OnBtnArrowPressed() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnArrowPressed", 0x44c);
        return;
    }
    if (!m_pDropdown->GetList()) {
        LogNull("pDropdownList", "OnBtnArrowPressed", 0x44f);
        return;
    }
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "OnBtnArrowPressed", 0x450);
        return;
    }
    IgdtButton* pBtnArrow = dynamic_cast<IgdtButton*>(m_pListTunerSetup->GetItem(2));
    if (!pBtnArrow) {
        LogNull("pBtnArrow", "OnBtnArrowPressed", 0x452);
        return;
    }
    pBtnArrow->SetText(0, kStrArrowButtons);
    if (m_pDropdown->IsVisible()) return;
    const uint32_t label = (VAMFMProxy::Instance()->GetSeekModeType() == 0) ? kStrStationList : kStrPresetList;
    pBtnArrow->SetText(1, label);
}

// 0x001755fc VTunerSetupPage::OnBtnDeletePresetPressed
void VTunerSetupPage::OnBtnDeletePresetPressed() {
    if (!m_pDropdown) {
        LogNull("m_pDropdown", "OnBtnDeletePresetPressed", 0x471);
        return;
    }
    if (m_pDropdown->IsVisible()) return;
    if (!m_pListTunerSetup) {
        LogNull("m_pListTunerSetup", "OnBtnDeletePresetPressed", 0x474);
        return;
    }
    IgdtButton* pBtnDeletePreset = dynamic_cast<IgdtButton*>(m_pListTunerSetup->GetItem(3));
    if (!pBtnDeletePreset) {
        LogNull("pBtnDeletePreset", "OnBtnDeletePresetPressed", 0x477);
        return;
    }
    pBtnDeletePreset->SetText(0, m_status[kAmfmStatusBand] < 3 ? kStrDeleteFmPresets : kStrDeleteAmPresets);
}
