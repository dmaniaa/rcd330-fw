// Stock source: display/page/media/vmedia_setup.cpp
#include "display/page/media/vmedia_setup.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"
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
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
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

const char kFile[] = "display/page/media/vmedia_setup.cpp";
const uint8_t kScreen = 0x53;
const uint8_t kScrSoundSetup = 0xe6;
const uint8_t kScrBtSetupMain = 0x5d;
const uint8_t kGrpMedia = 0x2a;

const int kKeyTuneOk = 6;
const int kKeyTuneUp = 7;
const int kKeyTuneDown = 8;

// List rows (m_pListMediaSetup) and drop-down rows.
const int kRowSound = 0;
const int kRowSubfolders = 1;
const int kRowBluetooth = 2;
const int kRowUnmount = 3;
const int kDdRowSd = 0;
const int kDdRowUsb = 1;

// VAudioProxy::IsMediaDeviceAvailable indices (0x00046ffc).
const int kAvailIpod = 1;
const int kAvailUsb = 2;
const int kAvailSd = 3;

// VControlTask unmount timer device codes (0x00031e58 / 0x00033fc0).
const int kUnmountWaitSd = 2;
const int kUnmountWaitUsb = 3;
const int kUnmountWaitIpod = 4;
const int kUnmountTimerMs = 1000;

const uint32_t kTintRegion2Platform1 = 0xffc00010u;
const uint32_t kTintRegion2 = 0xff1e5affu;
const uint32_t kTintDefault = 0xffe6be00u;

const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;

const uint32_t kStrMediaSettings = 0xdb3f;
const uint32_t kStrSound = 0xdada;
const uint32_t kStrSubfolders = 0xda04;
const uint32_t kStrBluetooth = 0xd9f5;
const uint32_t kStrRemoveSafely = 0xdaf6;
const uint32_t kStrSelect = 0xdab1;
const uint32_t kStrSdCard = 0x1953a;
const uint32_t kStrUsb = 0x1f8;

const uint32_t kHeadLineTints[] = {0x421033c8, 0x421033c9, 0x421033ca};
const uint32_t kCursorTints[] = {0x421033bc, 0x421033bd, 0x421033be, 0x421033bf, 0x421033c0,
                                 0x421033c1, 0x421033c2, 0x421033c3, 0x421033c4};
const uint32_t kDropdownCursorTints[] = {0x421033f3, 0x421033f4, 0x421033f5, 0x421033f6, 0x421033f7,
                                         0x421033f8, 0x421033f9, 0x421033fa, 0x421033fb};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

// The region / platform tint the constructor gives the headline divider and
// both cursors (stock repeats it inline per tag group).
uint32_t SetupTint() {
    if (VAppConnectProxy::Instance()->GetRegionMode() != 2) return kTintDefault;
    return VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
}

void TintTags(const uint32_t* tags, size_t count) {
    const uint32_t tint = SetupTint();
    for (size_t i = 0; i < count; ++i) hmi_wrapper_igdt_set_color(tags[i], tint);
}

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return bg;
}

void SetRowsCursor(const ItemContainer& rows, ItemBase* cursor) {
    for (size_t i = 0; i < rows.size(); ++i) {
        if (IgdtButton* btn = dynamic_cast<IgdtButton*>(rows[i])) btn->SetCursor(cursor);
    }
}

IgdtButton* ListButton(StaticList* list, int row) {
    return list ? dynamic_cast<IgdtButton*>(list->GetItem(row)) : 0;
}

bool AnyRemovableMedium() {
    VAudioProxy* audio = VAudioProxy::Instance();
    return audio->IsMediaDeviceAvailable(kAvailSd) || audio->IsMediaDeviceAvailable(kAvailUsb) ||
           audio->IsMediaDeviceAvailable(kAvailIpod);
}

} // namespace

// 0x000a65ac VMediaSetup::IgdtKeyHandler
unsigned VMediaSetup::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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
    if (key != kKeyTuneOk) return 0;
    VBasePage* page = VPageManager::Instance()->FindPage(kScreen);
    if (page) page->RREPushHandler(state);
    return hmi_wrapper_igdt_release_key(kKeyTuneOk) ? 1 : 0;
}

// 0x000a7c00 VMediaSetup::VMediaSetup
VMediaSetup::VMediaSetup()
    : m_pBtnBack(0), m_pBtnKeypadInDD(0), m_pListMediaSetup(0), m_pDropdownSetup(0), m_popup_above(0) {
    if (!ControlCreator::CreateComposite(this, kScreen, 0x100003, 0, 0, 800, 0x1e0, 3)) {
        LogNull("pBackground", "vmedia_setup", 0x99);
    }

    IgdtTextItem* pHeadLineText = new IgdtTextItem(0x48c);
    pHeadLineText->SetText(kStrMediaSettings);
    AddChild(pHeadLineText);

    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0xc, 0x421033c8, 0));
    parts.push_back(new IgdtImageItem(8, 0x3d, 0xe, 0xc, 0x421033c9, 0));
    parts.push_back(new IgdtImageItem(0x16, 0x3d, 8, 0xc, 0x421033ca, 0));
    CompositeItem* pHeadLineDivider = new CompositeItem(0, 0x3d, 800, 0xc, 0, 0, 1, parts, 0x401015c0);
    TintTags(kHeadLineTints, sizeof(kHeadLineTints) / sizeof(kHeadLineTints[0]));
    pHeadLineDivider->SetVisibility(true);
    AddChild(pHeadLineDivider);

    m_pBtnBack = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0x10001d, 0, 0x10001d, 0x1000775, 0, (IgdtTextItem*)0, 0, 0);
    m_pBtnBack->SetState(0);
    connect(m_pBtnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(m_pBtnBack);

    parts.clear();
    parts.push_back(new IgdtImageItem(0, 0x3f, 8, 10, 0x421033b3, 0));
    parts.push_back(new IgdtImageItem(8, 0x3f, 0x18, 10, 0x421033b4, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x3f, 8, 10, 0x421033b5, 0));
    parts.push_back(new IgdtImageItem(0, 0x49, 8, 0xf, 0x421033b6, 0));
    parts.push_back(new IgdtImageItem(8, 0x49, 0x18, 0xf, 0x421033b7, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x49, 8, 0xf, 0x421033b8, 0));
    parts.push_back(new IgdtImageItem(0, 0x58, 8, 0xf, 0x421033b9, 0));
    parts.push_back(new IgdtImageItem(8, 0x58, 0x18, 0xf, 0x421033ba, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x58, 8, 0xf, 0x421033bb, 0));
    CompositeItem* pListmask = new CompositeItem(0, 0x3f, 800, 0x19b, 0, 0, 3, parts, 0);
    pListmask->SetSize(800, 0x19b);
    pListmask->SetVisibility(true);
    AddChild(pListmask);

    ItemContainer rows;

    IgdtButton* pBtnSound = ControlCreator::CreateButton(kScreen, 0x401015b0, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (!pBtnSound) {
        LogNull("pBtnSound", "vmedia_setup", 0x110);
    } else {
        pBtnSound->SetText(0, kStrSound);
        pBtnSound->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnSound->GetTextItem(0);
        if (!t0) {
            LogNull("pTextSound", "vmedia_setup", 0x115);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(pBtnSound, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnSoundClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(pBtnSound);
    }

    VSelectButtonCtrl* pBtnSubfolders =
        ControlCreator::CreateSelectButton(kScreen, 0x401015b2, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (!pBtnSubfolders) {
        LogNull("pBtnSubfolders", "vmedia_setup", 0x11e);
    } else {
        pBtnSubfolders->SetText(0, kStrSubfolders);
        pBtnSubfolders->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnSubfolders->GetTextItem(0);
        if (!t0) {
            LogNull("pTextSubfolders", "vmedia_setup", 0x122);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        pBtnSubfolders->SetSelectIndex(VMediaProxy::Instance()->GetSubfolderScope() != 0 ? 1 : 0);
        connect(pBtnSubfolders, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnSubfoldersClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(pBtnSubfolders);
    }

    IgdtButton* pBtnBluetooth = ControlCreator::CreateButton(kScreen, 0x401015b4, 0x16, 199, 0x2f6, 0x47, 1);
    if (!pBtnBluetooth) {
        LogNull("pBtnBluetooth", "vmedia_setup", 0x137);
    } else {
        pBtnBluetooth->SetText(0, kStrBluetooth);
        pBtnBluetooth->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnBluetooth->GetTextItem(0);
        if (!t0) {
            LogNull("pTextBluetooth", "vmedia_setup", 0x13b);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(pBtnBluetooth, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnBluetoothClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(pBtnBluetooth);
    }

    IgdtButton* pBtnUnmount = ControlCreator::CreateButton(kScreen, 0x401015b6, 0x16, 0x10b, 0x2f6, 0x47, 1);
    if (!pBtnUnmount) {
        LogNull("pBtnUnmount", "vmedia_setup", 0x144);
    } else {
        pBtnUnmount->SetText(0, kStrRemoveSafely);
        pBtnUnmount->SetText(1, kStrSelect);
        pBtnUnmount->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = pBtnUnmount->GetTextItem(0);
        if (!t0) {
            LogNull("pTextUnmount", "vmedia_setup", 0x149);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        IgdtTextItem* t1 = pBtnUnmount->GetTextItem(1);
        if (!t1) {
            LogNull("pTextUnmountValue", "vmedia_setup", 0x14d);
        } else {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        pBtnUnmount->SetState(AnyRemovableMedium() ? 0 : 2);
        connect(pBtnUnmount, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnDropdownClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(pBtnUnmount);
    }

    parts.clear();
    parts.push_back(new IgdtImageItem(0x191, 0x10d, 2, 0x45, 0x421033b2, 0));
    CompositeItem* pUnmountDivider = new CompositeItem(0x191, 0x10d, 2, 0x45, 0, 0, 0, parts, 0x401015bd);
    pUnmountDivider->SetVisibility(true);
    AddChild(pUnmountDivider);

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x401015bf, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (!cursor) {
        LogNull("cursor", "vmedia_setup", 0x170);
    } else {
        TintTags(kCursorTints, sizeof(kCursorTints) / sizeof(kCursorTints[0]));
        SetRowsCursor(rows, cursor);
    }

    m_pListMediaSetup = new StaticList(0x16, 0x3f, 0x2f6, 0x113, rows, 0, 0x100003, 0x401015be, 0x44, -3);
    AddChild(m_pListMediaSetup);

    CompositeBackground* bgSd = ControlCreator::CreateCompositeBackground(kScreen, 0x401015cd, 0x191, 0x3f, 0x178, 0x47, 0);
    CompositeBackground* bgUsb =
        ControlCreator::CreateCompositeBackground(kScreen, 0x401015d1, 0x191, 0x83, 0x178, 0x47, 0);
    CompositeItem* divider = ControlCreator::CreateComposite(this, kScreen, 0x401015d3, 0x19c, 0x84, 0x160, 2, 1);

    ItemContainer dd_rows;

    IgdtTextItem* pTextSd =
        new IgdtTextItem(0x1d8, 0x46, 0x119, 0x30, 0x48f, 2, 0x421002c0, 0x421002c1, 0x421002c2, 0x451004a7, 0);
    static const uint32_t kStatusSd[VSelectButtonCtrl::kStatusCount] = {0x3000cb4, 0x3000cb5, 0, 0};
    VSelectButtonCtrl* pDropdownItemSd =
        new VSelectButtonCtrl(0x191, 0x3f, 0x178, 0x47, 0x401015cb, 0x100077a, 0x401015cc, 0x100077b,
                              AsBackground(bgSd), pTextSd, 0, 0, kStatusSd, 0);
    pDropdownItemSd->SetText(0, kStrSdCard);
    dd_rows.push_back(pDropdownItemSd);
    pDropdownItemSd->SetTextColor(kTextColorNormal, kTextColorDisabled);

    IgdtTextItem* pTextUsb =
        new IgdtTextItem(0x1d8, 0x8a, 0x119, 0x30, 0x490, 2, 0x421002c0, 0x421002c1, 0x421002c2, 0x451004a8, 0);
    static const uint32_t kStatusUsb[VSelectButtonCtrl::kStatusCount] = {0x3000cb8, 0x3000cb9, 0, 0};
    VSelectButtonCtrl* pDropdownItemUsb =
        new VSelectButtonCtrl(0x191, 0x83, 0x178, 0x47, 0x401015cf, 0x100077c, 0x401015d0, 0x100077d,
                              AsBackground(bgUsb), pTextUsb, 0, 0, kStatusUsb, divider);
    pDropdownItemUsb->SetText(0, kStrUsb);
    dd_rows.push_back(pDropdownItemUsb);
    pDropdownItemUsb->SetTextColor(kTextColorNormal, kTextColorDisabled);

    CompositeItem* dropdownCursor =
        ControlCreator::CreateComposite(this, kScreen, 0x401015d4, 0x191, 0x3f, 0x179, 0x47, 3);
    if (!dropdownCursor) {
        LogNull("dropdownCursor", "vmedia_setup", 0x1f8);
    } else {
        TintTags(kDropdownCursorTints, sizeof(kDropdownCursorTints) / sizeof(kDropdownCursorTints[0]));
        SetRowsCursor(dd_rows, dropdownCursor);
    }

    m_pBtnKeypadInDD = ControlCreator::CreateButton(kScreen, 0x401015c2, 0x16, 0x10b, 0x2f6, 0x47, 1);
    if (!m_pBtnKeypadInDD) {
        LogNull("m_pBtnKeypadInDD", "vmedia_setup", 0x22b);
    } else {
        m_pBtnKeypadInDD->SetText(0, kStrRemoveSafely);
        m_pBtnKeypadInDD->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* t0 = m_pBtnKeypadInDD->GetTextItem(0);
        if (!t0) {
            LogNull("pTextKeypadInDD", "vmedia_setup", 0x22f);
        } else {
            t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        IgdtTextItem* t1 = m_pBtnKeypadInDD->GetTextItem(1);
        if (!t1) {
            LogNull("pTextKeypadInDDValue", "vmedia_setup", 0x233);
        } else {
            t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        }
        connect(m_pBtnKeypadInDD, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnUnmountClicked(Item*, int32_t, int32_t, int32_t)));
        AddChild(m_pBtnKeypadInDD);
    }

    pDropdownItemSd->SetTextColor(kTextColorNormal, kTextColorDisabled);
    pDropdownItemUsb->SetTextColor(kTextColorNormal, kTextColorDisabled);
    StaticList* staticlist = new StaticList(0x191, 0x3f, 0x1a8, 0x19b, dd_rows, 0, 0x401015c9, 0, 0x47, -3);
    connect(pDropdownItemSd, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnDropdownSdClicked(Item*, int32_t, int32_t, int32_t)));
    connect(pDropdownItemUsb, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnDropdownUsbClicked(Item*, int32_t, int32_t, int32_t)));
    CompositeItem* background = ControlCreator::CreateComposite(kScreen, 0x401015ca, 0x179, 0x28, 0x1a8, 0xba, 3);
    if (!background) LogNull("background", "vmedia_setup", 0x24b);

    m_pDropdownSetup = new VDropdownCtrl(2, staticlist, 0x1000776, 0x1000777, background, m_pBtnKeypadInDD);
    m_pDropdownSetup->ShowDropDown(false, 0, true);
    AddChild(m_pDropdownSetup);

    // TODO(phase3i): connect VControlTask SigMLinkNaviNotify /
    // SigNaviAndroidautoNotify / SigNaviCarlifeNotify / SigNaviCarplayNotify
    // to OnNaviUpdateSoundState(bool).
    DropdownUpdate();
}

// 0x000a6670 VMediaSetup::~VMediaSetup
VMediaSetup::~VMediaSetup() {}

// Stock 0x000a66f4 (vtable slot 0xf0; no decompile export).
int VMediaSetup::GetScreenId() const {
    return kScreen;
}

// 0x000a79f4 VMediaSetup::Start
void VMediaSetup::Start() {
    if (!m_pListMediaSetup) {
        LogNull("m_pListMediaSetup", "Start", 0x282);
    } else {
        if (VBTProxy::Instance()->IsBtFunctionAvailable()) {
            m_pListMediaSetup->RestoreItem(kRowBluetooth, true);
        } else {
            m_pListMediaSetup->RemoveItem(kRowBluetooth, true);
        }
        VCursorLogic::Instance()->ClearCursor(true);
        m_pListMediaSetup->TakeCursor();
    }
    VSelectButtonCtrl* pBtnSubfolders =
        m_pListMediaSetup ? dynamic_cast<VSelectButtonCtrl*>(m_pListMediaSetup->GetItem(kRowSubfolders)) : 0;
    if (!pBtnSubfolders) {
        LogNull(m_pListMediaSetup ? "pBtnSubfolders" : "m_pListMediaSetup", "Start",
                m_pListMediaSetup ? 0x296 : 0x292);
    } else {
        pBtnSubfolders->SetSelectIndex(VMediaProxy::Instance()->GetSubfolderScope() != 0 ? 1 : 0);
    }
    UpdateSoundAndBTState();
    OnNaviUpdateSoundState(false);
    VBasePage::Start();
}

// 0x000a66fc VMediaSetup::Pause
void VMediaSetup::Pause() {
    m_popup_above = VPageManager::Instance()->IsPopupAboveTop() ? 1 : 0;
    VBasePage::Pause();
}

// 0x000a6728 VMediaSetup::PopFront
void VMediaSetup::Resume() {
    VBasePage::Resume();
    if (m_pDropdownSetup->IsVisible()) {
        m_pDropdownSetup->GetList()->TakeCursor();
        return;
    }
    m_pListMediaSetup->UpdateList();
    m_pListMediaSetup->TakeCursor();
}

// Stock 0x000a70f8 (vtable slot 0xb8; no decompile export).
void VMediaSetup::OnVisibilityChanged(Item* item) {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(static_cast<uint8_t>(GetScreenId()))) return;
        if (!VDisplayProxy::Instance()->IsPopupStackClear()) return;
    }
    if (!item) return;
    VDropdownCtrl* dd = dynamic_cast<VDropdownCtrl*>(item);
    if (!dd) return;
    if (dd == m_pDropdownSetup && dd->IsVisible()) {
        m_pDropdownSetup->GetList()->TakeCursor();
        return;
    }
    if (m_pListMediaSetup) m_pListMediaSetup->TakeCursor();
}

// Stock 0x000a71d4 (vtable slot 0x118; no decompile export).
void VMediaSetup::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) {
        OnBtnBackClicked(0, 0, 0, 0);
    }
}

// 0x000a748c VMediaSetup::ReceiveMsg
void VMediaSetup::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgMedia) {
        if (msg.grp != kGrpMedia) return;
        if (!m_pListMediaSetup) {
            LogNull("m_pListMediaSetup", "ReceiveMsg", 0x2e0);
            return;
        }
        const uint8_t item = msg.data[0];
        if (item == 0x1f) {  // MSG_MEDIA_APP_AUTO_MODE_SCOPE_RET
            m_pListMediaSetup->UpdateList();
            VSelectButtonCtrl* pBtnSubfolders =
                dynamic_cast<VSelectButtonCtrl*>(m_pListMediaSetup->GetItem(kRowSubfolders));
            if (!pBtnSubfolders) {
                LogNull("pBtnSubfolders", "ReceiveMsg", 0x2e7);
                return;
            }
            pBtnSubfolders->SetSelectIndex(VMediaProxy::Instance()->GetSubfolderScope() != 0 ? 1 : 0);
            return;
        }
        if (item != 0x1b && item != 0x17 && item != 0x00) return;
        if (!m_pDropdownSetup) {
            LogNull("m_pDropdownSetup", "ReceiveMsg", 0x2f9);
            return;
        }
        DropdownUpdate();
        IgdtButton* pBtnUnmount = ListButton(m_pListMediaSetup, kRowUnmount);
        if (AnyRemovableMedium()) {
            if (!pBtnUnmount) {
                LogNull("pBtnUnmount", "ReceiveMsg", 0x303);
                return;
            }
            pBtnUnmount->SetState(0);
            return;
        }
        const int selected = m_pListMediaSetup->GetSelectedIndex();
        if (!pBtnUnmount) {
            LogNull("pBtnUnmount", "ReceiveMsg", 0x30d);
        } else {
            pBtnUnmount->SetState(2);
        }
        m_pDropdownSetup->ShowDropDown(false, 0, true);
        if (selected == kRowUnmount) VCursorLogic::Instance()->ClearCursor(true);
        return;
    }
    if (msg.type == 9) {
        if (msg.grp - 0x1fu < 2 && msg.sub == 9) UpdateSoundAndBTState();
        return;
    }
    if (msg.type == 0x10 && msg.grp == 0xc3 && msg.sub - 9u < 4) UpdateSoundAndBTState();
}

// 0x000a6790 VMediaSetup::DropdownUpdate
void VMediaSetup::DropdownUpdate() {
    if (!m_pDropdownSetup) {
        LogNull("m_pDropdownSetup", "DropdownUpdate", 0x366);
        return;
    }
    StaticList* list = m_pDropdownSetup->GetList();
    IgdtButton* pBtnSd = list ? dynamic_cast<IgdtButton*>(list->GetItem(kDdRowSd)) : 0;
    IgdtButton* pBtnUsb = list ? dynamic_cast<IgdtButton*>(list->GetItem(kDdRowUsb)) : 0;
    if (!pBtnSd) {
        LogNull("pBtnSd", "DropdownUpdate", 0x36a);
        return;
    }
    if (!pBtnUsb) {
        LogNull("pBtnUsb", "DropdownUpdate", 0x36c);
        return;
    }
    VAudioProxy* audio = VAudioProxy::Instance();
    if (!AnyRemovableMedium()) return;
    pBtnUsb->SetText(0, kStrUsb);
    if (audio->IsMediaDeviceAvailable(kAvailIpod)) {
        pBtnUsb->SetText(0, kStrUsb);
        pBtnUsb->SetState(0);
    }
    if (audio->IsMediaDeviceAvailable(kAvailUsb)) pBtnUsb->SetState(0);
    if (!audio->IsMediaDeviceAvailable(kAvailUsb) && !audio->IsMediaDeviceAvailable(kAvailIpod)) {
        pBtnUsb->SetState(2);
    }
    pBtnSd->SetState(audio->IsMediaDeviceAvailable(kAvailSd) ? 0 : 2);
}

// Stock 0x000a6a18 (vtable slot 0x120; no decompile export).
void VMediaSetup::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// Stock 0x000a6a2c (vtable slot 0x124; no decompile export).
void VMediaSetup::OnBtnSoundClicked(Item*, int32_t, int32_t, int32_t) {
    // TODO(phase3d): VSoundData::Instance()->SetSoundEntry(1) (0x00249a50 /
    // 0x00249ab8) before pushing Sound Setup screen 0xe6.
    VDisplayProxy::Instance()->PushPage(kScrSoundSetup);
}

// 0x000a6a4c VMediaSetup::OnBtnSubfoldersClicked
void VMediaSetup::OnBtnSubfoldersClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_pListMediaSetup) {
        LogNull("m_pListMediaSetup", "OnBtnSubfoldersClicked", 0x3b3);
        return;
    }
    VSelectButtonCtrl* pBtnSubfolders = dynamic_cast<VSelectButtonCtrl*>(m_pListMediaSetup->GetItem(kRowSubfolders));
    if (!pBtnSubfolders) {
        LogNull("pBtnSubfolders", "OnBtnSubfoldersClicked", 0x3b6);
        return;
    }
    VMediaProxy* media = VMediaProxy::Instance();
    // STOCK-QUIRK: the check box keeps showing the current scope; it follows
    // the daemon's AUTO_MODE_SCOPE_RET (ReceiveMsg item 0x1f).
    const bool was_on = media->GetSubfolderScope() != 0;
    if (was_on) {
        pBtnSubfolders->SetSelectIndex(1);
        media->OnAutoModeScopeCmd(false);
    } else {
        pBtnSubfolders->SetSelectIndex(0);
        media->OnAutoModeScopeCmd(true);
    }
    // PSS block 0x4f: the new subfolder flag.
    VPSSProxy::Instance()->OnSendPSSWriteMediaSubfolderincRequest(was_on ? 0 : 1);
}

// 0x000a6b98 VMediaSetup::OnBtnBluetoothClicked
void VMediaSetup::OnBtnBluetoothClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_pListMediaSetup) {
        LogNull("m_pListMediaSetup", "OnBtnBluetoothClicked", 0x3d2);
        return;
    }
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->IsBtFunctionAvailable()) return;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (!VPowerProxy::Instance()->IsAccOn()) {
        display->ShowPopPage(0x51);
        return;
    }
    if (bt->IsBtSearching()) {
        display->ShowPopPage(0x42);
        return;
    }
    if (bt->IsBtPairing()) {
        display->ShowPopPage(0x4d);
        return;
    }
    if (!dynamic_cast<IgdtButton*>(m_pListMediaSetup->GetItem(kRowBluetooth))) {
        LogNull("pBtnBluetooth", "OnBtnBluetoothClicked", 0x3e3);
        return;
    }
    display->PushPage(kScrBtSetupMain);
}

// 0x000a6d18 VMediaSetup::OnBtnDropdownClicked
void VMediaSetup::OnBtnDropdownClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_pListMediaSetup) {
        LogNull("m_pListMediaSetup", "OnBtnDropdownClicked", 0x3f9);
        return;
    }
    if (!m_pDropdownSetup) {
        LogNull("m_pDropdownSetup", "OnBtnDropdownClicked", 0x3fb);
        return;
    }
    if (m_pListMediaSetup->GetSelectedIndex() != -1) {
        ItemBase* item = m_pListMediaSetup->GetItem(m_pListMediaSetup->GetSelectedIndex());
        if (item) item->SetSelected(false);
    }
    // The unmount row is the list's fourth, or third with Bluetooth removed.
    const int row = VBTProxy::Instance()->IsBtFunctionAvailable() ? kRowUnmount : kRowBluetooth;
    m_pDropdownSetup->ShowDropDown(true, row, true);
}

// 0x000a6e3c VMediaSetup::OnBtnUnmountClicked
void VMediaSetup::OnBtnUnmountClicked(Item*, int32_t x, int32_t, int32_t) {
    if (!m_pDropdownSetup) {
        LogNull("m_pDropdownSetup", "OnBtnUnmountClicked", 0x41b);
        return;
    }
    if (x != -1) VCursorLogic::Instance()->ClearCursor(true);
    m_pDropdownSetup->ShowDropDown(false, 0, true);
}

// STOCK-QUIRK: the 1000 ms unmount timer is a VControlTask timer started
// from this (VDisplayTask) thread.
// Stock 0x000a6f40 (vtable slot 0x138; no decompile export).
void VMediaSetup::OnBtnDropdownSdClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_pDropdownSetup) {
        LogNull("m_pDropdownSetup", "OnBtnDropdownSdClicked", 0x42e);
        return;
    }
    VControlTask::Instance()->StartUnmountingTimer(kUnmountTimerMs, kUnmountWaitSd);
    VMediaProxy::Instance()->OnUnmountOpera(2);
    m_pDropdownSetup->ShowDropDown(false, 0, true);
}

// The USB port's device: the USB stick (1) or, with an iPod present, 4.
// 0x000a7000 VMediaSetup::OnBtnDropdownUsbClicked
void VMediaSetup::OnBtnDropdownUsbClicked(Item*, int32_t, int32_t, int32_t) {
    if (!m_pDropdownSetup) {
        LogNull("m_pDropdownSetup", "OnBtnDropdownUsbClicked", 0x440);
        return;
    }
    if (!VAudioProxy::Instance()->IsMediaDeviceAvailable(kAvailIpod)) {
        VControlTask::Instance()->StartUnmountingTimer(kUnmountTimerMs, kUnmountWaitUsb);
        VMediaProxy::Instance()->OnUnmountOpera(1);
    } else {
        VControlTask::Instance()->StartUnmountingTimer(kUnmountTimerMs, kUnmountWaitIpod);
        VMediaProxy::Instance()->OnUnmountOpera(4);
    }
    m_pDropdownSetup->ShowDropDown(false, 0, true);
}

// TODO(phase3i): stock also disables both rows during a CarPlay call (audio
// mode 0x0c with VCarPlayProxy 0x0032d4f0 state 3 / 5) and, for Sound, during
// CarLife (0x0036d220), CarPlay (0x00330be4), Android Auto (0x003856e8) or
// MirrorLink (VControlTask 0x00036674) navigation.
// 0x000a720c VMediaSetup::UpdateSoundAndBTState
void VMediaSetup::UpdateSoundAndBTState() {
    const bool bt_busy = VBTProxy::Instance()->GetBtPowerState() != 0;
    const int sound_state = bt_busy ? 2 : 0;
    const int bt_state = bt_busy ? 2 : 0;
    if (!m_pListMediaSetup) {
        LogNull("m_pListMediaSetup", "UpdateSoundAndBTState", 0x4a8);
        return;
    }
    IgdtButton* pBtnSound = ListButton(m_pListMediaSetup, kRowSound);
    if (!pBtnSound) {
        LogNull("ib", "UpdateSoundAndBTState", 0x4ab);
    } else {
        pBtnSound->SetState(sound_state);
    }
    IgdtButton* pBtnBluetooth = ListButton(m_pListMediaSetup, kRowBluetooth);
    if (!pBtnBluetooth) {
        LogNull("ib", "UpdateSoundAndBTState", 0x4b0);
        return;
    }
    pBtnBluetooth->SetState(bt_state);
}

// 0x000a784c VMediaSetup::OnNaviUpdateSoundState
void VMediaSetup::OnNaviUpdateSoundState(bool active) {
    if (!m_pListMediaSetup) {
        LogNull("m_pListMediaSetup", "OnNaviUpdateSoundState", 0x4c4);
        return;
    }
    IgdtButton* pBtnSound = ListButton(m_pListMediaSetup, kRowSound);
    if (!pBtnSound) {
        LogNull("ib", "OnNaviUpdateSoundState", 0x4c7);
        return;
    }
    // TODO(phase3i): with active false, stock also checks the CarLife /
    // CarPlay / Android Auto / MirrorLink navigation and CarPlay call states
    // as in UpdateSoundAndBTState.
    const bool busy = active || VBTProxy::Instance()->GetBtPowerState() != 0;
    pBtnSound->SetState(busy ? 2 : 0);
}
