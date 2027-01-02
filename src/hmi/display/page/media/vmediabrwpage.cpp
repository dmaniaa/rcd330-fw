// Stock source: display/page/media/vmediabrwpage.cpp
#include "display/page/media/vmediabrwpage.h"

#include <algorithm>
#include <QtCore/QTimer>
#include <stdio.h>
#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/sliderengine.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/dynamiclist.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/controls/controlparts/vmediabrwlistbtnctrl.h"
#include "display/controls/controlparts/vplaylistbuttonctrl.h"
#include "display/controls/controlparts/vstateiconchangbuttonctr.h"
#include "display/display_msg.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::DynamicList;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemBase;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Scrollbar;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VCursorLogic;
using STDPlusLogicalControlLibrary::VMediaBrwListBtnCtrl;
using STDPlusLogicalControlLibrary::VPlayListButtonCtrl;
using STDPlusLogicalControlLibrary::VStateIconChangButtonCtr;

#define BRW_LOG(func, line, ...)                                                    \
    do {                                                                            \
        log_simple("INFO", __VA_ARGS__);                                            \
        printlog(3, "INFO", kFile, func, line, __VA_ARGS__);                        \
    } while (0)

namespace {

const char kFile[] = "display/page/media/vmediabrwpage.cpp";
const uint8_t kScreen = 0x4f;
const uint8_t kScrMediaMain = 0x52;
const uint8_t kPopRestricted = 0xa4;
const uint8_t kPopNoSubfolder = 0x1f;

// Keys (IgdtKeyEvent code >> 8).
const int kKeyRadio = 1;
const int kKeyTunePush = 6;
const int kKeyTuneUp = 7;
const int kKeyTuneDown = 8;

// Audio modes (VAudioProxy::GetAudioMode).
const int kModeAux = 4;
const int kModeUsb = 5;
const int kModeIpod = 6;
const int kModeSd = 7;
const int kModeBt = 8;

// Page types (+0x70).
const int kTypeNone = 0;
const int kTypeUsb = 1;
const int kTypeSd = 2;
const int kTypeIpod = 4;
const int kTypeBt = 6;
const int kTypeAux = 7;

// Timers.
const int kFollowModeMs = 60000;
const int kPlayModeMs = 1000;
const int kLoadingMs = 3000;
const int kPlayWaitMs = 3000;
const int kTrackErrorMs = 3000;
const int kNoPlayFileMs = 2000;

// IGDT nodes.
const uint32_t kBranchListState = 0x10006d0;   // 0 list, 1 no file, 2 loading, 3 blank
const uint32_t kBranchPlayRow = 0x10006d1;     // 1: no play row
const uint32_t kBranchPlayButtons = 0x10006d2; // 0 three, 1 two, 2 one
const uint32_t kBranchItemLoading = 0x1000721;
const uint32_t kBranchLevel = 0x1000722;
const uint32_t kNodePlayRowLine = 0x4010135f;
const uint32_t kNodeTextCenter = 0x45100463;
const uint32_t kNodeTextCenterB = 0x45100464;

// String ids (Ghidra resolves several to unrelated .rodata strings).
const uint32_t kStrUsb = 0xf4;
const uint32_t kStrIpod = 0xf1;
const uint32_t kStrAux = 0xee;
const uint32_t kStrSdCard = 0xdba3;
const uint32_t kStrBtAudio = 0xdbb2;
const uint32_t kStrSource = 0xcd53;
const uint32_t kStrTrackError = 0xca49;
const uint32_t kStrDrmError = 0xca90;
const uint32_t kStrNoPlayFile = 0xcaf3;
const uint32_t kStrNoPlayable = 0xcb2d;
const uint32_t kStrNoPlayableHint = 0xd8;
const uint32_t kStrLoadingFailed = 0xcb02;
const uint32_t kStrAuxActive = 0xcb3c;
const uint32_t kStrAuxHint = 0xd9;

// Region tints.
const uint32_t kTintDefault = 0xffe6be00;
const uint32_t kTintRegion2 = 0xff1e5aff;
const uint32_t kTintRegion2Platform1 = 0xffc00010;

// The list rows (InitListItem): row 0 the play-mode row, rows 1..17 data.
const int kRowCount = 18;
const int kRowX = 0x16;
const int kRowY = 0x3f;
const int kRowW = 0x2f4;
const int kRowNarrowW = 0x2ad;
const int kRowH = 0x47;
const int kRowPitch = 0x44;

// Stock 0x00412410: the iPod category of (category - 1) * 5 + level (5
// levels per category).
const uint8_t kIpodCategory[] = {1, 1, 4, 0, 0, 2, 2, 3, 4, 0, 3, 3, 4, 0, 0, 4, 4, 0, 0, 0,
                                 5, 5, 4, 0, 0, 6, 6, 2, 3, 4, 7, 7, 3, 4, 0, 8, 8, 0, 0, 0};
// Stock 0x00412404 / 0x00412460 / 0x0041248c: the folder icon state of a
// list type < 3.
const int kListTypeState[] = {9, 8, 1};
// Stock 0x00412440 / 0x0041246c: the icon state of an iPod category 1..8.
const int kIpodCategoryState[] = {1, 6, 7, 3, 0, 2, 4, 5};

// Stock DAT_00a0d0a1: the last selection came from the knob push.
bool g_knob_push = false;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

uint16_t RdU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

int32_t RdI32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}

uint16_t RdBe16(const uint8_t* p) {
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

int AudioMode() {
    return VAudioProxy::Instance()->GetAudioMode();
}

bool IsRegion2() {
    return VAppConnectProxy::Instance()->GetRegionMode() == 2;
}

uint32_t RegionTint(uint32_t normal) {
    if (!IsRegion2()) return normal;
    return VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
}

void SetTints(uint32_t first, uint32_t last, uint32_t normal) {
    const uint32_t tint = RegionTint(normal);
    for (uint32_t tag = first; tag <= last; ++tag) hmi_wrapper_igdt_set_color(tag, tint);
}

void SetStates(const uint32_t* tags, size_t n, int value) {
    for (size_t i = 0; i < n; ++i) hmi_wrapper_igdt_set_state(tags[i], static_cast<uint16_t>(value));
}

// The separate VIP eCall mute gate raises popup slot 0xa4.
bool IsPowerRestricted() {
    return VPowerProxy::Instance()->GetECallMuteStatus();
}

bool IsBtAudioOffered() {
    return VBTProxy::Instance()->IsBtFunctionAvailable();
}

// The source list loses a row in region 2 on platform 2 and with app
// sub-mode 1 (0x001126b4 / 0x00110794).
uint16_t SourceRowCount() {
    uint16_t n = IsBtAudioOffered() ? 4 : 3;
    const bool lowline = IsRegion2() && VPowerProxy::Instance()->GetPlatformType() == 2;
    if (lowline || VAppConnectProxy::Instance()->GetSubMode() == 1) --n;
    return n;
}

// VMediaProxy 0x000d8af0: the medium of a VAudioProxy device index is
// mounted (status 2..9); index 4 AUX, 5 BT.
bool IsMounted(int index) {
    if (index == 4) return VAudioProxy::Instance()->IsMediaDeviceAvailable(4);
    if (index == 5) return VAudioProxy::Instance()->IsMediaDeviceAvailable(5);
    return VMediaProxy::Instance()->GetMediaMountStatus(static_cast<uint8_t>(index)) - 2u < 8u;
}

bool IsBrowsable(int type) {
    return type == kTypeUsb || type == kTypeSd || type == kTypeIpod || type == kTypeBt;
}

bool IsFileType(int type) {
    return type == kTypeUsb || type == kTypeSd || type == kTypeIpod;
}

const uint8_t* BrowsePath() {
    return VMediaProxy::Instance()->GetState().browse_path;
}

const uint8_t* BrowseHeader() {
    return VMediaProxy::Instance()->GetState().browse_header;
}

// Header fields (MSG_MEDIA_APP_BROWSE_ENTRY_INFO_RET, little endian).
uint16_t HeaderTotal(const uint8_t* h) { return RdU16(h + 4); }
uint16_t HeaderCurrent(const uint8_t* h) { return RdU16(h + 6); }
uint16_t HeaderFirst(const uint8_t* h) { return RdU16(h + 8); }
uint16_t HeaderCount(const uint8_t* h) { return RdU16(h + 0x10); }
int32_t HeaderMode(const uint8_t* h) { return RdI32(h + 0x18); }

int IpodCategory(const uint8_t* path) {
    const int idx = (path[1] - 1) * 5 + path[0];
    if (path[1] == 0 || idx < 0 || idx >= static_cast<int>(sizeof(kIpodCategory))) return 0;
    return kIpodCategory[idx];
}

// UpdateListData's first-icon index of an entry type 1..9 / 0x0e (-1: none).
int EntryIcon(int32_t type, int level) {
    switch (type) {
    case 1: return 0xe;
    case 2: return 7;
    case 3: return 0xc;
    case 4: return 0xd;
    case 5: return level == 1 ? 9 : -1;
    case 6: return 8;
    case 7: return 10;
    case 8: return 0xb;
    case 9: return 6;
    case 0xe: return 0x10;
    default: return -1;
    }
}

VMediaBrwListBtnCtrl* AsRow(ItemBase* item) {
    return item ? dynamic_cast<VMediaBrwListBtnCtrl*>(item) : 0;
}

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return bg ? static_cast<ButtonBackground*>(bg) : 0;
}

void RestartTimer(QTimer* timer, int ms) {
    if (!timer) return;
    if (timer->isActive()) timer->stop();
    timer->start(ms);
}

} // namespace

// 0x0011d808 VMediaBrwPage::VMediaBrwPage
VMediaBrwPage::VMediaBrwPage()
    : m_type(kTypeNone),
      m_device(0),
      m_level(0),
      m_ipod_category(0),
      m_entry_count(0xffff),
      m_highlight(0xffff),
      m_follow(false),
      m_followed(false),
      m_play_btn_type(0),
      m_scrollbar_shown(false),
      m_awaiting_path(false),
      m_list_ready(false),
      m_first_update(0),
      m_btn_src_sel(0), m_btn_path1(0), m_btn_path2(0), m_btn_src_level2(0), m_btn_path3(0),
      m_btn_src_level3(0), m_btn_folder1_l3(0), m_btn_path4(0), m_btn_src_level4(0), m_btn_folder1_l4(0),
      m_btn_folder2_l4(0), m_btn_path5(0), m_btn_back(0),
      m_btn1_play(0), m_btn2_play(0), m_btn2_mix(0), m_btn3_play(0), m_btn3_mix(0), m_btn3_repeat(0),
      m_text_center(0), m_text_center_b(0),
      m_follow_timer(0), m_play_mode_timer(0), m_loading_timer(0), m_play_wait_timer(0),
      m_track_error_timer(0), m_no_play_file_timer(0),
      m_item_loading(0), m_list_loading(0), m_text_loading(0), m_text_loading_b(0),
      m_clicked_index(0xffff),
      m_knob_select(false),
      m_first_offset(0),
      m_caching(false),
      m_binding(false),
      m_folder_btn_lock(false),
      m_folder_btn_level(0),
      m_root_btn_lock(false),
      m_shuffle_on(false),
      m_bt_browse_open(false),
      m_bt_playing(false),
      m_bt_awaiting_entries(false),
      m_bt_window_request(-1),
      m_cursor(0),
      m_list(0) {
    memset(m_play_event, 0, sizeof(m_play_event));
    InitPageInfo();
    InitHeadline();
    InitListItem();
    VMediaBrowseCache::Instance()->SetClient(this);
}

// Stock 0x0011d88c area (no decompile export for the destructor).
VMediaBrwPage::~VMediaBrwPage() {
    VMediaBrowseCache::Instance()->SetClient(0);
    delete m_follow_timer;
    if (VControlTask::Instance()) StopTimer(m_play_mode_timer);
    delete m_play_mode_timer;
    delete m_loading_timer;
    delete m_play_wait_timer;
    delete m_track_error_timer;
    delete m_no_play_file_timer;
}

// Stock 0x0010ccdc VMediaBrwPage::GetScreenId (vtable slot 0xf0; no
// decompile export).
int VMediaBrwPage::GetScreenId() const {
    return kScreen;
}

// 0x00116034 VMediaBrwPage::InitPageInfo
void VMediaBrwPage::InitPageInfo() {
    UpdateSourceType();
    m_entry_count = 0xffff;
    m_highlight = 0xffff;
    m_clicked_index = 0xffff;
    m_play_btn_type = 0;
    m_scrollbar_shown = false;
    m_followed = false;
    m_awaiting_path = false;
    m_knob_select = false;
    QTimer** timers[] = {&m_follow_timer, &m_play_mode_timer, &m_loading_timer,
                         &m_play_wait_timer, &m_track_error_timer, &m_no_play_file_timer};
    const char* slot_names[] = {SLOT(SlotFollowModeTimerOut()), SLOT(SlotPlayModeTimerOut()),
                           SLOT(SlotLoadingTimerOut()), SLOT(SlotPlayWaitTimerOut()),
                           SLOT(SlotTrackErrorTimerOut()), SLOT(SlotNoPlayFileTimerOut())};
    for (int i = 0; i < 6; ++i) {
        QTimer* timer = new QTimer(0);
        timer->setSingleShot(true);
        connect(timer, SIGNAL(timeout()), this, slot_names[i]);
        *timers[i] = timer;
    }
    m_list_ready = false;
    m_first_update = 0;
    m_caching = false;
    m_first_offset = 0;
    m_binding = false;
    ResetFollowMode();
}

// 0x001133fc VMediaBrwPage::InitHeadline
void VMediaBrwPage::InitHeadline() {
    BRW_LOG("InitHeadline", 0xaea, " ==== HMI ==== INFO: InitHeadline");
    m_btn_path1 = ControlCreator::CreateButton(this, kScreen, 0x40101524, 0x14, 1, 699, 0x3d, 0);
    m_btn_src_sel = ControlCreator::CreateButton(this, kScreen, 0x40101527, 0x12, 1, 0x4b, 0x3d, 1);
    m_btn_path2 = ControlCreator::CreateButton(this, kScreen, 0x4010152a, 0x5d, 1, 0x272, 0x3d, 0);
    m_btn_src_level2 = ControlCreator::CreateButton(this, kScreen, 0x4010152d, 0x12, 1, 0x4b, 0x3d, 1);
    if (m_btn_src_level2) m_btn_src_level2->Moveable().SetPos(0x5d, 1);
    m_btn_path3 = ControlCreator::CreateButton(this, kScreen, 0x40101530, 0xa8, 1, 0x227, 0x3d, 0);
    m_btn_src_level3 = ControlCreator::CreateButton(this, kScreen, 0x40101533, 0x12, 1, 0x4b, 0x3d, 1);
    if (m_btn_src_level3) m_btn_src_level3->Moveable().SetPos(0x5d, 1);
    m_btn_folder1_l3 = ControlCreator::CreateButton(this, kScreen, 0x40101536, 0x5d, 1, 0x4b, 0x3d, 1);
    if (m_btn_folder1_l3) m_btn_folder1_l3->Moveable().SetPos(0xa8, 1);
    m_btn_path4 = ControlCreator::CreateButton(this, kScreen, 0x40101539, 0xf3, 1, 0x1dc, 0x3d, 0);
    m_btn_src_level4 = ControlCreator::CreateButton(this, kScreen, 0x4010153c, 0x12, 1, 0x4b, 0x3d, 1);
    m_btn_folder1_l4 = ControlCreator::CreateButton(this, kScreen, 0x4010153f, 0x7a, 1, 0x4b, 0x3d, 1);
    m_btn_folder2_l4 = ControlCreator::CreateButton(this, kScreen, 0x40101542, 0xc5, 1, 0x4b, 0x3d, 1);
    m_btn_path5 = ControlCreator::CreateButton(this, kScreen, 0x40101545, 0xf3, 1, 0x1dc, 0x3d, 0);
    m_btn_back = ControlCreator::CreateButton(this, kScreen, 0x40101549, 0x2cf, 1, 0x3d, 0x3d, 1);
    SetButtonTextGlowId(m_btn_path1);
    SetButtonTextGlowId(m_btn_path2);
    SetButtonTextGlowId(m_btn_path3);
    SetButtonTextGlowId(m_btn_path4);
    SetButtonTextGlowId(m_btn_path5);
    if (!ControlCreator::CreateComposite(this, kScreen, 0x40100a32, 0, 0x3d, 800, 0xc, 1)) {
        LogNull("pDivLine", "InitHeadline", 0xb3a);
    }
    SetTints(0x42101443, 0x42101445, kTintDefault);
    const char* const kClicked = SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t));
    connect(m_btn_src_sel, kClicked, this, SLOT(OnBtnSrcSelClicked(Item*, int32_t, int32_t, int32_t)));
    IgdtButton* paths[] = {m_btn_path1, m_btn_path2, m_btn_path3, m_btn_path4, m_btn_path5};
    for (int i = 0; i < 5; ++i)
        connect(paths[i], kClicked, this, SLOT(OnBtnPathClicked(Item*, int32_t, int32_t, int32_t)));
    IgdtButton* roots[] = {m_btn_src_level2, m_btn_src_level3, m_btn_src_level4};
    for (int i = 0; i < 3; ++i)
        connect(roots[i], kClicked, this, SLOT(OnBtnSrcRootClicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn_folder1_l3, kClicked, this, SLOT(OnBtnFolder2Clicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn_folder1_l4, kClicked, this, SLOT(OnBtnFolder1Clicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn_folder2_l4, kClicked, this, SLOT(OnBtnFolder2Clicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn_back, kClicked, this, SLOT(OnBtnBackClicked(Item*, int32_t, int32_t, int32_t)));
}

// 0x00113308 VMediaBrwPage::SetButtonTextGlowId
void VMediaBrwPage::SetButtonTextGlowId(IgdtButton* button) {
    if (!button) {
        LogNull("pButton", "SetButtonTextGlowId", 0x25c3);
        return;
    }
    IgdtTextItem* text = button->GetTextItem(0);
    if (!text) {
        LogNull("pTextItem = dynamic_cast<IgdtTextItem*>(pButton->GetTextItem(0))", "SetButtonTextGlowId", 0x25c7);
        return;
    }
    text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
}

// One play-mode button (the unrolled blocks of InitListItem): the
// background from bg_tag, the dynamic ids from dyn_base (variant node,
// then icon 0, icon 1 at dyn_base + 1..3).
// Stock 0x0011906c (part of InitListItem).
VStateIconChangButtonCtr* VMediaBrwPage::CreatePlayButton(int32_t x, int32_t y, int32_t w, uint32_t tag, uint32_t vis,
                                                          uint32_t dyn_base, uint32_t bg_tag, int bg_form,
                                                          bool with_cursor) {
    ButtonBackground* bg =
        AsBackground(ControlCreator::CreateCompositeBackground(this, kScreen, bg_tag, x, y, w, kRowH, bg_form));
    return new VStateIconChangButtonCtr(x, y, w, kRowH, tag, vis, tag + 1, dyn_base + 3, bg, 0,
                                        with_cursor ? m_cursor : 0, tag, dyn_base + 1, dyn_base + 2, dyn_base + 3);
}

// One data row i (1..17) or the play row (0) of InitListItem.
// Stock 0x0011906c (part of InitListItem).
VMediaBrwListBtnCtrl* VMediaBrwPage::CreateRow(int i) {
    const int32_t y = kRowY + kRowPitch * i;
    uint32_t touch;
    uint32_t vis;
    if (i == 0) {
        touch = 0x40101360;
        vis = 0x10006eb;
    } else {
        touch = 0x40101378 + 0x19 * (i - 1);
        vis = 0x10006ee + 3 * (i - 1);
    }
    // STOCK-QUIRK: rows 12..17 build their backgrounds one row higher
    // (0x0011906c passes y - 0x44 from row 12 on).
    const int32_t bg_y = (i >= 12) ? y - kRowPitch : y;
    ButtonBackground* bg =
        AsBackground(ControlCreator::CreateCompositeBackground(this, kScreen, touch + 1, kRowX, bg_y, kRowW, kRowH, 0));
    ButtonBackground* narrow = AsBackground(
        ControlCreator::CreateCompositeBackground(this, kScreen, touch + 3, kRowX, bg_y, kRowNarrowW, kRowH, 3));
    ItemBase* icons[6];
    const uint32_t icon_off[6] = {0xe, 0xf, 0x11, 0x12, 0x14, 0x15};
    for (int k = 0; k < 6; ++k) icons[k] = ControlCreator::CreateImage(this, kScreen, touch + icon_off[k]);
    // Row 0's separator is the play row line (0x4010135f), not touch + 0x17.
    const uint32_t line_tag = (i == 0) ? kNodePlayRowLine : touch + 0x17;
    ItemBase* line = ControlCreator::CreateComposite(this, kScreen, line_tag, kRowX, y + 0x43, kRowW, 3, 1);
    IgdtTextItem* text = new IgdtTextItem(0x2e, y + 6, 0x2c4, 0x30, 0x438 + i, 0, 0, 0, 0, 0x45100450 + i,
                                          touch + 0x16, touch + 0x16);
    if (i == 0) {
        return new VPlayListButtonCtrl(kRowX, y, kRowW, kRowH, 0, vis, touch, vis + 2, text, 0, vis + 1, bg, narrow,
                                       icons[0], icons[1], icons[2], icons[3], icons[4], icons[5], line, m_btn1_play);
    }
    return new VMediaBrwListBtnCtrl(kRowX, y, kRowW, kRowH, 0, vis, touch, vis + 2, text, 0, vis + 1, bg, narrow,
                                    icons[0], icons[1], icons[2], icons[3], icons[4], icons[5], line);
}

// 0x0011906c VMediaBrwPage::InitListItem
void VMediaBrwPage::InitListItem() {
    BRW_LOG("InitListItem", 0x60b, " ==== HMI ==== INFO: InitListItem");
    ControlCreator::CreateComposite(this, kScreen, 0x40100ea3, 0, kRowY, 800, 0x19b, 3);
    m_cursor = ControlCreator::CreateComposite(this, kScreen, 0x40101520, kRowX, kRowY, kRowW, kRowH, 3);
    SetTints(0x42103087, 0x4210308f, kTintDefault);
    m_item_loading = new VLoadingCtrl(0xc, 1000, 0x40101521, 0x3000beb);
    m_list_loading = new VLoadingCtrl(0xc, 1000, 0x40101523, 0x3000bec);
    m_text_loading = ControlCreator::CreateTextItem(this, kScreen, 0x45100462);
    m_text_loading_b = ControlCreator::CreateTextItem(this, kScreen, 0x45100465);
    SetTints(0x42103090, 0x4210309b, 0xffcd5c5c);
    SetTints(0x4210309c, 0x421030a7, kTintDefault);

    const int narrow = m_scrollbar_shown ? 1 : 0;
    m_btn1_play = CreatePlayButton(kRowX, kRowY, kRowNarrowW, 0x4010135c, 0x10006e7, 0x10006e7, 0x4010135e, 0, true);
    if (!m_btn1_play) {
        LogNull("m_pBtn1Play", "InitListItem", 0x6d7);
    } else {
        m_btn1_play->SetStateIcon(narrow);
        m_btn1_play->SetSize(narrow ? kRowNarrowW : kRowW, kRowH);
        AddChild(m_btn1_play);
    }
    m_btn2_play = CreatePlayButton(kRowX, kRowY, 0x156, 0x40101356, 0x10006df, 0x10006df, 0x40101358, 1, true);
    if (!m_btn2_play) {
        LogNull("m_pBtn2Play", "InitListItem", 0x6ea);
    } else {
        m_btn2_play->SetStateIcon(narrow);
        m_btn2_play->SetSize(narrow ? 0x156 : 0x17a, kRowH);
        AddChild(m_btn2_play);
    }
    m_btn2_mix = CreatePlayButton(0x16c, kRowY, 0x157, 0x40101359, 0x10006e3, 0x10006e3, 0x4010135b, 0, false);
    if (!m_btn2_mix) {
        LogNull("m_pBtn2Mix", "InitListItem", 0x701);
    } else {
        SetTints(0x42102a19, 0x42102a19, kTintDefault);
        SetTints(0x42102a1f, 0x42102a1f, kTintDefault);
        m_btn2_mix->SetStateIcon(narrow);
        m_btn2_mix->SetX(narrow ? 0x16c : 400);
        m_btn2_mix->SetSize(narrow ? 0x156 : 0x17a, kRowH);
        AddChild(m_btn2_mix);
    }
    m_btn3_play = CreatePlayButton(kRowX, kRowY, 0xe4, 0x4010134d, 0x10006d3, 0x10006d3, 0x4010134f, 1, true);
    if (!m_btn3_play) {
        LogNull("m_pBtn3Play", "InitListItem", 0x759);
    } else {
        m_btn3_play->SetStateIcon(narrow);
        m_btn3_play->SetSize(narrow ? 0xe4 : 0xfc, kRowH);
        AddChild(m_btn3_play);
    }
    m_btn3_mix = CreatePlayButton(0xfa, kRowY, 0xe5, 0x40101350, 0x10006d7, 0x10006d7, 0x40101352, 1, false);
    if (!m_btn3_mix) {
        LogNull("m_pBtn3Mix", "InitListItem", 0x76b);
    } else {
        SetTints(0x421029e0, 0x421029e0, kTintDefault);
        SetTints(0x421029e6, 0x421029e6, kTintDefault);
        m_btn3_mix->SetStateIcon(narrow);
        m_btn3_mix->SetX(narrow ? 0xfa : 0x112);
        m_btn3_mix->SetSize(narrow ? 0xe5 : 0xfc, kRowH);
        AddChild(m_btn3_mix);
    }
    m_btn3_repeat = CreatePlayButton(0x1df, kRowY, 0xe4, 0x40101353, 0x10006db, 0x10006db, 0x40101355, 0, false);
    if (!m_btn3_repeat) {
        LogNull("m_pBtn3Repeat", "InitListItem", 0x7c6);
    } else {
        SetTints(0x421029ef, 0x421029ef, kTintDefault);
        SetTints(0x421029f8, 0x421029f8, kTintDefault);
        m_btn3_repeat->SetStateIcon(narrow);
        m_btn3_repeat->SetX(narrow ? 0x1df : 0x20e);
        m_btn3_repeat->SetSize(narrow ? 0xe4 : 0xfc, kRowH);
        AddChild(m_btn3_repeat);
    }
    const char* const kClicked = SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t));
    connect(m_btn1_play, kClicked, this, SLOT(OnBtnPlayClicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn2_play, kClicked, this, SLOT(OnBtnPlayClicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn2_mix, kClicked, this, SLOT(OnBtnMixClicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn3_play, kClicked, this, SLOT(OnBtnPlayClicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn3_mix, kClicked, this, SLOT(OnBtnMixClicked(Item*, int32_t, int32_t, int32_t)));
    connect(m_btn3_repeat, kClicked, this, SLOT(OnBtnRepeatClicked(Item*, int32_t, int32_t, int32_t)));

    ItemContainer rows;
    VPlayListButtonCtrl* play_row = static_cast<VPlayListButtonCtrl*>(CreateRow(0));
    if (!play_row) {
        LogNull("pPlayListBtn", "InitListItem", 0x84d);
    } else {
        if (m_play_btn_type == 0) {
            play_row->SetHasPlayButton(false);
        } else {
            play_row->SetHasPlayButton(true);
            if (m_play_btn_type == 1) {
                play_row->SetPlayButton(m_btn1_play);
            } else if (m_play_btn_type == 2) {
                play_row->SetPlayButton(m_btn2_play);
            } else {
                play_row->SetPlayButton(m_btn3_play);
            }
        }
        connect(play_row, kClicked, this, SLOT(OnBtnPlayClicked(Item*, int32_t, int32_t, int32_t)));
        rows.push_back(play_row);
    }
    for (int i = 1; i < kRowCount; ++i) rows.push_back(CreateRow(i));
    // Stock 0x0009d398: every row's focus frame is the shared cursor.
    for (size_t i = 0; i < rows.size(); ++i) {
        IgdtButton* button = dynamic_cast<IgdtButton*>(rows[i]);
        if (button) button->SetCursor(m_cursor);
    }

    m_text_center = ControlCreator::CreateTextItem(this, kScreen, kNodeTextCenter);
    if (!m_text_center) {
        LogNull("m_pTextCenterItem", "InitListItem", 0xaa9);
    } else {
        hmi_wrapper_igdt_set_xy(kNodeTextCenter, static_cast<int16_t>(m_text_center->GetAbsX() + 0x176),
                                static_cast<int16_t>(m_text_center->GetAbsY()));
    }
    m_text_center_b = ControlCreator::CreateTextItem(this, kScreen, kNodeTextCenterB);
    if (!m_text_center_b) {
        LogNull("m_pTextCenterItem_B", "InitListItem", 0xab1);
    } else {
        hmi_wrapper_igdt_set_xy(kNodeTextCenterB, static_cast<int16_t>(m_text_center_b->GetAbsX() + 0x176),
                                static_cast<int16_t>(m_text_center_b->GetAbsY()));
    }

    Scrollbar* scrollbar = Scrollbar::CreateDefault();
    if (!scrollbar) {
        LogNull("pScrollBar", "InitListItem", 0xabb);
    } else {
        AddChild(scrollbar);
        connect(scrollbar, SIGNAL(SigScrollBarDisplayed(bool)), this, SLOT(OnScrollBarDisplayed(bool)));
        connect(scrollbar->GetBackground(), kClicked, this,
                SLOT(OnScorllbarbgPress(Item*, int32_t, int32_t, int32_t)));
        connect(scrollbar->GetUpButton(), kClicked, this, SLOT(OnUpbuttonRelease(Item*, int32_t, int32_t, int32_t)));
        connect(scrollbar->GetDownButton(), kClicked, this,
                SLOT(OnDownbuttonRelease(Item*, int32_t, int32_t, int32_t)));
        connect(scrollbar->GetIndicator(), SIGNAL(SigSliding(Item*, int32_t, int32_t)), this,
                SLOT(OnIndicatorForPage(Item*, int32_t, int32_t)));
        connect(scrollbar->GetUpButton(), SIGNAL(SigHold(Item*, int32_t, int32_t)), this,
                SLOT(OnUpbuttonHold(Item*, int32_t, int32_t)));
        connect(scrollbar->GetDownButton(), SIGNAL(SigHold(Item*, int32_t, int32_t)), this,
                SLOT(OnDownbuttonHold(Item*, int32_t, int32_t)));
    }
    StaticList* pool = new StaticList(kRowX, kRowY, kRowW, 0x198, rows, scrollbar, 0x4010134b, 0x40100ea3, kRowPitch,
                                      -3, true);
    for (int i = 0; i < pool->GetItemOriginalNum(); ++i) {
        IgdtButton* button = dynamic_cast<IgdtButton*>(pool->GetItem(i));
        if (button) button->SetTextColor(0xffffffff, 0x73737373);
        SetButtonTextGlowId(button);
    }
    m_list = new DynamicList(pool, this, 0);
    connect(m_list, SIGNAL(SigItemClicked(Item*, int32_t, int32_t)), this,
            SLOT(OnItemClicked(Item*, int32_t, int32_t)));
    connect(m_list, SIGNAL(SigBindDataFinish()), this, SLOT(SlotBindDataFinish()));
    AddChild(m_list);
    AddChild(m_item_loading);
    AddChild(m_list_loading);
}

// 0x00115f88 VMediaBrwPage::UpdateSourceType (name ours): the page type and
// device of the current audio mode.
void VMediaBrwPage::UpdateSourceType() {
    switch (AudioMode()) {
    case kModeAux: m_type = kTypeAux; break;
    case kModeUsb: m_type = kTypeUsb; m_device = 1; break;
    case kModeIpod: m_type = kTypeIpod; m_device = 3; break;
    case kModeSd: m_type = kTypeSd; m_device = 2; break;
    case kModeBt: m_type = kTypeBt; break;
    default: m_type = kTypeNone; break;
    }
    if (IsActive()) SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
}

// 0x0010f768 VMediaBrwPage::ResetFollowMode (name ours): the list follows
// the playing track unless the iPod / BT player says otherwise.
void VMediaBrwPage::ResetFollowMode() {
    const int mode = AudioMode();
    if (mode == kModeBt) {
        m_follow = m_bt_browse.follow;
    } else if (mode == kModeSd || mode == kModeUsb) {
        m_follow = true;
        m_followed = false;
    } else if (mode == kModeIpod) {
        // Stock VMediaProxy +0x2090 (0x000d8bfc): item 0x2e, not cached in
        // ours (TODO(phase3i) CarPlay state); 0 keeps follow mode on.
        m_follow = true;
        m_followed = false;
    }
    StopTimer(m_follow_timer);
}

// Stock 0x0010eec4: restart a timer (stop first when running).
void VMediaBrwPage::StartTimer(QTimer* timer, int ms) {
    RestartTimer(timer, ms);
    if (timer && timer == m_play_mode_timer) VControlTask::Instance()->SetBrowsePlayModeTimerActive(timer->isActive());
}

// Stock 0x0010f488: stop a running timer.
void VMediaBrwPage::StopTimer(QTimer* timer) {
    if (timer && timer->isActive()) timer->stop();
    if (timer && timer == m_play_mode_timer) VControlTask::Instance()->SetBrowsePlayModeTimerActive(false);
}

// 0x001117a4 VMediaBrwPage::HideItemLoading
void VMediaBrwPage::HideItemLoading() {
    hmi_wrapper_igdt_set_branch(kBranchItemLoading, 0);
    if (!m_item_loading) {
        LogNull("m_pItemLoading", "HideItemLoading", 0x24b4);
        return;
    }
    if (m_item_loading->IsActive()) m_item_loading->SetActive(false);
}

// 0x001116f4 VMediaBrwPage::HideListLoading
void VMediaBrwPage::HideListLoading() {
    if (!m_list_loading) {
        LogNull("m_pListLoading", "HideListLoading", 0x248c);
        return;
    }
    if (m_list_loading->IsActive()) m_list_loading->SetActive(false);
}

// 0x00114afc VMediaBrwPage::Start
void VMediaBrwPage::Start() {
    m_folder_btn_level = 0;
    SetActive(true);
    m_folder_btn_lock = false;
    m_root_btn_lock = false;
    m_list->SetFixedLineCount(0, true);
    SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
    if (m_type == kTypeNone) {
        m_list->GetSliderEngine()->Stop();
        VCursorLogic::Instance()->ClearCursor(true);
        m_list->CaptureCursor();
        m_followed = false;
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
        StopTimer(m_play_mode_timer);
        ShowBlankList();
        m_level = 0;
        m_list->ScrollToItem(0);
        m_entry_count = IsBtAudioOffered() ? 4 : 3;
        ShowPlayModeBtnForPath(0);
        m_list->SetFixedLineCount(m_entry_count, true);
        m_list->SetItemNum(m_entry_count, 0);
        hmi_wrapper_igdt_set_branch(kBranchLevel, static_cast<uint16_t>(m_level));
        hmi_wrapper_igdt_set_branch(kBranchListState, 0);
        RefreshList();
    } else {
        SetAwaitingLevel();
        VCursorLogic::Instance()->ClearCursor(true);
        m_list->UpdateList();
        m_list->CaptureCursor();
        ShowListLoading();
        ShowBlankList();
        if (m_type == kTypeAux) {
            ShowAuxContent();
        } else if (m_type == kTypeBt) {
            StartBtBrowse(false);
        } else {
            VMediaBrowseCache::Instance()->StopFetch();
            const bool ipod_status0 = VAudioProxy::Instance()->GetActualAudioChannel() == kModeIpod &&
                                      VMediaProxy::Instance()->GetPlayMode() == '0';
            VMediaProxy::Instance()->OnStartBrowse(static_cast<uint8_t>(m_device), ipod_status0 ? 1 : 0, 0x14);
            // TODO(phase3i): the iPod resumes a pending browse here
            // (VMediaProxy +0x2088 0x000d5a24 / 0x000d5a14, 0x001148c4);
            // the flag has no writer in ours.
        }
    }
    VBasePage::Start();
}

// 0x0010df70 VMediaBrwPage::SetAwaitingLevel (name ours): level 6 until
// the first path info.
void VMediaBrwPage::SetAwaitingLevel() {
    uint8_t empty[0xa8];
    memset(empty, 0, sizeof(empty));
    m_level = 6;
    UpdateLevelIconStates(empty);
    hmi_wrapper_igdt_set_branch(kBranchLevel, static_cast<uint16_t>(m_level));
    ShowPlayModeBtnForPath(1);
    UpdateSourceIconStates();
}

// 0x00111888 VMediaBrwPage::Stop
void VMediaBrwPage::Stop() {
    EndBtBrowse();
    StopTimer(m_follow_timer);
    StopTrackError();
    StopTimer(m_loading_timer);
    StopTimer(m_play_wait_timer);
    StopTimer(m_play_mode_timer);
    StopTimer(m_no_play_file_timer);
    HideListLoading();
    HideItemLoading();
    VMediaProxy::Instance()->ResetBallacheIndex();
    VCursorLogic::Instance()->ClearCursor(true);
    hmi_wrapper_igdt_set_touch_permit(true);
    // DEVIATION: ours publishes the browse device to the VMF thread
    // (SetActiveMediaBrowseDevice); it is cleared with the page.
    SetActiveMediaBrowseDevice(0);
    VBasePage::Stop();
}

// 0x0010ce54 VMediaBrwPage::Resume
void VMediaBrwPage::Resume() {
    VBasePage::Resume();
    m_knob_select = false;
    m_list->UpdateList();
    m_list->CaptureCursor();
}

// 0x0010f890 VMediaBrwPage::TouchScreenHandler
void VMediaBrwPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    StopTimer(m_play_mode_timer);
    VBasePage::TouchScreenHandler(x, y, type);
}

// 0x0010ee24 VMediaBrwPage::RefreshList (name ours).
void VMediaBrwPage::RefreshList() {
    m_list->UpdateList();
    if (m_first_update == 0) {
        m_first_update = 1;
        m_list_ready = true;
    }
}

// 0x0010f594 VMediaBrwPage::ShowListLoading (name ours): the loading
// timeout runs; the play wait ends.
void VMediaBrwPage::ShowListLoading() {
    StartTimer(m_loading_timer, kLoadingMs);
    StopTimer(m_play_wait_timer);
}

// 0x0010f4a0 VMediaBrwPage::StopTrackError (name ours).
void VMediaBrwPage::StopTrackError() {
    StopTimer(m_track_error_timer);
    if (IsFileType(m_type) || m_type == kTypeBt) {
        RefreshList();
    }
}

// 0x00110310 VMediaBrwPage::SetLineVisible (name ours): the play row's
// separator.
void VMediaBrwPage::SetLineVisible(bool visible) {
    hmi_wrapper_igdt_set_y(kNodePlayRowLine, visible ? 0 : -10000);
}

// 0x0010d2a4 VMediaBrwPage::UpdateLevelIconStates (name ours): the folder
// icons of the path buttons by level and list type.
void VMediaBrwPage::UpdateLevelIconStates(const uint8_t* path) {
    if (!path) path = BrowsePath();
    const uint32_t list_type = static_cast<uint32_t>(RdI32(path + 0xc));
    const int by_type = list_type < 3 ? kListTypeState[list_type] : 8;
    switch (m_level) {
    case 2: {
        const int s = m_type == kTypeIpod ? 1 : by_type;
        const uint32_t tags[] = {0x3000bf9, 0x3000bfa, 0x3000bfb};
        SetStates(tags, 3, s);
        return;
    }
    case 3: {
        int folder;
        int root;
        if (m_type == kTypeIpod) {
            const int idx = (path[1] - 1) * 5 + path[0] - 1;
            if (path[1] == 0 || path[0] == 0 || idx < 0) {
                folder = 8;
                root = 8;
            } else {
                const int cat = kIpodCategory[idx];
                folder = (cat - 1u < 8u) ? kIpodCategoryState[cat - 1] : 8;
                root = 1;
            }
        } else {
            folder = 10;
            root = by_type;
        }
        const uint32_t root_tags[] = {0x3000c08, 0x3000c09, 0x3000c0a};
        const uint32_t folder_tags[] = {0x3000c05, 0x3000c06, 0x3000c07};
        SetStates(root_tags, 3, root);
        SetStates(folder_tags, 3, folder);
        return;
    }
    case 4:
    case 5:
        break;
    default:
        return;
    }
    int s1 = 10;
    int s2 = 10;
    int s3 = 10;
    if (m_type == kTypeIpod) {
        const int level = path[0];
        if (path[1] == 0 || level == 0 || level == 1) {
            s1 = 8;
            s2 = 8;
            s3 = 8;
        } else {
            const int idx = level + (path[1] - 1) * 5;
            const int prev = kIpodCategory[idx - 1] - 1;
            s2 = (prev >= 0 && prev < 8) ? kIpodCategoryState[prev] : 8;
            s1 = 1;
            switch (kIpodCategory[idx]) {
            case 1: s3 = 1; break;
            case 2: s3 = 6; break;
            case 3: s3 = 7; break;
            case 4: s3 = 3; break;
            case 5: s3 = 0; break;
            case 6: s3 = 2; break;
            case 7: s3 = 4; break;
            case 8: s3 = 5; break;
            default: s3 = 8; break;
            }
        }
    } else {
        s1 = by_type;
    }
    const uint32_t t1[] = {0x3000c1d, 0x3000c1e, 0x3000c1f};
    const uint32_t t2[] = {0x3000c14, 0x3000c15, 0x3000c16};
    const uint32_t t3[] = {0x3000c1a, 0x3000c1b, 0x3000c1c};
    SetStates(t1, 3, s1);
    SetStates(t2, 3, s2);
    SetStates(t3, 3, s3);
}

// 0x0010d790 VMediaBrwPage::UpdateSourceIconStates (name ours): the source
// icon of the path buttons.
void VMediaBrwPage::UpdateSourceIconStates() {
    int s;
    switch (m_type) {
    case kTypeUsb: s = 1; break;
    case kTypeSd: s = 0; break;
    case kTypeIpod: s = 2; break;
    case kTypeBt: s = 3; break;
    case kTypeAux: s = 4; break;
    default: return;
    }
    const uint32_t tags[] = {0x3000bf0, 0x3000bf1, 0x3000bf2, 0x3000bf6, 0x3000bf7, 0x3000bf8,
                             0x3000bff, 0x3000c00, 0x3000c01, 0x3000c0e, 0x3000c0f, 0x3000c10};
    SetStates(tags, 12, s);
}

// 0x0010dfac VMediaBrwPage::UpdateHeadData
void VMediaBrwPage::UpdateHeadData(const uint8_t* path, const char* text) {
    const char* name = text ? text : reinterpret_cast<const char*>(path + 0x15);
    BRW_LOG("UpdateHeadData", 0x1b5a, " ==== HMI ==== INFO: pstHeadInfo->current_list_level: %d ", path[0]);
    BRW_LOG("UpdateHeadData", 0x1b5b, " ==== HMI ==== INFO: pstHeadInfo->ipod_category_type: %d ", path[1]);
    BRW_LOG("UpdateHeadData", 0x1b5c, " ==== HMI ==== INFO: pstHeadInfo->cur_dir_name: %s ", name);
    BRW_LOG("UpdateHeadData", 0x1b5d, " ==== HMI ==== INFO: pstHeadInfo->text_format: %d ", RdI32(path + 0x10));
    BRW_LOG("UpdateHeadData", 0x1b5e, " ==== HMI ==== INFO: pstHeadInfo->text_length: %d ", path[0x14]);
    BRW_LOG("UpdateHeadData", 0x1b5f, " ==== HMI ==== INFO: pstHeadInfo->list_type: %d ", RdI32(path + 0xc));
    BRW_LOG("UpdateHeadData", 0x1b60, " ==== HMI ==== INFO: pstHeadInfo->total_entry_num: %d ", RdU16(path + 2));
    const bool ipod = m_type == kTypeIpod;
    char digits[4];
    switch (path[0]) {
    case 0:
        m_level = 1;
        if (*name == '\0') {
            switch (m_type) {
            case kTypeUsb: m_btn_path2->SetText(0, kStrUsb); break;
            case kTypeSd: m_btn_path2->SetText(0, kStrSdCard); break;
            case kTypeIpod: m_btn_path2->SetText(0, kStrIpod); break;
            case kTypeBt: m_btn_path2->SetText(0, kStrBtAudio); break;
            case kTypeAux: m_btn_path2->SetText(0, kStrAux); break;
            default: m_btn_path2->SetText(0, ""); break;
            }
        } else {
            m_btn_path2->SetText(0, name);
        }
        break;
    case 1:
        m_level = 2;
        m_btn_path3->SetText(0, name);
        break;
    case 2:
        m_level = 3;
        m_btn_path4->SetText(0, name);
        m_btn_folder1_l3->SetText(0, ipod ? "" : "1");
        break;
    case 3:
        m_level = 4;
        m_btn_path5->SetText(0, name);
        m_btn_folder1_l4->SetText(0, ipod ? "" : "1");
        m_btn_folder2_l4->SetText(0, ipod ? "" : "2");
        m_btn_folder1_l4->Moveable().SetPos(0x5d, 1);
        m_btn_folder2_l4->Moveable().SetPos(0xa8, 1);
        m_btn_path5->Moveable().SetPos(0xd6, 1);
        m_btn_path5->SetSize(0x1f9, 0x3d);
        m_btn_path5->SetTouchArea(0xf3, 1, 0x1dc, 0x3d);
        break;
    default:
        m_level = 5;
        m_btn_path5->SetText(0, name);
        snprintf(digits, sizeof(digits), "%d", path[0] - 2);
        m_btn_folder1_l4->SetText(0, ipod ? "" : digits);
        snprintf(digits, sizeof(digits), "%d", path[0] - 1);
        m_btn_folder2_l4->SetText(0, ipod ? "" : digits);
        m_btn_folder1_l4->Moveable().SetPos(0x7a, 1);
        m_btn_folder2_l4->Moveable().SetPos(0xc5, 1);
        m_btn_path5->Moveable().SetPos(0xf3, 1);
        m_btn_path5->SetSize(0x1dc, 0x3d);
        m_btn_path5->SetTouchArea(0x112, 1, 0x1dc, 0x3d);
        break;
    }
    UpdateLevelIconStates(path);
    hmi_wrapper_igdt_set_branch(kBranchLevel, static_cast<uint16_t>(m_level));
    ShowPlayModeBtnForPath(path[0] != 0 ? 1 : 0);
    UpdateSourceIconStates();
}

// 0x0010de10 VMediaBrwPage::ShowPlayModeBtnForPath (name ours): which
// play-mode buttons the folder offers.
void VMediaBrwPage::ShowPlayModeBtnForPath(int with_path) {
    if (with_path == 0) {
        ShowPlayModeBtn(0);
        return;
    }
    const uint8_t* path = BrowsePath();
    if (m_type == kTypeIpod) {
        if (path[0] == 0) {
            m_ipod_category = 0;
        } else {
            m_ipod_category = IpodCategory(path);
            if (m_ipod_category == 4 || m_ipod_category == 8) {
                ShowPlayModeBtn(2);
                return;
            }
        }
        ShowPlayModeBtn(0);
        return;
    }
    if (m_type == kTypeUsb || m_type == kTypeSd) {
        const int32_t list_type = RdI32(path + 0xc);
        ShowPlayModeBtn((list_type == 0xc || list_type == 2) ? 2 : 3);
        return;
    }
    if (m_type == kTypeAux) {
        ShowPlayModeBtn(1);
        return;
    }
    if (m_type == kTypeBt) {
        const BtState bt = VBTProxy::Instance()->GetState();
        const bool can_browse = bt.Connected(kBtProfileA2dp) && bt.browse_connection == 2;
        ShowPlayModeBtn(AudioMode() != kModeBt && !can_browse ? 1 : 0);
    }
}

// 0x0010c400 VMediaBrwPage::ShowPlayModeBtn
void VMediaBrwPage::ShowPlayModeBtn(int type) {
    VPlayListButtonCtrl* row0 = 0;
    if (!m_list) {
        LogNull("m_list", "ShowPlayModeBtn", 0xe6d);
    } else {
        ItemBase* item = m_list->GetStaticList()->GetItem(0);
        row0 = item ? dynamic_cast<VPlayListButtonCtrl*>(item) : 0;
    }
    const int narrow = m_scrollbar_shown ? 1 : 0;
    switch (type) {
    case 0:
        hmi_wrapper_igdt_set_branch(kBranchPlayRow, 1);
        if (row0) row0->SetHasPlayButton(false);
        break;
    case 1:
        hmi_wrapper_igdt_set_branch(kBranchPlayRow, 0);
        hmi_wrapper_igdt_set_branch(kBranchPlayButtons, 2);
        if (!m_btn1_play) {
            LogNull("m_pBtn1Play", "ShowPlayModeBtn", 0xe85);
            break;
        }
        m_btn1_play->SetStateIcon(narrow);
        m_btn1_play->SetSize(narrow ? kRowNarrowW : kRowW, kRowH);
        m_btn1_play->SetVisibility(true);
        if (row0) {
            row0->SetHasPlayButton(true);
            row0->SetPlayButton(m_btn1_play);
        }
        break;
    case 2:
        hmi_wrapper_igdt_set_branch(kBranchPlayRow, 0);
        hmi_wrapper_igdt_set_branch(kBranchPlayButtons, 1);
        if (m_btn2_play) {
            m_btn2_play->SetStateIcon(narrow);
            m_btn2_play->SetSize(narrow ? 0x156 : 0x17a, kRowH);
        }
        if (m_btn2_mix) {
            m_btn2_mix->SetStateIcon(narrow);
            m_btn2_mix->SetX(narrow ? 0x16c : 400);
            m_btn2_mix->SetSize(narrow ? 0x156 : 0x17a, kRowH);
        }
        if (!m_btn2_play) {
            LogNull("m_pBtn2Play", "ShowPlayModeBtn", 0xeb8);
            break;
        }
        if (row0) {
            row0->SetHasPlayButton(true);
            row0->SetPlayButton(m_btn2_play);
        }
        break;
    case 3:
        hmi_wrapper_igdt_set_branch(kBranchPlayRow, 0);
        hmi_wrapper_igdt_set_branch(kBranchPlayButtons, 0);
        if (m_btn3_play) {
            m_btn3_play->SetStateIcon(narrow);
            m_btn3_play->SetSize(narrow ? 0xe4 : 0xfc, kRowH);
        }
        if (m_btn3_mix) {
            m_btn3_mix->SetStateIcon(narrow);
            m_btn3_mix->SetX(narrow ? 0xfa : 0x112);
            m_btn3_mix->SetSize(narrow ? 0xe5 : 0xfc, kRowH);
        }
        if (m_btn3_repeat) {
            m_btn3_repeat->SetStateIcon(narrow);
            m_btn3_repeat->SetX(narrow ? 0x1df : 0x20e);
            m_btn3_repeat->SetSize(narrow ? 0xe4 : 0xfc, kRowH);
        }
        if (!m_btn3_play) {
            LogNull("m_pBtn3Play", "ShowPlayModeBtn", 0xeee);
            break;
        }
        if (row0) {
            row0->SetHasPlayButton(true);
            row0->SetPlayButton(m_btn3_play);
        }
        break;
    default:
        break;
    }
    m_play_btn_type = type;
    log_simple("INFO", " ==== HMI ==== INFO: ShowPlayModeBtn = m_PlayBtnType: %d", type);
    printlog(3, "INFO", kFile, "ShowPlayModeBtn", 0xf01, " ==== HMI ==== INFO: ShowPlayModeBtn = m_PlayBtnType: %d",
             type);
}

// 0x0010dadc VMediaBrwPage::SetPlayModeStates (name ours): the shuffle
// icon of the Mix buttons.
void VMediaBrwPage::SetPlayModeStates(bool on) {
    m_shuffle_on = on;
    const uint32_t tags[] = {0x3000aaa, 0x3000aab, 0x3000aac, 0x3000ac1, 0x3000ac2, 0x3000ac3,
                             0x3000aa7, 0x3000aa8, 0x3000aa9, 0x3000abe, 0x3000abf, 0x3000ac0};
    SetStates(tags, 12, on ? 1 : 0);
}

// 0x0010dcfc VMediaBrwPage::UpdatePlayModeStates (name ours): the Mix and
// Repeat icons from the header's play mode.
void VMediaBrwPage::UpdatePlayModeStates() {
    if (!IsFileType(m_type)) return;
    const int32_t mode = HeaderMode(BrowseHeader());
    SetPlayModeStates(mode == 3 || mode == 4 || mode == 10 || mode == 11);
    const int repeat = (mode == 6 || mode == 7 || mode == 8 || mode == 11) ? 1 : 0;
    const uint32_t tags[] = {0x3000ab1, 0x3000ab2, 0x3000ab3, 0x3000aae, 0x3000aaf, 0x3000ab0};
    SetStates(tags, 6, repeat);
}

// 0x0010cf04 VMediaBrwPage::IsCurrentSource (name ours): the page shows
// the source that plays.
bool VMediaBrwPage::IsCurrentSource() const {
    switch (AudioMode()) {
    case kModeUsb: return m_type == kTypeUsb;
    case kModeSd: return m_type == kTypeSd;
    case kModeIpod: return m_type == kTypeIpod;
    case kModeAux: return m_type == kTypeAux;
    case kModeBt: return m_type == kTypeBt;
    default: return false;
    }
}

// 0x001164b4 VMediaBrwPage::IsFollowSource (name ours): as IsCurrentSource
// inside a folder.
bool VMediaBrwPage::IsFollowSource() const {
    return m_level != 0 && IsCurrentSource();
}

// 0x0010ce94 VMediaBrwPage::IsSameDevicePath (name ours): the path info is
// for the page's device.
bool VMediaBrwPage::IsSameDevicePath() const {
    const int32_t dev = RdI32(BrowsePath() + 8);
    if (dev == 1) {
        if (m_type != kTypeUsb) return false;
    } else if (dev == 2) {
        if (m_type != kTypeSd) return false;
    } else if (dev == 3) {
        if (m_type != kTypeIpod) return false;
    } else {
        return false;
    }
    return m_level != 0;
}

// 0x00114e70 VMediaBrwPage::HasPlayRow (name ours): the list starts with
// the play-mode row.
bool VMediaBrwPage::HasPlayRow() {
    if (m_level == 0) return false;
    if (m_type == kTypeIpod) {
        const uint8_t* path = BrowsePath();
        if (path[0] == 0) {
            m_ipod_category = 0;
            return false;
        }
        m_ipod_category = IpodCategory(path);
        if (m_ipod_category != 4 && m_ipod_category != 8) return false;
    } else if (m_type != kTypeUsb && m_type != kTypeSd) {
        return false;
    }
    return m_entry_count != 0;
}

// The narrow / wide play buttons by the scrollbar (name ours): the
// shared tail of 0x00115830 and 0x00115274.
void VMediaBrwPage::RefreshPlayModeButtons() {
    Scrollbar* scrollbar = m_list->GetScrollBar();
    const bool shown = scrollbar && scrollbar->IsVisible();
    m_btn1_play->SetSize(shown ? kRowNarrowW : kRowW, kRowH);
    m_btn2_play->SetSize(shown ? 0x156 : 0x17a, kRowH);
    m_btn3_play->SetSize(shown ? 0xe4 : 0xfc, kRowH);
}

// 0x00115830 VMediaBrwPage::UpdateCacheData
void VMediaBrwPage::UpdateCacheData() {
    uint8_t header[0x28];
    memcpy(header, BrowseHeader(), sizeof(header));
    const uint16_t first = HeaderFirst(header);
    const uint16_t count = HeaderCount(header);
    log_simple("INFO", " ==== HMI ==== INFO: pstListInfo->first_num_package: %d, pstListInfo->item_list_num: %d",
               first, count);
    printlog(3, "INFO", kFile, "UpdateCacheData", 0x23b1,
             " ==== HMI ==== INFO: pstListInfo->first_num_package: %d, pstListInfo->item_list_num: %d", first, count);
    VMediaBrowseCache* cache = VMediaBrowseCache::Instance();
    cache->Store(static_cast<uint16_t>(first - 1), count, 1, VMediaProxy::Instance()->GetState().browse_entries);
    m_entry_count = HeaderTotal(header);
    if (IsFileType(m_type)) m_list->SetItemNum(cache->GetCachedCount(), HasPlayRow() ? 1 : 0);
    const uint16_t current = HeaderCurrent(header);
    if (static_cast<uint16_t>(current - 1u) < 0xfffe) {
        const int32_t mode = HeaderMode(header);
        const bool skip = (mode == 3 || mode == 10 || mode == 11) && header[0x13] == 0 && m_type == kTypeIpod;
        if (!skip) {
            m_highlight = current;
            if (!m_followed) {
                m_followed = true;
                DispFollowModeContent();
            }
        }
    } else if (m_knob_select && !m_followed) {
        if (HasPlayRow()) RefreshPlayModeButtons();
        if (first == 1) {
            if (HasPlayRow()) ShowPlayModeBtnForPath(1);
            if (m_entry_count != 0) m_list->GetStaticList()->SetItemSelected(0);
        }
        m_list->SetCursorIndex(0);
        m_knob_select = false;
    }
    if (!IsFileType(m_type)) return;
    const bool play_row = HasPlayRow();
    m_list->SetFixedLineCount(static_cast<uint16_t>(m_entry_count + (play_row ? 1 : 0)), true);
}

// 0x00115274 VMediaBrwPage::DispFollowModeContent
void VMediaBrwPage::DispFollowModeContent() {
    BRW_LOG("DispFollowModeContent", 0x2127,
            " ==== HMI ==== INFO: ====DispFollowModeContent===: m_list_followmode_flag:: %d", m_follow ? 1 : 0);
    int cursor = 0;
    if (IsFileType(m_type)) {
        const bool play_row = HasPlayRow();
        const uint32_t highlight = m_highlight;
        const uint32_t total = play_row ? ((m_entry_count + 1) & 0xffff) : m_entry_count;
        const uint32_t current = play_row ? ((highlight + 1) & 0xffff) : highlight;
        cursor = static_cast<int>(current);
        if (highlight - 1u <= 0xfffdu) {
            int first = 0;
            Scrollbar* scrollbar = m_list->GetScrollBar();
            if (total < 7) {
                first = 0;
            } else if (current < 3) {
                first = 0;
                if (scrollbar) scrollbar->SetStartIndex(0);
            } else {
                if (static_cast<int>(total - 3) <= static_cast<int>(current)) first = static_cast<int>(total) - 6;
                if (static_cast<int>(current) < static_cast<int>(total - 3)) first = static_cast<int>(current) - 2;
                if (scrollbar) scrollbar->SetStartIndex(scrollbar->GetStep() * (first - 1));
            }
            BRW_LOG("DispFollowModeContent", 0x2163, " ==== HMI ==== INFO: uiCurPlayIdx: %d", current);
            BRW_LOG("DispFollowModeContent", 0x2164, " ==== HMI ==== INFO: uiListTotalNum: %d", total);
            BRW_LOG("DispFollowModeContent", 0x2165, " ==== HMI ==== INFO: iShowFirstItemIdx: %d", first);
            m_list->SetScrollBarRefresh(true);
            m_list->GetSliderEngine()->SetItemCount(static_cast<int32_t>(total));
            m_list->GetSliderEngine()->SetStartIndex(first);
            m_list->SetActivedItem(static_cast<int32_t>(current) - 1);
        }
    } else if (m_type == kTypeBt) {
        const uint32_t last_start = m_entry_count > 6 ? m_entry_count - 6 : 0;
        m_list->ScrollToItem(static_cast<int32_t>(std::min(m_bt_browse.follow_start, last_start)));
    }
    if (m_knob_select && m_type != kTypeBt) {
        if (HasPlayRow()) RefreshPlayModeButtons();
        StaticList* pool = m_list->GetStaticList();
        pool->SetItemSelected(pool->GetCursorStartIndex());
        if (IsFileType(m_type)) m_list->SetCursorIndex(cursor - 1);
        m_knob_select = false;
    }
}

// 0x00115794 VMediaBrwPage::ScrollToHighlight (name ours).
void VMediaBrwPage::ScrollToHighlight() {
    if (!m_follow) {
        m_list->SetActivedItem(-1);
        return;
    }
    VCursorLogic::Instance()->ClearCursor(true);
    StaticList::ResetCursorCounter();
    DispFollowModeContent();
}

// 0x00115e14 VMediaBrwPage::ScrollToPathItem (name ours): back to the
// first cached entry.
void VMediaBrwPage::ScrollToPathItem() {
    int start = 0;
    if (m_caching) start = HasPlayRow() ? m_first_offset + 1 : m_first_offset;
    m_list->GetSliderEngine()->SetStartIndex(start);
}

// 0x00115b9c VMediaBrwPage::SetHighLightItem
void VMediaBrwPage::SetHighLightItem() {
    if (!m_follow || m_highlight == 0xffff) return;
    int idx = m_highlight;
    if (!HasPlayRow()) idx = static_cast<uint16_t>(idx - 1);
    VMediaBrwListBtnCtrl* prev = AsRow(m_list->GetDataItem(idx - 1));
    VMediaBrwListBtnCtrl* row = AsRow(m_list->GetDataItem(idx));
    if (!row) {
        LogNull("pCurListBtn", "SetHighLightItem", 0x2285);
    } else {
        row->SetSubType(1);
        row->SetRowType(0);
        const bool playing = VMediaProxy::Instance()->GetHmiPlayMode() == 1 && IsCurrentSource();
        row->SetSecondIconIndex(playing ? 0 : 1);
        row->UpdateListBtnDisplay();
    }
    if (!prev) {
        LogNull("pPreListBtn", "SetHighLightItem", 0x2291);
        return;
    }
    const MediaBrowseCacheEntry* entry = 0;
    const int rc = VMediaBrowseCache::Instance()->GetEntry(static_cast<uint16_t>(m_highlight - 2), 1, &entry);
    if (rc != 0 || !entry || entry->type - 1u > 1u) {
        prev->SetRowType(3);
        prev->UpdateListBtnDisplay();
    }
}

// 0x00111954 VMediaBrwPage::ShowBlankList
void VMediaBrwPage::ShowBlankList() {
    m_text_center->SetVisibility(false);
    m_btn1_play->SetVisibility(false);
    DeselectPlayButtons();
    SetLineVisible(false);
    if (!m_cursor) {
        LogNull("m_pCursor", "ShowBlankList", 0x2516);
    } else {
        m_cursor->SetVisibility(false);
    }
    HideItemLoading();
    hmi_wrapper_igdt_set_branch(kBranchListState, 3);
    if (!m_list) {
        LogNull("m_list", "ShowBlankList", 0x2521);
        return;
    }
    StaticList* pool = m_list->GetStaticList();
    for (int i = 0; i < pool->GetItemOriginalNum(); ++i) {
        VMediaBrwListBtnCtrl* row = AsRow(pool->GetItem(i));
        if (!row) {
            LogNull("pListBtn", "ShowBlankList", 0x2529);
            continue;
        }
        row->SetVisibility(false);
        row->SetText(0, " ");
        row->SetRowType(3);
        row->UpdateListBtnDisplay();
        row->ChangBg(2);
    }
}

// The three play buttons lose the knob selection (inline in stock).
void VMediaBrwPage::DeselectPlayButtons() {
    if (m_btn1_play) m_btn1_play->SetSelected(false);
    if (m_btn2_play) m_btn2_play->SetSelected(false);
    if (m_btn3_play) m_btn3_play->SetSelected(false);
}

// 0x00110334 VMediaBrwPage::DispNoPlayableFile
void VMediaBrwPage::DispNoPlayableFile() {
    if (!m_text_center) {
        LogNull("m_pTextCenterItem", "DispNoPlayableFile", 0x2320);
    } else if (!m_text_center_b) {
        LogNull("m_pTextCenterItem_B", "DispNoPlayableFile", 0x2322);
    } else {
        m_text_center->SetText(kStrNoPlayable);
        if (VDisplayProxy::Instance()->GetRegion() == 1) {
            m_text_center_b->SetText(kStrNoPlayableHint);
        } else {
            m_text_center_b->SetText("", 0);
        }
    }
    if (m_text_center) {
        m_text_center->SetVisibility(true);
        hmi_wrapper_igdt_set_xy(kNodeTextCenter, static_cast<int16_t>(m_text_center->GetAbsX() + 0x176),
                                static_cast<int16_t>(m_text_center->GetAbsY()));
    }
    if (m_text_center_b) {
        m_text_center_b->SetVisibility(true);
        hmi_wrapper_igdt_set_xy(kNodeTextCenterB, static_cast<int16_t>(m_text_center_b->GetAbsX() + 0x176),
                                static_cast<int16_t>(m_text_center_b->GetAbsY()));
    }
    m_btn1_play->SetVisibility(false);
    SetLineVisible(false);
    m_entry_count = 0;
    hmi_wrapper_igdt_set_branch(kBranchListState, 1);
}

// 0x001110cc VMediaBrwPage::ShowAuxContent (name ours): the AUX page has
// no list, only the centre texts and the play button.
void VMediaBrwPage::ShowAuxContent() {
    hmi_wrapper_igdt_set_branch(kBranchListState, 1);
    if (m_text_center && m_text_center_b) {
        m_text_center->SetText(kStrAuxActive);
        if (VDisplayProxy::Instance()->GetRegion() == 1) {
            m_text_center_b->SetText(kStrAuxHint);
        } else {
            m_text_center_b->SetText("", 0);
        }
        m_text_center->SetVisibility(true);
        hmi_wrapper_igdt_set_xy(kNodeTextCenter, static_cast<int16_t>(m_text_center->GetAbsX() + 0x176),
                                static_cast<int16_t>(m_text_center->GetAbsY()));
        m_text_center_b->SetVisibility(true);
        hmi_wrapper_igdt_set_xy(kNodeTextCenterB, static_cast<int16_t>(m_text_center_b->GetAbsX() + 0x176),
                                static_cast<int16_t>(m_text_center_b->GetAbsY()));
    }
    if (AudioMode() == kModeAux) {
        ShowPlayModeBtnForPath(0);
        SetLineVisible(false);
        VCursorLogic::Instance()->ClearCursor(true);
    } else {
        ShowPlayModeBtnForPath(1);
        if (m_list->GetCursorIndex() != -1) {
            m_btn1_play->SetSelected(true);
            m_list->GetStaticList()->SetSelectedIndex(-1);
        }
        SetLineVisible(true);
    }
    m_btn_path2->SetText(0, kStrAux);
    m_level = 1;
    hmi_wrapper_igdt_set_branch(kBranchLevel, 1);
    UpdateSourceIconStates();
    m_entry_count = 0;
}

// 0x00110794 VMediaBrwPage::SetSrcListData
void VMediaBrwPage::SetSrcListData(int32_t index, Item* item) {
    BRW_LOG("SetSrcListData", 0x14fb, " ==== HMI ==== INFO: =====SetSrcListData====");
    m_entry_count = SourceRowCount();
    ShowPlayModeBtnForPath(0);
    m_list->SetItemNum(m_entry_count, 0);
    m_btn_path1->SetText(0, kStrSource);
    SetLineVisible(true);
    VMediaBrwListBtnCtrl* row = AsRow(item);
    if (!row) {
        LogNull("pListBtn", "SetSrcListData", 0x151c);
        return;
    }
    BRW_LOG("SetSrcListData", 0x151f, " ==== HMI ==== INFO: =====SetSrcListData====:index: %d", index);
    const int mode = AudioMode();
    const bool playing = VMediaProxy::Instance()->GetHmiPlayMode() == 1;
    const MediaDeviceName* names = VMediaProxy::Instance()->GetState().device_names;
    switch (index) {
    case 0:
        if (names[2].length) row->SetText(0, names[2].bytes);
        else row->SetText(0, kStrSdCard);
        if (mode == kModeSd) {
            m_list->SetActivedItem(0);
            row->SetRowType(1);
            row->SetSecondIconIndex(playing ? 0 : 1);
            row->SetState(4);
        } else {
            row->SetRowType(0);
            row->SetSubType(0);
            row->SetState(IsMounted(3) ? 0 : 2);
        }
        row->SetFirstIconIndex(3);
        break;
    case 1:
        if (IsMounted(1)) {
            if (names[1].length) row->SetText(0, names[1].bytes);
            else row->SetText(0, kStrIpod);
            if (mode == kModeIpod) {
                m_list->SetActivedItem(1);
                row->SetRowType(1);
                row->SetSecondIconIndex(playing ? 0 : 1);
                row->SetState(4);
            } else {
                row->SetRowType(0);
                row->SetSubType(0);
                row->SetState(0);
            }
            row->SetFirstIconIndex(2);
            break;
        }
        if (IsMounted(2) && names[1].length) row->SetText(0, names[1].bytes);
        else row->SetText(0, kStrUsb);
        if (mode == kModeUsb) {
            m_list->SetActivedItem(1);
            row->SetRowType(1);
            row->SetSecondIconIndex(playing ? 0 : 1);
            row->SetState(4);
        } else {
            row->SetRowType(0);
            row->SetSubType(0);
            row->SetState(IsMounted(2) ? 0 : 2);
        }
        row->SetFirstIconIndex(4);
        break;
    case 2:
        if (IsBtAudioOffered()) {
            const BtState bt = VBTProxy::Instance()->GetState();
            const BtDevice* device = bt.Connected(kBtProfileA2dp);
            if (device && !device->name.empty()) row->SetText(0, device->name.c_str());
            else row->SetText(0, kStrBtAudio);
            if (mode == kModeBt) {
                m_list->SetActivedItem(2);
                row->SetRowType(1);
                row->SetSecondIconIndex(playing ? 0 : 1);
                row->SetState(4);
            } else {
                row->SetRowType(0);
                row->SetSubType(0);
                row->SetState(0);
            }
            row->SetFirstIconIndex(1);
            break;
        }
        // Fall through to the AUX row.
    case 3:
        if (index == 3 && !IsBtAudioOffered()) break;
        if ((IsRegion2() && VPowerProxy::Instance()->GetPlatformType() == 2) ||
            VAppConnectProxy::Instance()->GetSubMode() == 1) {
            row->SetVisibility(false);
            break;
        }
        row->SetText(0, kStrAux);
        if (mode == kModeAux) {
            m_list->SetActivedItem(index);
            row->SetRowType(1);
            // STOCK-QUIRK: row 2 takes the HMI play mode, row 3 the AUX
            // play state (VAudioProxy +0x33, 0x0004729c; ours: playing).
            row->SetSecondIconIndex(playing ? 0 : 1);
            row->SetState(4);
        } else {
            row->SetRowType(0);
            row->SetSubType(0);
            row->SetState(IsMounted(4) ? 0 : 2);
        }
        row->SetFirstIconIndex(5);
        break;
    default:
        break;
    }
    row->UpdateListBtnDisplay();
    const int16_t offset = row->GetWidthOffset();
    row->SetTextWidthOffset(m_scrollbar_shown ? static_cast<int16_t>(offset - 0x5d) : offset);
}

// 0x00116568 VMediaBrwPage::UpdateListData
void VMediaBrwPage::UpdateListData(int32_t index, Item* item) {
    VMediaBrowseCache* cache = VMediaBrowseCache::Instance();
    if (IsRegion2() && m_entry_count != cache->GetCachedCount()) return;
    if (!IsFileType(m_type)) return;
    if (m_entry_count == 0) {
        DispNoPlayableFile();
    } else {
        SetLineVisible(true);
        if (index < 0) {
            ShowPlayModeBtnForPath(1);
        } else {
            BindEntry(index, item);
        }
    }
    UpdatePlayModeStates();
    if (m_entry_count != 0) hmi_wrapper_igdt_set_branch(kBranchListState, 0);
}

// The entry part of 0x00116568 (name ours).
void VMediaBrwPage::BindEntry(int32_t index, Item* item) {
    ItemBase* row0 = m_list->GetStaticList()->GetItem(0);
    if (row0 && row0 == item) ShowPlayModeBtnForPath(0);
    const MediaBrowseCacheEntry* entry = 0;
    if (VMediaBrowseCache::Instance()->GetEntry(static_cast<uint16_t>(index), 1, &entry) != 0 || !entry) {
        VMediaBrwListBtnCtrl* row = AsRow(item);
        if (!row) {
            LogNull("pListBtn", "UpdateListData", 0x1df2);
            return;
        }
        row->SetVisibility(false);
        return;
    }
    VMediaBrwListBtnCtrl* row = AsRow(item);
    if (!row) {
        LogNull("pListBtn", "UpdateListData", 0x1c63);
        return;
    }
    row->SetState(0);
    if (!m_binding) row->SetText(0, reinterpret_cast<const char*>(entry->name));
    row->SetVisibility(true);
    const int flags = entry->value8 & 0x7f;
    const bool error_shown = m_track_error_timer->isActive() &&
                             (m_clicked_index == static_cast<uint32_t>(index) ||
                              static_cast<uint32_t>(index + 1) == RdBe16(m_play_event + 9));
    if (m_highlight == static_cast<uint32_t>(index + 1)) {
        if (flags == 0) {
            const int icon = EntryIcon(entry->type, m_level);
            if (!IsFollowSource()) {
                if (icon < 0) {
                    row->SetRowType(0);
                    row->SetSubType(2);
                } else {
                    row->SetRowType(2);
                    row->SetFirstIconIndex(icon);
                }
            } else if (icon < 0) {
                row->SetRowType(0);
                row->SetSubType(1);
            } else {
                row->SetRowType(1);
                row->SetFirstIconIndex(icon);
            }
        } else {
            row->SetRowType(1);
            if (flags == 1 || flags == 2 || flags == 3 || flags == 5) {
                row->SetFirstIconIndex(0);
                if (error_shown) row->SetText(0, flags == 5 ? kStrDrmError : kStrTrackError);
            }
        }
        row->SetState(4);
        m_list->SetActivedItem(HasPlayRow() ? index + 1 : index);
        const bool playing = VMediaProxy::Instance()->GetHmiPlayMode() == 1 && IsCurrentSource();
        row->SetSecondIconIndex(playing ? 0 : 1);
    } else {
        if (flags == 0) {
            const int icon = EntryIcon(entry->type, m_level);
            if (icon < 0) {
                row->SetRowType(3);
            } else {
                row->SetRowType(0);
                row->SetSubType(0);
                row->SetFirstIconIndex(icon);
            }
        } else {
            row->SetRowType(0);
            row->SetSubType(0);
            if (flags == 1 || flags == 2 || flags == 3 || flags == 5) {
                row->SetFirstIconIndex(0);
                if (error_shown) row->SetText(0, flags == 5 ? kStrDrmError : kStrTrackError);
            }
        }
        row->SetState(0);
    }
    row->UpdateListBtnDisplay();
    const int16_t offset = row->GetWidthOffset();
    row->SetTextWidthOffset(m_scrollbar_shown ? static_cast<int16_t>(offset - 0x5d) : offset);
}

// 0x00117528 VMediaBrwPage::BindDataToItem
void VMediaBrwPage::BindDataToItem(int32_t index, Item* item) {
    if (m_entry_count == 0xffff) {
        ShowBlankList();
        return;
    }
    if (m_level == 0) {
        SetSrcListData(index, item);
        return;
    }
    VMediaBrwListBtnCtrl* row = AsRow(item);
    if (!row) {
        LogNull("pListBtn", "BindDataToItem", 0x1e36);
    } else {
        row->SetState(0);
    }
    if (IsFileType(m_type)) {
        if (!m_loading_timer->isActive()) UpdateListData(index, item);
    } else if (m_type == kTypeBt) {
        UpdateBTAudioListData(index, item);
    }
}

// 0x00117148 VMediaBrwPage::UpdateBTAudioListData
void VMediaBrwPage::UpdateBTAudioListData(int32_t index, Item* item) {
    VMediaBrwListBtnCtrl* row = AsRow(item);
    if (!row || index < 0 || index >= m_entry_count) return;
    const BtBrowseEntry* entry = m_bt_browse.Entry(static_cast<uint32_t>(index));
    if (!entry) {
        row->SetVisibility(false);
        if (!m_bt_browse_open || m_awaiting_path || m_bt_awaiting_entries || m_bt_window_request >= 0) return;
        const uint32_t count = std::min<int32_t>(6, m_entry_count - index);
        if (VBTProxy::Instance()->SendCommand(BtBrowseWindowCommand(index, count))) {
            m_bt_window_request = index;
            StartTimer(m_loading_timer, kLoadingMs);
        }
        return;
    }

    const bool highlight = (entry->folder && entry->on_current_path) ||
                           m_bt_browse.IsPlayingTrack(static_cast<uint32_t>(index), m_bt_title);
    if (highlight) {
        const bool current = IsCurrentSource();
        row->SetRowType(entry->folder ? (current ? 1 : 2) : 0);
        row->SetSubType(current ? 1 : 2);
        row->SetState(4);
        m_list->SetActivedItem(index);
        row->SetSecondIconIndex(current && m_bt_playing ? 0 : 1);
    } else {
        row->SetRowType(entry->folder ? 0 : 3);
        row->SetSubType(0);
        row->SetState(0);
    }
    if (entry->folder) row->SetFirstIconIndex(0xe);
    row->SetText(0, entry->name.c_str());
    row->SetVisibility(true);
    row->UpdateListBtnDisplay();
    const int16_t offset = row->GetWidthOffset();
    row->SetTextWidthOffset(m_scrollbar_shown ? static_cast<int16_t>(offset - 0x5d) : offset);
}

// 0x0010c200 VMediaBrwPage::GetItemCount
int32_t VMediaBrwPage::GetItemCount() {
    if (m_level == 0) return m_entry_count;
    if (IsFileType(m_type)) return VMediaBrowseCache::Instance()->GetCachedCount();
    return m_entry_count;
}

// VMediaBrowseCacheClient: VMediaProxy::OnBrowseUpdate (stock 0x000d6b94
// from the cache).
void VMediaBrwPage::RequestBrowseUpdate(uint8_t device, uint16_t start, uint8_t count) {
    VMediaProxy::Instance()->OnBrowseUpdate(device, start, count);
}

// VMediaBrowseCacheClient: SetFirstIndexOffsetCb then SetCachingStatusCb.
void VMediaBrwPage::CacheWindowChanged(uint16_t first_index, bool caching) {
    SetFirstIndexOffsetCb(first_index);
    SetCachingStatusCb(caching);
}

// 0x00113b74 VMediaBrwPage::SetFirstIndexOffsetCb
void VMediaBrwPage::SetFirstIndexOffsetCb(int first) {
    m_first_offset = first;
    if (!m_list) {
        LogNull("m_list", "SetFirstIndexOffsetCb", 0x2700);
        return;
    }
    Scrollbar* scrollbar = m_list->GetScrollBar();
    const int step = scrollbar ? scrollbar->GetStep() : 0;
    m_list->SetUnknown98(step * first);
    if (scrollbar) scrollbar->SetMinStart(step * first);
}

// 0x00113c60 VMediaBrwPage::SetCachingStatusCb
void VMediaBrwPage::SetCachingStatusCb(bool caching) {
    m_caching = caching;
    if (!m_list) {
        LogNull("m_list", "SetCachingStatusCb", 0x2711);
        return;
    }
    m_list->SetCaching(caching);
    Scrollbar* scrollbar = m_list->GetScrollBar();
    if (scrollbar) scrollbar->SetFreeStart(caching);
}

// 0x00117e74 VMediaBrwPage::OnReceiveMsg
void VMediaBrwPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    VBasePage::OnReceiveMsg(msg);
    if (msg.type == kDisplayMsgBt) {
        ReceiveBtBrowse(msg);
        return;
    }
    if (msg.type != kDisplayMsgMedia) {
        // TODO(phase3i): the VIP HMI-in (type 3, 0x74:0x01:0x82) branch checking VAppConnectProxy.
        return;
    }
    if (msg.grp != 0x2a) return;
    const uint8_t* d = msg.data;
    const bool browsable = IsFileType(m_type);
    switch (d[0]) {
    case 0x0b:
        if (browsable) HideItemLoading();
        return;
    case 0x0e:
        BRW_LOG("ReceiveMsg", 0x10d9, " ==== HMI ==== INFO: =====MSG_MEDIA_APP_AUTOMODE_RET=====");
        if (!browsable) return;
        UpdatePlayModeStates();
        break;
    case 0x0f: {
        if (!browsable) return;
        const uint8_t* h = BrowseHeader();
        const int32_t mode = HeaderMode(h);
        if (!((mode == 3 || mode == 10 || mode == 11) && h[0x13] == 0 && m_type == kTypeIpod)) return;
        FindIpodPlayingEntry();
        m_binding = true;
        break;
    }
    case 0x11: {
        BRW_LOG("ReceiveMsg", 0x1089, " ==== HMI ==== INFO: =====MSG_MEDIA_APP_BROWSE_PATH_INFO_RET=====");
        if (!browsable || !(IsSameDevicePath() || m_follow)) return;
        const uint8_t* path = BrowsePath();
        UpdateHeadData(path);
        m_list->ScrollToItem(0);
        m_awaiting_path = false;
        VMediaBrowseCache* cache = VMediaBrowseCache::Instance();
        cache->Clear();
        cache->Init(static_cast<uint8_t>(m_device), RdU16(path + 2), 0);
        cache->SetPathKey(RdI32(path + 8), RdI32(path + 0xc),
                          static_cast<int32_t>((static_cast<uint32_t>(RdU16(path + 4)) << 16) | RdU16(path)));
        m_highlight = 0xffff;
        return;
    }
    case 0x12: {
        BRW_LOG("ReceiveMsg", 0x10a3, " ==== HMI ==== INFO: =====MSG_MEDIA_APP_BROWSE_ENTRY_INFO_RET=====");
        m_folder_btn_lock = false;
        m_root_btn_lock = false;
        if (!browsable || m_level == 0 || m_awaiting_path) return;
        FindIpodPlayingEntry();
        UpdateCacheData();
        if (!IsRegion2() || m_entry_count == VMediaBrowseCache::Instance()->GetCachedCount()) {
            StopTimer(m_loading_timer);
            HideListLoading();
        }
        if (m_entry_count == 0) DispNoPlayableFile();
        break;
    }
    case 0x17: {
        const bool refresh = m_level == 0;
        DeviceRemoved(d[1]);
        if (!refresh) return;
        break;
    }
    case 0x19:
        BRW_LOG("ReceiveMsg", 0x10ee, " ==== HMI ==== INFO: =====MSG_MEDIA_APP_PLAY_EVENT_RET=====");
        // DEVIATION: stock reads the play event from VMediaProxy +0xe1c
        // (0x000d5a54); ours keeps the payload here.
        memcpy(m_play_event, d + 1, sizeof(m_play_event));
        if (!browsable) return;
        if (d[2] == 3 && m_type != kTypeIpod) break;
        HandlePlayEvent(d);
        break;
    case 0x1b:
        if (m_level != 0) return;
        break;
    case 0x1c:
        if (m_type == kTypeUsb || m_type == kTypeSd) {
            // TODO(phase3i): VMediaProxy +0x208b (0x000d5a44) has no reader
            // in ours.
            SetPlayModeStates(false);
            const uint32_t tags[] = {0x3000ab1, 0x3000ab2, 0x3000ab3, 0x3000aae, 0x3000aaf, 0x3000ab0};
            SetStates(tags, 6, 0);
        }
        return;
    case 0x2e:
        // TODO(phase3i): the iPod CarPlay state (VMediaProxy +0x2090) ends
        // follow mode; not cached in ours.
        return;
    default:
        return;
    }
    RefreshList();
}

// 0x00117e74 VMediaBrwPage::ReceiveBtBrowse (BT branch of ReceiveMsg)
void VMediaBrwPage::ReceiveBtBrowse(const DISPLAY_MSG& msg) {
    if ((msg.grp != 0x1f && msg.grp != 0x20) || msg.len < 2) return;
    if (m_level == 0) {
        if (msg.sub == 0x07 || msg.sub == 0x08 || msg.sub == 0x15) RefreshList();
        return;
    }
    if (m_type != kTypeBt) return;
    const uint16_t len = static_cast<uint16_t>(msg.len - 2);
    VBTProxy* bt = VBTProxy::Instance();
    switch (msg.sub) {
    case 0x08:
    case 0x15:
        if (!bt->GetA2dpConnectState()) VDisplayProxy::Instance()->RemovePage(kScreen);
        return;
    case 0x5a:
        if (len == 4) ShowBtStatus();
        return;
    case 0x5c:
        if (len == 1) {
            if (msg.data[0] == 2) {
                if (!m_bt_browse_open) StartBtBrowse(true);
            } else {
                EndBtBrowse();
                ShowBtStatus();
            }
        }
        return;
    case 0x0b:
        m_bt_title = bt->GetState().title;
        if (m_entry_count != 0) {
            m_list->SetActivedItem(-1);
            RefreshList();
        } else if (!m_awaiting_path && !m_bt_browse_open) {
            ShowBtStatus();
        }
        return;
    case 0x0d:
    case 0x74: {
        const BtState state = bt->GetState();
        m_bt_playing = state.IsPlaying();
        if (m_entry_count != 0) RefreshList();
        return;
    }
    default:
        break;
    }
    if (!m_bt_browse_open) return;
    if (msg.sub == 0x0f && !m_bt_awaiting_entries) return;
    // Both sides use a single outstanding list-data request (0x002c664c).
    if (msg.sub == 0x82 && (m_bt_window_request < 0 || len != 0x8ac ||
                            RdI32(msg.data + 0x8a4) != m_bt_window_request ||
                            RdI32(msg.data + 0x8a8) != std::min<int32_t>(6, m_entry_count - m_bt_window_request))) return;
    if (!m_bt_browse.Apply(msg.grp, msg.sub, msg.data, len)) return;
    switch (msg.sub) {
    case 0x52:
        m_bt_title = bt->GetState().title;
        m_list->SetActivedItem(-1);
        RefreshList();
        break;
    case 0x5b:
        UpdateBTAudioHeadData();
        break;
    case 0x2e:
        m_awaiting_path = false;
        m_bt_window_request = -1;
        m_entry_count = m_bt_browse.total;
        m_bt_awaiting_entries = m_entry_count != 0;
        m_list->SetFixedLineCount(m_entry_count, true);
        m_list->SetItemNum(m_entry_count, 0);
        m_list->ScrollToItem(0);
        m_list->SetActivedItem(-1);
        UpdateBTAudioHeadData();
        if (m_entry_count == 0) {
            StopTimer(m_loading_timer);
            HideListLoading();
            DispNoPlayableFile();
        }
        RefreshList();
        break;
    case 0x0f:
        m_bt_awaiting_entries = false;
        // Fall through and refresh rows after receiving the initial list.
    case 0x82:
        if (m_awaiting_path || m_entry_count == 0) return;
        if (m_bt_window_request < 0 || m_bt_browse.Entry(static_cast<uint32_t>(m_bt_window_request))) {
            m_bt_window_request = -1;
            StopTimer(m_loading_timer);
        }
        HideListLoading();
        m_text_center->SetVisibility(false);
        m_text_center_b->SetVisibility(false);
        SetLineVisible(true);
        hmi_wrapper_igdt_set_branch(kBranchListState, 0);
        RefreshList();
        break;
    case 0x6f:
        ResetFollowMode();
        ScrollToHighlight();
        break;
    case 0x70:
        if (m_bt_browse.follow && !m_follow_timer->isActive()) m_follow = IsCurrentSource();
        if (!m_bt_browse.follow) m_follow = false;
        break;
    case 0x85:
        if (m_follow && m_bt_browse.playing_index < m_entry_count) {
            const uint32_t last_start = m_entry_count > 6 ? m_entry_count - 6 : 0;
            const uint32_t previous = m_bt_browse.playing_index > 0 ? m_bt_browse.playing_index - 1 : 0;
            m_list->ScrollToItem(static_cast<int32_t>(std::min(previous, last_start)));
        }
        RefreshList();
        break;
    default:
        break;
    }
}

// 0x0011159c VMediaBrwPage::DeviceRemoved (name ours): the browsed medium
// went away.
void VMediaBrwPage::DeviceRemoved(uint8_t device) {
    const int mode = AudioMode();
    const bool usb = (mode == kModeUsb || m_type == kTypeUsb) && device == 1;
    const bool ipod = (mode == kModeIpod || m_type == kTypeIpod) && device == 3;
    const bool sd = (mode == kModeSd || m_type == kTypeSd) && device == 2;
    if (!usb && !ipod && !sd) return;
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0010d6e4 VMediaBrwPage::FindIpodPlayingEntry (name ours): in an iPod
// track list the playing track is looked up by its title.
bool VMediaBrwPage::FindIpodPlayingEntry() {
    const uint8_t* h = BrowseHeader();
    const int32_t mode = HeaderMode(h);
    if (!(mode == 3 || mode == 10 || mode == 11) || h[0x13] != 0 || m_type != kTypeIpod) return false;
    // DEVIATION: stock compares the first tag of the raw tag block
    // (0x000d746c, +0xc / +0x1c); ours the decoded title.
    const MediaTagInfo& tags = VMediaProxy::Instance()->GetState().tags;
    VMediaBrowseCache* cache = VMediaBrowseCache::Instance();
    cache->Store(static_cast<uint16_t>(HeaderFirst(h) - 1), HeaderCount(h), 1,
                 VMediaProxy::Instance()->GetState().browse_entries);
    uint16_t found = 0;
    for (uint16_t i = 0; i < HeaderTotal(h); ++i) {
        const MediaBrowseCacheEntry* e = 0;
        if (cache->GetEntry(i, 1, &e) != 0 || !e) break;
        if (e->name_len == tags.title_len && memcmp(tags.title, e->name, tags.title_len) == 0) {
            found = static_cast<uint16_t>(e->index + 1);
            break;
        }
    }
    m_highlight = found;
    return true;
}

// 0x0011768c VMediaBrwPage::HandlePlayEvent (name ours).
void VMediaBrwPage::HandlePlayEvent(const uint8_t* d) {
    const uint8_t* path = BrowsePath();
    const uint16_t path_key = RdU16(path + 4);
    HideItemLoading();
    const uint8_t event = d[1];
    if (event == 0) {
        if (IsFollowSource()) {
            bool matches;
            if (m_type == kTypeUsb || m_type == kTypeSd) {
                const int32_t dev = d[3];
                if (dev == 1) {
                    matches = RdBe16(d + 6) == path_key;
                } else {
                    matches = dev != 2 || RdBe16(d + 8) == path_key;
                }
            } else {
                matches = m_type != kTypeIpod || d[12] != 0;
            }
            if (matches) {
                if (!m_shuffle_on || m_type != kTypeIpod) m_highlight = RdBe16(d + 10);
                ScrollToHighlight();
                SetHighLightItem();
                return;
            }
            if (!m_follow) return;
            VCursorLogic::Instance()->ClearCursor(true);
            if (m_btn1_play->IsSelected() || m_btn2_play->IsSelected() || m_btn3_play->IsSelected()) {
                DeselectPlayButtons();
            }
        } else {
            if (!m_follow) return;
            VCursorLogic::Instance()->ClearCursor(true);
            UpdateSourceType();
        }
    } else if (event == 2) {
        if (!m_follow) {
            m_highlight = RdBe16(d + 13);
            return;
        }
        VCursorLogic::Instance()->ClearCursor(true);
        UpdateSourceType();
    } else if (event == 1) {
        if (RdBe16(d + 6) != path_key && path_key != RdBe16(d + 8)) return;
        const uint16_t idx = RdBe16(d + 10);
        if (idx == 0) return;
        m_clicked_index = 0xffff;
        StartTimer(m_track_error_timer, kTrackErrorMs);
        VMediaBrowseCache::Instance()->SetEntryValue8(static_cast<uint16_t>(idx - 1), 0x83);
        return;
    } else {
        return;
    }
    VMediaBrowseCache::Instance()->StopFetch();
    VMediaProxy::Instance()->OnStartBrowse(static_cast<uint8_t>(m_device), 0, 0x14);
}

// 0x00117ca8 VMediaBrwPage::OnItemClicked
void VMediaBrwPage::OnItemClicked(Item* item, int32_t index, int32_t type) {
    (void)type;
    if (index == -1) return;
    BRW_LOG("OnItemClicked", 0x5cc, " ==== HMI ==== INFO: OnItemClicked: idx = %d", index);
    if (m_list->GetCursorIndex() != 0) StopTimer(m_play_mode_timer);
    if (m_level == 0) {
        m_list->SetActivedItem(-1);
        SelectSource(index);
        m_followed = false;
    } else if (m_type == kTypeUsb || m_type == kTypeSd) {
        ClickUsbSdItem(item, index);
    } else if (m_type == kTypeIpod) {
        // TODO(phase3i): the iPod item click (0x00112d4c, category
        // drill-down and play).
    } else if (m_type == kTypeBt) {
        ClickBtItem(index);
    }
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
}

// 0x00112b58 VMediaBrwPage::ClickBtItem (BT row activation)
void VMediaBrwPage::ClickBtItem(int32_t index) {
    if (index < 0 || index >= m_entry_count || m_awaiting_path) return;
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->GetA2dpConnectState()) return;
    const BtBrowseEntry* entry = m_bt_browse.Entry(static_cast<uint32_t>(index));
    bt->SendCommand(BtBrowsePositionCommand(index, entry));
    if (!entry) return;
    if (entry->folder) {
        NavigateBtBrowse(BtBrowseItemCommand(*entry));
        return;
    }
    if (IsPowerRestricted()) return;
    if (AudioMode() != kModeBt && bt->GetCallNum() != 0) {
        VDisplayProxy::Instance()->ShowPopPage(0x1c);
        return;
    }
    VMediaProxy* media = VMediaProxy::Instance();
    if (IsCurrentSource() && m_bt_browse.IsPlayingTrack(static_cast<uint32_t>(index), m_bt_title)) {
        media->ControlHMIPlayMode(m_bt_playing ? 0 : 1, 1, false);
    } else if (bt->SendCommand(BtBrowseItemCommand(*entry))) {
        SwitchSourceFromBrowse(static_cast<uint16_t>(index));
        media->SetHmiPlayMode(1);
        if (IsCurrentSource()) VAudioProxy::Instance()->onSetUnMuteCmd();
    }
    RefreshList();
}

// 0x00112f3c VMediaBrwPage::ClickUsbSdItem (name ours).
void VMediaBrwPage::ClickUsbSdItem(Item* item, int32_t index) {
    if (m_type != kTypeUsb && m_type != kTypeSd) return;
    const uint16_t idx = static_cast<uint16_t>(index);
    const MediaBrowseCacheEntry* entry = 0;
    if (VMediaBrowseCache::Instance()->GetEntry(idx, 1, &entry) != 0 || !entry) return;
    const int flags = entry->value8 & 0x7f;
    VMediaProxy* media = VMediaProxy::Instance();
    const uint8_t dev = static_cast<uint8_t>(m_device);
    if (flags != 0) {
        VMediaBrwListBtnCtrl* row = AsRow(item);
        if (!row) {
            LogNull("pListBtn", "OnItemClickedUsbSd", 0x1a8a);
            return;
        }
        if (flags == 1 || flags == 2 || flags == 3) {
            row->SetFirstIconIndex(0);
            row->SetText(0, kStrTrackError);
        } else if (flags == 5) {
            row->SetFirstIconIndex(0);
            row->SetText(0, kStrDrmError);
        }
        StartTimer(m_track_error_timer, kTrackErrorMs);
        return;
    }
    if (entry->type == 0) {
        if (IsPowerRestricted()) {
            VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
            return;
        }
        m_clicked_index = static_cast<uint32_t>(index);
        if (g_knob_push) {
            g_knob_push = false;
            m_knob_select = false;
        }
        StartTimer(m_play_wait_timer, kPlayWaitMs);
        HideItemLoading();
        const uint16_t number = static_cast<uint16_t>(idx + 1);
        if (m_highlight == number) {
            if (media->GetHmiPlayMode() == 0) {
                media->OnBrowseIn(dev, number, 1, 0x14);
                media->ControlHMIPlayMode(1, 1, false);
            } else {
                media->OnBrowseIn(dev, number, 0, 0x14);
                media->ControlHMIPlayMode(0, 1, false);
            }
        } else {
            m_highlight = number;
            media->OnBrowseIn(dev, number, 1, 0x14);
            media->ControlHMIPlayMode(1, 1, false);
        }
        SwitchSourceFromBrowse(idx);
        return;
    }
    if (entry->type < 0 || entry->type > 2) return;
    if (g_knob_push) {
        g_knob_push = false;
        m_knob_select = true;
    }
    m_list->SetActivedItem(-1);
    m_followed = false;
    EnterFolder(index);
    ShowListLoading();
    ShowBlankList();
    m_awaiting_path = true;
    m_list_ready = false;
    m_first_update = 0;
    m_list->SetFixedLineCount(0, true);
    m_list->SetItemNum(0, 0);
    VMediaBrowseCache::Instance()->StopFetch();
    if (IsRegion2()) VMediaBrowseCache::Instance()->Clear();
    media->OnBrowseIn(dev, static_cast<uint16_t>(idx + 1), 0, 0x14);
    media->ResetBallacheIndex();
}

// 0x0010e64c VMediaBrwPage::EnterFolder (name ours): the headline shows
// the folder before its path info arrives.
void VMediaBrwPage::EnterFolder(int32_t index) {
    const MediaBrowseCacheEntry* entry = 0;
    if (VMediaBrowseCache::Instance()->GetEntry(static_cast<uint16_t>(index), 1, &entry) != 0 || !entry) return;
    if (m_type == kTypeIpod) {
        if (BrowseHeader()[0x13] == 0) return;
    } else {
        if (m_type != kTypeUsb && m_type != kTypeSd) return;
        if (entry->type - 1u > 1u) return;
    }
    const uint8_t* cur = BrowsePath();
    uint8_t path[0xa8];
    memset(path, 0, sizeof(path));
    path[0] = static_cast<uint8_t>(cur[0] + 1);
    path[1] = static_cast<uint8_t>(entry->type);
    memcpy(path + 8, cur + 8, 4);
    const int32_t type = entry->type;
    memcpy(path + 0xc, &type, 4);
    const int32_t value4 = entry->value4;
    memcpy(path + 0x10, &value4, 4);
    size_t n = entry->name_len;
    path[0x14] = entry->name_len;
    if (n > 0x90) n = 0x90;
    memcpy(path + 0x15, entry->name, n);
    UpdateHeadData(path);
}

// 0x00113f0c VMediaBrwPage::SelectSource (name ours): a source-list row.
void VMediaBrwPage::SelectSource(int32_t index) {
    StopTimer(m_loading_timer);
    VMediaProxy* media = VMediaProxy::Instance();
    uint8_t path[0xa8];
    memset(path, 0, sizeof(path));
    switch (index) {
    case 0: {
        const uint8_t error = media->GetErrorType(2);
        if (error == 3) {
            DispNoPlayableFile();
            m_type = kTypeSd;
            m_device = 2;
            SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
            m_list->SetItemNum(0, 0);
            static const char* const kNames[] = {"SD-Karte", "SD card", "Carte SD", "Scheda SD", "Tarjeta SD"};
            // DEVIATION: stock picks the name from .rodata by language
            // (0x004124c8 / 0x004124d0 / 0x004124dc for 1..3); ours keeps
            // the same strings in this table.
            const int lang = VDisplayProxy::Instance()->GetLanguage();
            if (lang < 0 || lang > 4) break;
            const char* name = kNames[lang];
            path[0x14] = static_cast<uint8_t>(strlen(name));
            memcpy(path + 0x15, name, strlen(name));
            break;
        }
        if (error == 1 || error == 2) {
            media->SetErrorCode(error == 1 ? 5 : 0xb);
            VDisplayProxy::Instance()->ShowPopPage(0x62);
            return;
        }
        const uint32_t status = media->GetMediaMountStatus(3);
        if (status < 2 || status > 5) return;
        StartDeviceBrowse(kTypeSd, 2);
        return;
    }
    case 1: {
        if (!IsMounted(1)) {
            if (!IsMounted(2)) return;
            const uint8_t error = media->GetErrorType(1);
            if (error == 3) {
                DispNoPlayableFile();
                m_type = kTypeUsb;
                m_device = 1;
                SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
                path[0x14] = 3;
                memcpy(path + 0x15, "USB", 3);
                m_list->SetItemNum(0, 0);
                UpdateHeadData(path);
                if (g_knob_push) {
                    g_knob_push = false;
                    m_knob_select = false;
                }
                return;
            }
            if (error == 1 || error == 2) {
                media->SetErrorCode(error == 1 ? 3 : 10);
                VDisplayProxy::Instance()->ShowPopPage(99);
                return;
            }
            const uint32_t status = media->GetMediaMountStatus(2);
            if (status < 2 || status > 5) return;
            StartDeviceBrowse(kTypeUsb, 1);
            return;
        }
        const uint32_t status = media->GetMediaMountStatus(1);
        if (status != 6 && status != 7) {
            // TODO(phase3i): VMediaProxy +0x2754 / +0x2758 (0x000dbe0c /
            // 0x000dbe1c, the iAP session) also leads to the no-file view.
            if (status == 8) {
                media->SetErrorCode(7);
                VDisplayProxy::Instance()->ShowPopPage(0x18);
                return;
            }
            if (status == 9) {
                media->SetErrorCode(0xc);
                VDisplayProxy::Instance()->ShowPopPage(0x95);
                return;
            }
            if (status < 2 || status > 5) return;
            StartDeviceBrowse(kTypeIpod, 3);
            return;
        }
        VCursorLogic::Instance()->ClearCursor(true);
        DispNoPlayableFile();
        m_device = 3;
        m_type = kTypeIpod;
        SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
        path[0x14] = 4;
        memcpy(path + 0x15, "iPod", 4);
        break;
    }
    case 2:
        if (IsBtAudioOffered()) {
            const BtState bt = VBTProxy::Instance()->GetState();
            if (!bt.powered) {
                VDisplayProxy::Instance()->PushPage(0x5d);
            } else if (!bt.Connected(kBtProfileA2dp)) {
                VDisplayProxy::Instance()->PushPage(0x50);
            } else {
                StartBtBrowse(true);
            }
            return;
        }
        if (!IsMounted(4)) return;
        m_type = kTypeAux;
        SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
        ShowAuxContent();
        if (!g_knob_push) return;
        g_knob_push = false;
        m_knob_select = false;
        return;
    case 3:
        if (IsBtAudioOffered() && IsMounted(4)) {
            m_type = kTypeAux;
            SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
            m_list->SetItemNum(0, 0);
            ShowAuxContent();
            if (g_knob_push) {
                g_knob_push = false;
                m_knob_select = false;
                m_btn1_play->SetSelected(m_btn1_play->IsVisible());
            }
        }
        return;
    default:
        return;
    }
    UpdateHeadData(path);
    if (g_knob_push) {
        g_knob_push = false;
        m_knob_select = false;
    }
}

// The browse start of a mounted device (the shared tail of 0x00113f0c's
// device rows, with 0x0010e754). Name ours.
void VMediaBrwPage::StartDeviceBrowse(int type, int device) {
    m_type = type;
    m_device = device;
    SetActiveMediaBrowseDevice(static_cast<uint8_t>(m_type));
    SetAwaitingLevel();
    m_list->SetItemNum(0, 0);
    ShowListLoading();
    ShowBlankList();
    VMediaBrowseCache::Instance()->StopFetch();
    VMediaProxy::Instance()->OnStartBrowse(static_cast<uint8_t>(m_device), 1, 0x14);
    if (g_knob_push) {
        g_knob_push = false;
        m_knob_select = true;
    }
}

// 0x00114afc VMediaBrwPage::StartBtBrowse (BT branch of Start)
void VMediaBrwPage::StartBtBrowse(bool reset_path) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    m_type = kTypeBt;
    m_device = 0;
    SetActiveMediaBrowseDevice(kTypeBt);
    m_bt_browse = BtBrowse();
    m_bt_browse.playing_uid = state.playing_uid;
    m_bt_title = state.title;
    m_bt_playing = state.IsPlaying();
    m_follow = IsCurrentSource();
    VMediaBrowseCache::Instance()->StopFetch();
    m_list->SetFixedLineCount(0, true);
    m_list->SetItemNum(0, 0);
    m_list->ScrollToItem(0);
    UpdateBTAudioHeadData();
    if (!state.Connected(kBtProfileA2dp) || state.browse_connection != 2) {
        ShowBtStatus();
        return;
    }
    if (!m_bt_browse_open) {
        const uint8_t shown = 1;
        m_bt_browse_open = bt->SendCommand(BtMakeCommand(0x74, &shown, 1));
    }
    if (!m_bt_browse_open) {
        ShowBtStatus();
        return;
    }
    NavigateBtBrowse(BtBrowseRootCommand(reset_path));
}

// 0x000c3718 VBTProxy::OnBTAudioBrwPageShowCmd (hide browse)
void VMediaBrwPage::EndBtBrowse() {
    if (!m_bt_browse_open) return;
    m_bt_browse_open = false;
    const uint8_t hidden = 0;
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x74, &hidden, 1));
}

void VMediaBrwPage::NavigateBtBrowse(const BtCommand& command) {
    if (!VBTProxy::Instance()->SendCommand(command)) {
        ShowBtStatus();
        return;
    }
    m_bt_browse.BeginNavigation();
    m_awaiting_path = true;
    m_bt_awaiting_entries = false;
    m_bt_window_request = -1;
    m_list_ready = false;
    m_first_update = 0;
    m_list->GetSliderEngine()->Stop();
    m_list->SetActivedItem(-1);
    m_list->SetItemNum(0, 0);
    ShowBlankList();
    m_entry_count = 0;
    ShowListLoading();
}

// 0x0010e9d0 VMediaBrwPage::UpdateBTAudioHeadData
void VMediaBrwPage::UpdateBTAudioHeadData() {
    const BtState bt = VBTProxy::Instance()->GetState();
    const BtDevice* device = bt.Connected(kBtProfileA2dp);
    const char* name = m_bt_browse.path.c_str();
    if (m_bt_browse.depth == 0) name = device ? device->name.c_str() : "";
    uint8_t path[0xa8] = {};
    path[0] = m_bt_browse.depth;
    UpdateHeadData(path, name);
    ShowPlayModeBtnForPath(1);
}

// 0x00113d18 VMediaBrwPage::ShowBtStatus (connected player or browsing error)
void VMediaBrwPage::ShowBtStatus() {
    const BtState bt = VBTProxy::Instance()->GetState();
    m_bt_browse.BeginNavigation();
    m_bt_browse.depth = 0;
    m_bt_browse.path.clear();
    m_bt_window_request = -1;
    m_awaiting_path = false;
    m_bt_awaiting_entries = false;
    m_entry_count = 0;
    StopTimer(m_loading_timer);
    m_list->SetFixedLineCount(0, true);
    m_list->SetItemNum(0, 0);
    ShowBlankList();
    HideListLoading();
    UpdateBTAudioHeadData();
    const bool connected = bt.Connected(kBtProfileA2dp) != 0;
    if (!connected) m_text_center->SetText(0xe090);
    else if (!bt.title.empty()) m_text_center->SetText(bt.title.c_str());
    else m_text_center->SetText(kStrBtAudio);
    m_text_center_b->SetText(bt.artist.c_str());
    m_text_center->SetVisibility(true);
    m_text_center_b->SetVisibility(connected && !bt.artist.empty());
    SetLineVisible(m_play_btn_type != 0);
    hmi_wrapper_igdt_set_branch(kBranchListState, 1);
}

// 0x0010cfac VMediaBrwPage::SwitchSourceFromBrowse (name ours): a file of
// another source switches the audio source.
void VMediaBrwPage::SwitchSourceFromBrowse(uint16_t index) {
    const int mode = AudioMode();
    if (mode != kModeSd && mode != kModeUsb && mode != kModeAux && mode != kModeIpod && mode != kModeBt) {
        if (!IsRegion2() || mode != 0x10) return;
    }
    if (IsCurrentSource()) return;
    if (m_type == kTypeBt) {
        const BtBrowseEntry* entry = m_bt_browse.Entry(index);
        if (entry && !entry->folder) VControlTask::Instance()->PostMediaSrcChangeByBrw(m_type);
        return;
    }
    VMediaProxy::Instance()->ResetBallacheIndex();
    const MediaBrowseCacheEntry* entry = 0;
    if (VMediaBrowseCache::Instance()->GetEntry(index, 1, &entry) != 0 || !entry) return;
    if (m_type == kTypeUsb || m_type == kTypeSd) {
        if (entry->type != 0) return;
    } else if (m_type != kTypeIpod || BrowseHeader()[0x13] != 0) {
        return;
    }
    const int dev_index = m_type == kTypeUsb ? 2 : (m_type == kTypeSd ? 3 : 1);
    if (!VAudioProxy::Instance()->IsMediaDeviceAvailable(dev_index)) return;
    // DEVIATION: stock emits VDisplayTask::SigMediaSrcChangeByBrw (queued to
    // VControlTask::SwitchMediaSource, 0x000337cc); ours posts through
    // VControlTask.
    VControlTask::Instance()->PostMediaSrcChangeByBrw(m_type);
}

// 0x0010f874 VMediaBrwPage::StartPlayModeTimer
// Name is ours.
void VMediaBrwPage::StartPlayModeTimer() {
    StartTimer(m_play_mode_timer, kPlayModeMs);
}

// 0x0010d170 VMediaBrwPage::SetPlayFromBrowse (name ours): a play-mode
// button switches to the browsed source or resumes playback.
void VMediaBrwPage::SetPlayFromBrowse() {
    const int mode = AudioMode();
    if (mode != kModeSd && mode != kModeUsb && mode != kModeAux && mode != kModeIpod && mode != kModeBt) {
        if (!IsRegion2() || mode != 0x10) return;
    }
    VMediaProxy* media = VMediaProxy::Instance();
    if (!IsCurrentSource()) {
        VControlTask::Instance()->PostMediaSrcChangeByBrw(m_type);
        media->ResetBallacheIndex();
        VAudioProxy* audio = VAudioProxy::Instance();
        switch (m_type) {
        case kTypeUsb: audio->SetAudioMediaChannelForMediaPage(2); break;
        case kTypeSd: audio->SetAudioMediaChannelForMediaPage(3); break;
        case kTypeIpod: audio->SetAudioMediaChannelForMediaPage(1); break;
        case kTypeBt: audio->SetAudioMediaChannelForMediaPage(5); break;
        case kTypeAux: audio->SetAudioMediaChannelForMediaPage(4); break;
        default: break;
        }
        return;
    }
    if (media->GetHmiPlayMode() == 1) return;
    log_simple("HMI_MEDIA",
               " ==== HMI ==== HMI_MEDIA: [HMI BROWSERLIST]:: SetPlayModeFromBrowers setPLAY unMute line =%d, \n",
               0x10be);
    media->SetHmiPlayMode(1);
    VAudioProxy::Instance()->onSetUnMuteCmd();
}

// 0x001126b4 VMediaBrwPage::OnBtnSrcSelClicked
void VMediaBrwPage::OnBtnSrcSelClicked(Item*, int32_t, int32_t, int32_t) {
    if (m_type == kTypeBt) {
        EndBtBrowse();
        StopTimer(m_loading_timer);
    }
    for (int i = 0; i < 4; ++i) {
        VMediaBrwListBtnCtrl* row = AsRow(m_list->GetDataItem(i));
        if (!row) {
            LogNull("pListBtn", "OnBtnSrcSelClicked", 0xb8b);
            continue;
        }
        row->SetState(2);
    }
    m_list->GetSliderEngine()->Stop();
    VCursorLogic::Instance()->ClearCursor(true);
    DeselectPlayButtons();
    m_followed = false;
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
    ShowBlankList();
    m_level = 0;
    m_list->ScrollToItem(0);
    m_entry_count = SourceRowCount();
    ShowPlayModeBtnForPath(0);
    m_list->SetFixedLineCount(m_entry_count, true);
    m_list->SetItemNum(m_entry_count, 0);
    hmi_wrapper_igdt_set_branch(kBranchLevel, static_cast<uint16_t>(m_level));
    hmi_wrapper_igdt_set_branch(kBranchListState, 0);
    RefreshList();
}

// 0x00115e98 VMediaBrwPage::OnBtnPathClicked
void VMediaBrwPage::OnBtnPathClicked(Item*, int32_t, int32_t, int32_t) {
    m_list->GetSliderEngine()->Stop();
    VCursorLogic::Instance()->ClearCursor(true);
    DeselectPlayButtons();
    if (m_type != kTypeAux && m_level != 0) {
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
        ScrollToPathItem();
    }
    StopTimer(m_play_mode_timer);
}

// The shared part of the SrcRoot / Folder1 / Folder2 buttons (inline in
// stock): back to folder level `back` of the path.
void VMediaBrwPage::BrowseBack(uint8_t back) {
    if (m_type == kTypeBt) {
        const uint8_t levels = back == 0 ? m_bt_browse.depth : static_cast<uint8_t>(3 - back);
        if (levels == 0 || levels > m_bt_browse.depth || m_awaiting_path) return;
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
        NavigateBtBrowse(BtBrowseUpCommand(levels));
        return;
    }
    m_list->GetSliderEngine()->Stop();
    VCursorLogic::Instance()->ClearCursor(true);
    DeselectPlayButtons();
    if (back != 0) {
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
    }
    m_followed = false;
    m_list->SetItemNum(0, 0);
    if (!m_loading_timer->isActive() && IsBrowsable(m_type)) m_awaiting_path = true;
    ShowListLoading();
    ShowBlankList();
    m_list_ready = false;
    m_first_update = 0;
    m_list->SetFixedLineCount(0, true);
    m_list->SetItemNum(0, 0);
    VMediaBrowseCache::Instance()->StopFetch();
    if (IsRegion2()) VMediaBrowseCache::Instance()->Clear();
    VMediaProxy::Instance()->OnBrowseBack(static_cast<uint8_t>(m_device), back, 0x14);
    if (back == 0) {
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
    }
}

// 0x001123e0 VMediaBrwPage::OnBtnSrcRootClicked
void VMediaBrwPage::OnBtnSrcRootClicked(Item*, int32_t, int32_t, int32_t) {
    if (m_type != kTypeBt) {
        if (m_root_btn_lock) return;
        if (BrowsePath()[0] == 0) return;
        m_root_btn_lock = true;
    }
    BRW_LOG("OnBtnSrcRootClicked", 0xc29, " ==== HMI ==== INFO: OnBtnSrcRootClicked");
    BrowseBack(0);
    if (m_type != kTypeBt) m_level = 1;
    StopTimer(m_play_mode_timer);
}

// 0x00112114 VMediaBrwPage::OnBtnFolder1Clicked
void VMediaBrwPage::OnBtnFolder1Clicked(Item*, int32_t, int32_t, int32_t) {
    if (m_type != kTypeBt) {
        if (!m_folder_btn_lock) {
            const uint8_t level = BrowsePath()[0];
            if (level < 2) return;
            m_folder_btn_lock = true;
            m_folder_btn_level = static_cast<uint8_t>(level - 2);
        } else if (m_folder_btn_level < 2) {
            return;
        }
    }
    BRW_LOG("OnBtnFolder1Clicked", 0xc98, " ==== HMI ==== INFO: OnBtnFolder1Clicked");
    BrowseBack(1);
    StopTimer(m_play_mode_timer);
}

// 0x00111ea4 VMediaBrwPage::OnBtnFolder2Clicked
void VMediaBrwPage::OnBtnFolder2Clicked(Item*, int32_t, int32_t, int32_t) {
    BRW_LOG("OnBtnFolder2Clicked", 0xce8, " ==== HMI ==== INFO: OnBtnFolder2Clicked");
    BrowseBack(2);
    StopTimer(m_play_mode_timer);
}

// 0x0010c39c VMediaBrwPage::OnBtnBackClicked
void VMediaBrwPage::OnBtnBackClicked(Item*, int32_t, int32_t, int32_t) {
    BRW_LOG("OnBtnBackClicked", 0xd38, " ==== HMI ==== INFO: OnBtnBackClicked");
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0010fbd4 VMediaBrwPage::OnBtnPlayClicked
void VMediaBrwPage::OnBtnPlayClicked(Item*, int32_t, int32_t y, int32_t) {
    if (m_play_btn_type == 0) return;
    PlayModeAction(y);
}

// 0x0010fa10 VMediaBrwPage::PlayModeAction (name ours): Play of the play
// row; knob -1 when the knob pressed it.
void VMediaBrwPage::PlayModeAction(int knob) {
    if (m_type == kTypeBt && AudioMode() != kModeBt && VBTProxy::Instance()->GetCallNum() != 0) {
        VDisplayProxy::Instance()->ShowPopPage(0x1c);
        return;
    }
    if (VBTProxy::Instance()->GetA2dpConnectState() == 0 && m_type == kTypeBt && AudioMode() != kModeBt) {
        VDisplayProxy::Instance()->PushPage(0x50);
    } else {
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
        StartTimer(m_play_mode_timer, kPlayModeMs);
        hmi_wrapper_igdt_set_touch_permit(false);
        if (IsFileType(m_type)) {
            const uint8_t* h = BrowseHeader();
            if (h[0x12] == 0 || h[0x11] == 0 || (m_type != kTypeUsb && m_type != kTypeSd)) {
                VMediaProxy::Instance()->OnBrowseReqPlay(static_cast<uint8_t>(m_device));
                SetPlayFromBrowse();
            } else {
                StopTimer(m_play_mode_timer);
                NoPlayFileSelect();
                hmi_wrapper_igdt_set_touch_permit(true);
            }
        } else if (m_type == kTypeAux || m_type == kTypeBt) {
            const bool aux_other = m_type == kTypeAux && AudioMode() != kModeAux;
            if (aux_other) {
                if (knob == -1) {
                    m_btn1_play->SetState(0);
                    m_btn1_play->SetSelected(true);
                } else {
                    m_btn1_play->SetSelected(false);
                }
            } else if (m_type == kTypeBt && AudioMode() != kModeBt) {
                if (knob == -1) m_btn1_play->SetState(0);
                m_btn1_play->SetSelected(knob == -1);
            }
            SetPlayFromBrowse();
        }
    }
    if (g_knob_push) {
        g_knob_push = false;
        m_knob_select = false;
    }
}

// 0x0010f8d8 VMediaBrwPage::NoPlayFileSelect (name ours): the play row
// says there is no file in scope for a while.
void VMediaBrwPage::NoPlayFileSelect() {
    VMediaBrwListBtnCtrl* row0 = AsRow(m_list->GetDataItem(0));
    ShowPlayModeBtnForPath(0);
    if (!row0) {
        LogNull("pListBtn", "NoPlayFileSelect", 0x1fd0);
        return;
    }
    row0->SetText(0, kStrNoPlayFile);
    row0->SetRowType(3);
    row0->UpdateListBtnDisplay();
    row0->SetSelected(false);
    StartTimer(m_no_play_file_timer, kNoPlayFileMs);
}

// 0x00110140 VMediaBrwPage::OnBtnMixClicked
void VMediaBrwPage::OnBtnMixClicked(Item*, int32_t, int32_t, int32_t) {
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    const uint8_t* h = BrowseHeader();
    VCursorLogic::Instance()->ClearCursor(true);
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StartTimer(m_play_mode_timer, kPlayModeMs);
    hmi_wrapper_igdt_set_touch_permit(false);
    VMediaProxy* media = VMediaProxy::Instance();
    // The subfolder confirm popup (0xb5) replays the button tapped last.
    media->SetPlayModeButton(2);
    const uint8_t dev = static_cast<uint8_t>(m_device);
    const int32_t mode = HeaderMode(h);
    if (m_type == kTypeIpod) {
        media->OnBrowseReqShuffle(dev, (mode == 3 || mode == 10 || mode == 11) ? 9 : 3, 0);
    } else {
        if (m_type != kTypeUsb && m_type != kTypeSd) return;
        if (h[0x12] == 0) {
            if (h[0x11] != 0 && media->GetSubfolderScope() == 0) {
                StopTimer(m_play_mode_timer);
                VDisplayProxy::Instance()->ShowPopPage(kPopNoSubfolder);
                hmi_wrapper_igdt_set_touch_permit(true);
                return;
            }
        } else if (h[0x11] != 0) {
            StopTimer(m_play_mode_timer);
            NoPlayFileSelect();
            hmi_wrapper_igdt_set_touch_permit(true);
            return;
        }
        media->OnBrowseReqShuffle(dev, mode == 4 ? 0 : 4, 0);
    }
    SetPlayFromBrowse();
}

// 0x0010ff24 VMediaBrwPage::OnBtnRepeatClicked
void VMediaBrwPage::OnBtnRepeatClicked(Item*, int32_t, int32_t, int32_t) {
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    BRW_LOG("OnBtnRepeatClicked", 0xe1d, " ==== HMI ==== INFO: OnBtnRepeatClicked");
    VCursorLogic::Instance()->ClearCursor(true);
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StartTimer(m_play_mode_timer, kPlayModeMs);
    hmi_wrapper_igdt_set_touch_permit(false);
    VMediaProxy* media = VMediaProxy::Instance();
    media->SetPlayModeButton(3);
    const uint8_t dev = static_cast<uint8_t>(m_device);
    const uint8_t* h = BrowseHeader();
    const int32_t mode = HeaderMode(h);
    if (m_type == kTypeIpod) {
        media->OnBrowseReqRepeat(dev, mode == 6 ? 0 : 6, 0);
    } else {
        if (m_type != kTypeUsb && m_type != kTypeSd) return;
        if (h[0x12] == 0) {
            if (h[0x11] != 0 && media->GetSubfolderScope() == 0) {
                StopTimer(m_play_mode_timer);
                VDisplayProxy::Instance()->ShowPopPage(kPopNoSubfolder);
                hmi_wrapper_igdt_set_touch_permit(true);
                return;
            }
        } else if (h[0x11] != 0) {
            StopTimer(m_play_mode_timer);
            NoPlayFileSelect();
            hmi_wrapper_igdt_set_touch_permit(true);
            return;
        }
        media->OnBrowseReqRepeat(dev, mode == 7 ? 0 : 7, 0);
    }
    SetPlayFromBrowse();
}

// 0x00111630 VMediaBrwPage::OnScorllbarbgPress (stock spelling)
void VMediaBrwPage::OnScorllbarbgPress(Item*, int32_t, int32_t, int32_t) {
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
}

// 0x00111650 VMediaBrwPage::OnUpbuttonRelease
void VMediaBrwPage::OnUpbuttonRelease(Item*, int32_t, int32_t, int32_t) {
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
}

// 0x00111670 VMediaBrwPage::OnDownbuttonRelease
void VMediaBrwPage::OnDownbuttonRelease(Item*, int32_t, int32_t, int32_t) {
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
}

// 0x00111690 VMediaBrwPage::OnUpbuttonHold
void VMediaBrwPage::OnUpbuttonHold(Item*, int32_t, int32_t) {
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
}

// 0x001116b0 VMediaBrwPage::OnDownbuttonHold
void VMediaBrwPage::OnDownbuttonHold(Item*, int32_t, int32_t) {
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
}

// 0x001116d0 VMediaBrwPage::OnIndicatorForPage
void VMediaBrwPage::OnIndicatorForPage(Item*, int32_t, int32_t) {
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    StopTimer(m_play_mode_timer);
}

// 0x0010f810 VMediaBrwPage::SlotFollowModeTimerOut
void VMediaBrwPage::SlotFollowModeTimerOut() {
    BRW_LOG("SlotFollowModeTimerOut", 0x206c, " ==== HMI ==== INFO: ====SlotFollowModeTimerOut====");
    ResetFollowMode();
}

// 0x0010ee54 VMediaBrwPage::SlotPlayModeTimerOut
void VMediaBrwPage::SlotPlayModeTimerOut() {
    VControlTask::Instance()->SetBrowsePlayModeTimerActive(false);
    BRW_LOG("SlotPlayModeTimerOut", 0x207c, " ==== HMI ==== INFO: ====SlotPlayModeTimerOut====");
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x00114a90 VMediaBrwPage::SlotLoadingTimerOut
void VMediaBrwPage::SlotLoadingTimerOut() {
    BRW_LOG("SlotLoadingTimerOut", 0x2089, " ==== HMI ==== INFO: ====SlotLoadingTimerOut====");
    StopTimer(m_loading_timer);
    LoadingTimeout();
}

// 0x00114978 VMediaBrwPage::LoadingTimeout (name ours): the folder did not
// arrive in time.
void VMediaBrwPage::LoadingTimeout() {
    if (m_type == kTypeBt) {
        m_bt_window_request = -1;
        m_awaiting_path = false;
        m_bt_awaiting_entries = false;
        if (m_entry_count != 0) return;
    }
    if (m_level == 0) {
        // TODO(phase3i): the pending iPod browse (VMediaProxy +0x2088,
        // 0x001148c4) as in Start.
        return;
    }
    if (m_type == kTypeAux) return;
    hmi_wrapper_igdt_set_branch(kBranchListState, 2);
    SetLineVisible(false);
    if (!m_list_loading) {
        LogNull("m_pListLoading", "SlotLoadingTimerOut", 0x2060);
        return;
    }
    m_list_loading->SetActive(true);
    m_text_loading_b->SetText(kStrLoadingFailed);
}

// 0x0010f5b8 VMediaBrwPage::SlotPlayWaitTimerOut
void VMediaBrwPage::SlotPlayWaitTimerOut() {
    BRW_LOG("SlotPlayWaitTimerOut", 0x2097, " ==== HMI ==== INFO: ====SlotPlayWaitTimerOut====");
    StopTimer(m_play_wait_timer);
    if (!m_item_loading) LogNull("m_pItemLoading", "SlotPlayWaitTimerOut", 0x2099);
}

// 0x0010f528 VMediaBrwPage::SlotTrackErrorTimerOut
void VMediaBrwPage::SlotTrackErrorTimerOut() {
    BRW_LOG("SlotTrackErrorTimerOut", 0x20a9, " ==== HMI ==== INFO: ====SlotTrackErrorTimerOut====");
    StopTrackError();
}

// 0x0010f690 VMediaBrwPage::SlotNoPlayFileTimerOut
void VMediaBrwPage::SlotNoPlayFileTimerOut() {
    BRW_LOG("SlotNoPlayFileTimerOut", 0x20b6, " ==== HMI ==== INFO: ====SlotNoPlayFileTimerOut====");
    StopTimer(m_no_play_file_timer);
    if (m_list->GetStaticList()->GetSelectedIndex() == 0) {
        m_btn1_play->SetSelected(true);
        m_btn2_play->SetSelected(true);
        m_btn3_play->SetSelected(true);
    }
    ShowPlayModeBtnForPath(1);
}

// 0x00111628 VMediaBrwPage::OnScrollBarDisplayed
void VMediaBrwPage::OnScrollBarDisplayed(bool displayed) {
    m_scrollbar_shown = displayed;
}

// Stock 0x00117e2c (SetBinding) and 0x0010ee24, as VDisplayTask's slot at
// address 0x000657ec calls them.
void VMediaBrwPage::RefreshForPlayPause() {
    m_binding = true;
    RefreshList();
}

// 0x00117e34 VMediaBrwPage::SlotBindDataFinish
void VMediaBrwPage::SlotBindDataFinish() {
    m_binding = false;
}

// The knob guard of RREUp / RREDn (name ours), inline in stock RREDn at
// address 0x0010ef30 and RREUp at 0x0010f114.
bool VMediaBrwPage::KnobPermitted() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScreen) || !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return false;
        }
    }
    if (m_play_mode_timer->isActive()) return false;
    if (AudioMode() != kModeAux && m_type == kTypeAux && m_level != 0) {
        m_btn1_play->SetSelected(true);
        return false;
    }
    if (m_type == kTypeBt && m_level != 0 && m_btn1_play->IsVisible()) {
        m_btn1_play->SetSelected(true);
        return false;
    }
    if (m_entry_count == 0) return false;
    if (m_level != 0 && IsRegion2() && IsFileType(m_type) &&
        VMediaBrowseCache::Instance()->GetCachedCount() != m_entry_count) {
        return false;
    }
    if (!m_list_ready) return false;
    m_follow = false;
    StartTimer(m_follow_timer, kFollowModeMs);
    return true;
}

// Stock 0x0010f114 (vtable slot 0x10c; no decompile export).
void VMediaBrwPage::RREUpHandler() {
    if (!KnobPermitted()) return;
    ItemBase* item0 = m_list->GetDataItem(0);
    IgdtButton* row0 = item0 ? dynamic_cast<IgdtButton*>(item0) : 0;
    if (row0 && row0->IsSelected()) {
        if (m_list->GetDisplayedItemCount() > 1) row0->SetSelected(false);
    } else if (m_list->GetDisplayedItemCount() > 1 &&
               (m_btn1_play->IsSelected() || m_btn2_play->IsSelected() || m_btn3_play->IsSelected())) {
        DeselectPlayButtons();
    }
    VCursorLogic::Instance()->RREUpHandler();
}

// Stock 0x0010ef30 (vtable slot 0x110; no decompile export).
void VMediaBrwPage::RREDnHandler() {
    if (!KnobPermitted()) return;
    VCursorLogic::Instance()->RREDnHandler();
}

// 0x0010fbe8 VMediaBrwPage::OnPlayModeBtnKey (name ours): the knob push.
int VMediaBrwPage::OnKnobPush(int state) {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScreen)) return 0;
        if (!VDisplayProxy::Instance()->IsPopupStackClear()) return 0;
    }
    const int mode = AudioMode();
    const bool single_play = m_level != 0 &&
                             ((mode != kModeAux && m_type == kTypeAux) ||
                              (m_type == kTypeBt && m_btn1_play->IsVisible()));
    if (single_play && m_btn1_play->IsSelected()) {
        if (state == 3) {
            m_btn1_play->SetState(1);
            return 0;
        }
        if (state == 4 || state == 6 || state == 8 || state == 10) {
            if (m_play_btn_type != 0) PlayModeAction(-1);
            return 0;
        }
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
        g_knob_push = true;
    } else {
        m_follow = false;
        StartTimer(m_follow_timer, kFollowModeMs);
        if (state != 3) g_knob_push = true;
    }
    VCursorLogic::Instance()->RREPushHandler(state);
    return 0;
}

// 0x0010fdb0 VMediaBrwPage::IgdtKeyHandler
unsigned VMediaBrwPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    const int key = ev->code >> 8;
    VMediaBrwPage* page = dynamic_cast<VMediaBrwPage*>(VPageManager::Instance()->FindPage(kScreen));
    if (key == kKeyTuneUp) {
        if (page) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(kKeyTuneUp) ? 1 : 0;
    }
    if (key == kKeyTuneDown) {
        if (page) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(kKeyTuneDown) ? 1 : 0;
    }
    if (key == kKeyTunePush) {
        if (page && page->OnKnobPush(ev->code & 0xf) != 0) page->RefreshList();
        return hmi_wrapper_igdt_release_key(kKeyTunePush) ? 1 : 0;
    }
    if (key == kKeyRadio) {
        if (!page) {
            LogNull("pPage", "IgdtKeyHandler", 0x1f8e);
        } else if (!page->IsActive()) {
            hmi_wrapper_igdt_remove_page(kScrMediaMain, 0);
        }
    }
    return 0;
}
