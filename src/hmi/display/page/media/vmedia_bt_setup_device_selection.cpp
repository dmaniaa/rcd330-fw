// Stock source: display/page/media/vmedia_bt_setup_device_selection.cpp
#include "display/page/media/vmedia_bt_setup_device_selection.h"

#include <string.h>

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const char kFile[] = "display/page/media/vmedia_bt_setup_device_selection.cpp";
const uint8_t kScreen = 0x50;
const uint8_t kScrBtSearch = 0x07;
const uint8_t kPopupBtNotReady = 0x46;
const uint8_t kAudioModeBt = 8;
// SetAudioMediaChannelForMediaPage device index 5: BT A2DP.
const uint8_t kMediaPageDeviceBt = 5;
const int kRowCount = 6;

const int kKeyTuneOk = 6;
const int kKeyTuneUp = 7;
const int kKeyTuneDown = 8;

const uint32_t kTintRegion2Platform1 = 0xff309048u;
const uint32_t kTintRegion2 = 0xff1e5affu;
const uint32_t kTintDefault = 0xffe6be00u;

const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;

const uint32_t kStrBluetoothDevices = 0x719;
const uint32_t kStrSearchForDevices = 0x767;

// Cursor (0x42103235..3d) and headline divider (0x42103247..49) parts.
const uint32_t kTintTags[] = {0x42103235, 0x42103236, 0x42103237, 0x42103238, 0x42103239, 0x4210323a,
                              0x4210323b, 0x4210323c, 0x4210323d, 0x42103247, 0x42103248, 0x42103249};

const uint32_t kRowTags[kRowCount] = {0x40101551, 0x40101556, 0x4010155b, 0x40101560, 0x40101565, 0x4010156a};
const int32_t kRowY[kRowCount] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

uint32_t PageTint() {
    if (VAppConnectProxy::Instance()->GetRegionMode() != 2) return kTintDefault;
    return VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
}

// Stock reads the list's original rows (+0x8c) inline.
VSelectButtonCtrl* RowButton(StaticList* list, int row) {
    return list ? dynamic_cast<VSelectButtonCtrl*>(list->GetItem(row)) : 0;
}

} // namespace

// 0x000770fc VMediaBtSetupDeviceSelection::IgdtKeyHandler
unsigned VMediaBtSetupDeviceSelection::IgdtKeyHandler(const IgdtKeyEvent* ev) {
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

// 0x00078a80 VMediaBtSetupDeviceSelection::VMediaBtSetupDeviceSelection
VMediaBtSetupDeviceSelection::VMediaBtSetupDeviceSelection()
    : m_pList(0), m_device_count(0), m_pending_index(-1), m_requested_device(0), m_force_update(0) {
    const uint32_t tint = PageTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    if (!ControlCreator::CreateComposite(this, kScreen, 0x4010154f, 0, 0, 800, 0x1e0, 3)) {
        LogNull("pBackground", "vmedia_bt_setup_device_selection", 0xe2);
    }

    IgdtTextItem* pHeadLineText = new IgdtTextItem(0x45c);
    pHeadLineText->SetText(kStrBluetoothDevices);
    AddChild(pHeadLineText);

    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0xc, 0x42103247, 0));
    parts.push_back(new IgdtImageItem(8, 0x3d, 0xe, 0xc, 0x42103248, 0));
    parts.push_back(new IgdtImageItem(0x16, 0x3d, 8, 0xc, 0x42103249, 0));
    AddChild(new CompositeItem(0, 0x3d, 800, 0xc, 0, 0, 1, parts, 0x40101577));

    IgdtButton* pBtnBack =
        new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0x40101571, 0x1000749, 0x40101572, 0x100074a, 0, (IgdtTextItem*)0, 0, 0);
    connect(pBtnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
            SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
    AddChild(pBtnBack);

    parts.clear();
    parts.push_back(new IgdtImageItem(0, 0x3f, 8, 10, 0x4210322c, 0));
    parts.push_back(new IgdtImageItem(8, 0x3f, 0x18, 10, 0x4210322d, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x3f, 8, 10, 0x4210322e, 0));
    parts.push_back(new IgdtImageItem(0, 0x49, 8, 0xf, 0x4210322f, 0));
    parts.push_back(new IgdtImageItem(8, 0x49, 0x18, 0xf, 0x42103230, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x49, 8, 0xf, 0x42103231, 0));
    parts.push_back(new IgdtImageItem(0, 0x58, 8, 0xf, 0x42103232, 0));
    parts.push_back(new IgdtImageItem(8, 0x58, 0x18, 0xf, 0x42103233, 0));
    parts.push_back(new IgdtImageItem(0x20, 0x58, 8, 0xf, 0x42103234, 0));
    AddChild(new CompositeItem(0, 0x3f, 800, 0x19b, 0, 0, 3, parts, 0));

    static const char* const kSlots[kRowCount] = {
        SLOT(OnItem1(Item*, int32_t, int32_t, int32_t)), SLOT(OnItem2(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem3(Item*, int32_t, int32_t, int32_t)), SLOT(OnItem4(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem5(Item*, int32_t, int32_t, int32_t)), SLOT(OnItem6(Item*, int32_t, int32_t, int32_t))};
    static const int kNullLines[kRowCount] = {0x143, 0x153, 0x160, 0x16d, 0x17a, 0x187};
    ItemContainer rows;
    // STOCK-QUIRK: each row is a page child and a list row.
    for (int i = 0; i < kRowCount; ++i) {
        VSelectButtonCtrl* row = ControlCreator::CreateSelectButton(kScreen, kRowTags[i], 0x16, kRowY[i], 0x2f6, 0x47, 1);
        if (!row) {
            LogNull(i == 0 ? "fixedButton" : "pBtn", "vmedia_bt_setup_device_selection", kNullLines[i]);
            continue;
        }
        AddChild(row);
        connect(row, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kSlots[i]);
        if (i == 0) row->SetText(0, kStrSearchForDevices);
        row->SetTextColor(kTextColorNormal, kTextColorDisabled);
        IgdtTextItem* text = row->GetTextItem(0);
        if (!text) {
            LogNull(i == 0 ? "pTextfixedButton" : "pText", "vmedia_bt_setup_device_selection", kNullLines[i] + 5);
        } else {
            text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        rows.push_back(row);
    }

    CompositeItem* cursor = ControlCreator::CreateComposite(kScreen, 0x40101570, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (!cursor) {
        LogNull("cursor", "vmedia_bt_setup_device_selection", 0x18f);
    } else {
        AddChild(cursor);
        for (size_t i = 0; i < rows.size(); ++i) {
            if (IgdtButton* btn = dynamic_cast<IgdtButton*>(rows[i])) btn->SetCursor(cursor);
        }
    }

    m_pList = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, rows, 0, 0x40101550, 0x4010156f, 0x44, -3);
    AddChild(m_pList);
}

// No origin tag: stock's destructor is not exported as a separate function.
VMediaBtSetupDeviceSelection::~VMediaBtSetupDeviceSelection() {}

// Stock 0x00077244 (vtable slot 0xf0; no decompile export).
int VMediaBtSetupDeviceSelection::GetScreenId() const {
    return kScreen;
}

// Stock 0x00077e8c (no decompile export).
void VMediaBtSetupDeviceSelection::Start() {
    initialize();
    VBasePage::Start();
}

// 0x00077df4 VMediaBtSetupDeviceSelection::initialize
void VMediaBtSetupDeviceSelection::initialize() {
    UpdateList();
    if (!m_pList) {
        LogNull("m_pList", "initialize", 0x233);
        return;
    }
    m_pList->TakeCursor();
}

// A device picked while BT was not ready connects once BT is ready.
// 0x0007724c VMediaBtSetupDeviceSelection::PopFront
void VMediaBtSetupDeviceSelection::Resume() {
    if (!m_pList) {
        LogNull("m_pList", "PopFront", 0x1d3);
    } else {
        m_pList->TakeCursor();
    }
    VBasePage::Resume();
    if (VBTProxy::Instance()->IsBtReady()) ConnectPendingDevice();
    else if (m_pending_index != -1) {
        m_pending_index = -1;
        m_requested_device = 0;
    }
}

void VMediaBtSetupDeviceSelection::ConnectPendingDevice() {
    VBTProxy* bt = VBTProxy::Instance();
    if (m_pending_index == -1 || !bt->IsBtReady()) return;
    const uint8_t device = static_cast<uint8_t>(m_pending_index);
    m_pending_index = -1;
    if (!bt->RequestConnect(device, kBtProfileAvrcp)) m_requested_device = 0;
}

// Stock 0x00077ea4 (no decompile export).
void VMediaBtSetupDeviceSelection::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt) return;
    if (msg.grp != 0x1f && msg.grp != 0x20) return;
    if (msg.sub == 6 || msg.sub == 7) {
        UpdateList();
        VBTProxy* bt = VBTProxy::Instance();
        if (msg.sub != 7 || msg.len != 0x8e || !m_requested_device || msg.data[8] != m_requested_device) return;
        if ((msg.data[0] != 0 && msg.data[0] != 0x80) || msg.data[1] || msg.data[2] || msg.data[3]) {
            m_requested_device = 0;
            VDisplayProxy::Instance()->ShowPopPage(0xa1);
        } else if (bt->GetConnectedA2dpDevid() == m_requested_device) {
            m_requested_device = 0;
            if (bt->GetCallNum()) {
                VDisplayProxy::Instance()->ShowPopPage(0x1c);
                return;
            }
            VAudioProxy* audio = VAudioProxy::Instance();
            if (audio->GetAudioMode() == kAudioModeBt) VDisplayProxy::Instance()->InsertPage(2);
            else audio->SetAudioMediaChannelForMediaPage(kMediaPageDeviceBt);
        }
    } else if (msg.sub == 0x3e && m_pending_index != -1 && VBTProxy::Instance()->IsBtReady()) {
        VDisplayProxy::Instance()->ForceClosePage(kPopupBtNotReady);
        ConnectPendingDevice();
    } else if (msg.sub == 8) {
        m_force_update = 1;
        UpdateList();
    }
}

// Stock 0x0007741c (vtable slot 0x118; no decompile export).
void VMediaBtSetupDeviceSelection::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) {
        OnBtnBackClicked(0, 0, 0, 0);
    }
}

// 0x000773e8 VMediaBtSetupDeviceSelection::OnBtnBackClicked
void VMediaBtSetupDeviceSelection::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// Stock 0x000773fc (no decompile export).
void VMediaBtSetupDeviceSelection::OnItem1(Item*, int32_t, int32_t, int32_t) {
    VBTProxy::Instance()->SetBtSourcePage(kScreen);
    VDisplayProxy::Instance()->PushPage(kScrBtSearch);
}

// True when the device count or any listed name differs from the proxy's.
// 0x00077454 VMediaBtSetupDeviceSelection::IsNeedUpdataList
bool VMediaBtSetupDeviceSelection::IsNeedUpdataList() {
    if (!m_pList) {
        LogNull("m_pList", "IsNeedUpdataList", 0x3f6);
        return false;
    }
    VBTProxy* bt = VBTProxy::Instance();
    const int count = bt->GetPairedBtAudioListNum();
    if (count != m_pList->GetDisplayedItemCount() - 1) return true;
    for (int i = 1; i <= count; ++i) {
        m_pList->RestoreItem(i, true);
        VSelectButtonCtrl* btn = RowButton(m_pList, i);
        if (!btn) {
            LogNull("pBtn", "IsNeedUpdataList", 0x408);
            continue;
        }
        IgdtTextItem* text = btn->GetTextItem(0);
        if (!text) {
            LogNull("(IgdtTextItem*)pBtn->GetTextItem(0)", "IsNeedUpdataList", 0x40a);
            continue;
        }
        if (text->GetText() != bt->GetPairedBtAudioListName(i - 1)) return true;
    }
    return false;
}

// Rows 1..count show the paired audio devices (checked when connected); the
// rest are removed.
// 0x000779d0 VMediaBtSetupDeviceSelection::UpdateList
void VMediaBtSetupDeviceSelection::UpdateList() {
    if (!IsNeedUpdataList() && m_force_update == 0) return;
    if (!m_pList) {
        LogNull("m_pList", "UpdateList", 0x24b);
        m_force_update = 0;
        return;
    }
    VBTProxy* bt = VBTProxy::Instance();
    const int count = bt->GetPairedBtAudioListNum();
    m_device_count = count;
    for (int i = 1; i <= count; ++i) {
        m_pList->RestoreItem(i, true);
        VSelectButtonCtrl* btn = RowButton(m_pList, i);
        if (!btn) {
            LogNull("pBtn", "UpdateList", 0x253);
            continue;
        }
        const bool connected = IsConnected(i - 1);
        btn->SetSelectIndex(connected ? 0 : -1);
        btn->SetText(0, bt->GetPairedBtAudioListName(i - 1).toUtf8().constData());
        // Stock SetTxtPos (0x002e074c) leaves room for the connection mark.
        if (IgdtTextItem* text = btn->GetTextItem(0)) text->SetRelX(connected ? 0x47 : 0x18);
    }
    for (int i = count + 1; i < kRowCount; ++i) m_pList->RemoveItem(i, true);
    m_force_update = 0;
}

// 0x000773a8 VMediaBtSetupDeviceSelection::IsConnected
bool VMediaBtSetupDeviceSelection::IsConnected(int index) const {
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->IsA2dpConnected()) return false;
    return bt->GetPairedBtAudioListDevid(index) == bt->GetConnectedA2dpDevid();
}

// With an iPod mounted (device state bit 0x08), stock compares the device's
// name with the iPod's (VMediaProxy 0x000d8750) and, on a match, passes it
// to 0x000d5864 and shows popup 0x8e instead of connecting.
// 0x00077ef0 VMediaBtSetupDeviceSelection::IsDeviceRowBlocked
bool VMediaBtSetupDeviceSelection::IsDeviceRowBlocked(int index) const {
    const VMediaProxy* media = VMediaProxy::Instance();
    if ((media->GetDeviceState() & 0x08) == 0) return false;
    const QByteArray name = VBTProxy::Instance()->GetPairedBtAudioListName(index).toUtf8();
    const char* ipod = media->GetState().ipod_name;
    const size_t ipod_len = strlen(ipod);
    if (!ipod_len || static_cast<size_t>(name.size()) < ipod_len ||
        memcmp(name.constData(), ipod, ipod_len) != 0) return false;
    VDisplayProxy::Instance()->ShowPopPage(0x8e);
    return true;
}

// The shared body of OnItem2..6: a connected device becomes the BT audio
// source; any other connects (or waits for BT, popup 0x46).
void VMediaBtSetupDeviceSelection::OnDeviceItem(int index) {
    if (IsDeviceRowBlocked(index)) return;
    if (VBTProxy::Instance()->GetCallNum()) {
        VDisplayProxy::Instance()->ShowPopPage(0x1c);
        return;
    }
    if (!m_pList) {
        LogNull("m_pList", "OnItem", 0x2ef);
        return;
    }
    VSelectButtonCtrl* btn = RowButton(m_pList, index + 1);
    if (!btn) {
        LogNull("pBtn", "OnItem", 0x2f2);
        return;
    }
    if (IsConnected(index)) {
        btn->SetSelectIndex(0);
        VAudioProxy* audio = VAudioProxy::Instance();
        if (audio->GetAudioMode() == kAudioModeBt) VDisplayProxy::Instance()->InsertPage(2);
        else audio->SetAudioMediaChannelForMediaPage(kMediaPageDeviceBt);
        return;
    }
    btn->SetSelectIndex(-1);
    VBTProxy* bt = VBTProxy::Instance();
    const uint8_t device = bt->GetPairedBtAudioListDevid(index);
    if (!device) return;
    m_requested_device = device;
    if (!bt->IsBtReady()) {
        m_pending_index = device;
        VDisplayProxy::Instance()->ShowPopPage(kPopupBtNotReady);
        return;
    }
    if (!bt->RequestConnect(device, kBtProfileAvrcp)) m_requested_device = 0;
}

// 0x00078874 VMediaBtSetupDeviceSelection::OnItem2
void VMediaBtSetupDeviceSelection::OnItem2(Item*, int32_t, int32_t, int32_t) {
    OnDeviceItem(0);
}

// 0x00078668 VMediaBtSetupDeviceSelection::OnItem3
void VMediaBtSetupDeviceSelection::OnItem3(Item*, int32_t, int32_t, int32_t) {
    OnDeviceItem(1);
}

// 0x00078458 VMediaBtSetupDeviceSelection::OnItem4
void VMediaBtSetupDeviceSelection::OnItem4(Item*, int32_t, int32_t, int32_t) {
    OnDeviceItem(2);
}

// 0x0007824c VMediaBtSetupDeviceSelection::OnItem5
void VMediaBtSetupDeviceSelection::OnItem5(Item*, int32_t, int32_t, int32_t) {
    OnDeviceItem(3);
}

// 0x00078040 VMediaBtSetupDeviceSelection::OnItem6
void VMediaBtSetupDeviceSelection::OnItem6(Item*, int32_t, int32_t, int32_t) {
    OnDeviceItem(4);
}
