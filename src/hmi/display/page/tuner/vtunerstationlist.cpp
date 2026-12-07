// Stock source: display/page/tuner/vtunerstationlist.cpp
#include "display/page/tuner/vtunerstationlist.h"

#include <stdio.h>
#include <string.h>

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/dynamiclist.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vstationlistbtnctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/tuner/vtunerdata.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::DynamicList;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemBase;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Scrollbar;
using STDPlusLogicalControlLibrary::Slider;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::TextItemContainer;
using STDPlusLogicalControlLibrary::VStationListBtnCtrl;

namespace {

const char kFile[] = "display/page/tuner/vtunerstationlist.cpp";
const uint8_t kScreen = 0xfb;
const uint8_t kScrStationUpdate = 0xfc;      // "Updating station list..."
const uint8_t kScrStationListOption = 0xfd;  // long-press menu over the list

// Unit suffixes: Russian (lang == 3) uses Cyrillic UTF-8 (0x414414 / 0x414420);
// all other languages use the VWThesis PUA glyphs U+F848 (MHz) / U+F849 (kHz).
const char kUnitFmRu[] = "\xd0\x9c\xd0\x93\xd1\x86";
const char kUnitAmRu[] = "\xd0\xba\xd0\x93\xd1\x86";
const char kUnitFmGlyph[] = "\xef\xa1\x88";
const char kUnitAmGlyph[] = "\xef\xa1\x89";
const int kLangRussian = 3;

void FormatStationFreq(uint16_t freq, bool is_fm, char* out, size_t cap) {
    const bool ru = VDisplayProxy::Instance()->GetLanguage() == kLangRussian;
    if (!is_fm) {
        snprintf(out, cap, "%u %s", (unsigned)freq, ru ? kUnitAmRu : kUnitAmGlyph);
    } else {
        snprintf(out, cap, "%u.%u %s", (unsigned)(freq / 100), (unsigned)((freq % 100) / 10),
                 ru ? kUnitFmRu : kUnitFmGlyph);
    }
}

void CopyStationPs(const uint8_t* rec, char out[10]) {
    memcpy(out, rec + 3, 9);
    out[9] = '\0';
}

const int kDisplayTimerMs = 120000;
const int kUpdateTimerMs = 32;

// Hard keys (VKeyDriver codes).
const int kKeyRadio = 1;
const int kKeyTunePush = 6;
const int kKeyTuneUp = 7;
const int kKeyTuneDown = 8;

// IGDT branch of the "no station" text (1 shown).
const uint32_t kBranchNoStation = 0x100103c;

// String ids: "No stations" (AM / FM) and the title "AM / FM station list".
const uint32_t kStrNoStationAm = 0x1ad1b;
const uint32_t kStrNoStationFm = 0x1ad72;
const uint32_t kStrTitleFm = 0x1aa73;
const uint32_t kStrTitleAm = 0x1a121;
const uint8_t kCurrBandFm = 1;

// The 12 IGDT colours the ctor tints by region / platform (as the tuner
// main page's).
const uint32_t kTintTags[] = {0x42106a82, 0x42106a83, 0x42106a84, 0x42106a85, 0x42106a86, 0x42106a87,
                              0x42106a88, 0x42106a89, 0x42106a8a, 0x42106a97, 0x42106a98, 0x42106a99};
const uint32_t kTintRegion2Platform1 = 0xffc00010;
const uint32_t kTintRegion2 = 0xff1e5aff;
const uint32_t kTintDefault = 0xffe6be00;

// The 18 pool rows (three pages of six), unrolled in stock's ctor: row i
// is at y = 0x3f + 0x44 * i, its tags step by 0x17 from 0x40102e1d, its
// visibility / dynamic ids by 3 from 0x100103d, its icon ids by 0xe from
// 0x30019c7 and its text ids / colour tags by 2 from 0xd7f / 0x45100d6a.
const int kRowCount = 18;
const int kRowX = 0x16;
const int kRowY = 0x3f;
const int kRowW = 0x2ad;
const int kRowH = 0x47;
const int kRowPitch = 0x44;
const uint32_t kRowTag = 0x40102e1d;
const uint32_t kRowTagStep = 0x17;
const uint32_t kRowVisId = 0x100103d;
const uint32_t kRowIcon = 0x30019c7;
const uint32_t kRowIconStep = 0xe;
const unsigned kRowTextId = 0xd7f;
const uint32_t kRowTextColor = 0x45100d6a;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return bg ? static_cast<ButtonBackground*>(bg) : 0;
}

// One pool row (the unrolled block of the ctor). cursor: the focus frame
// every row shares.
VStationListBtnCtrl* CreateRow(VTunerStationListPage* page, int i) {
    const int32_t y = kRowY + kRowPitch * i;
    const uint32_t tag = kRowTag + kRowTagStep * i;
    const uint32_t vis = kRowVisId + 3 * i;
    ButtonBackground* pressed = AsBackground(
        ControlCreator::CreateCompositeBackground(kScreen, tag + 4, kRowX, y, kRowW, kRowH, 3));
    ButtonBackground* normal =
        AsBackground(ControlCreator::CreateCompositeBackground(kScreen, tag + 2, kRowX, y, kRowW, kRowH, 0));
    const uint32_t icon = kRowIcon + kRowIconStep * i;
    const uint32_t icons[4] = {icon, icon + 2, icon + 1, icon + 3};
    // Row 0's divider sits below row 0 (0x82); rows 1..17 sit above their row
    // (0x82 + 0x44 * (i - 1) = y - 1) in stock 0x0016f310.
    const int32_t line_y = (i == 0) ? 0x82 : (y - 1);
    ItemBase* line = ControlCreator::CreateComposite(page, kScreen, tag + 0x16, kRowX, line_y, kRowW, 3, 1);
    // DEVIATION: stock's text ctor (0x002d0348) also stores the text's
    // tag at +0x70, which nothing reads; ours has no such field.
    TextItemContainer texts;
    texts.push_back(new IgdtTextItem(0x5d, y + 6, 0, 0, kRowTextId + 2 * i, 2, 0, 0, 0, kRowTextColor + 2 * i,
                                     tag + 0x14));
    texts.push_back(new IgdtTextItem(0x193, y + 0x18, 0, 0, kRowTextId + 2 * i + 1, 3, 0, 0, 0,
                                     kRowTextColor + 2 * i + 1, tag + 0x15));
    texts[0]->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    texts[1]->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
    return new VStationListBtnCtrl(kRowX, y, kRowW, kRowH, tag, vis, tag + 1, vis + 2, tag + 0x10, tag + 0x13,
                                   vis + 1, pressed, normal, icons, texts, line, 0, tag);
}

} // namespace

// 0x0016eef4 VTunerStationListPage::CreateScrollbar
// Name is ours.
Scrollbar* VTunerStationListPage::CreateScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1001073, 0, 0x1001073, 0x1001073, 0, no_text, 0, 0);
    IgdtButton* down =
        new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1001074, 0, 0x1001074, 0x1001074, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x410000a4, 0, 0x410000a4, 0x1001075, 0, no_text,
                                      0, 0x410000a4);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42106a8b, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42106a8c, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42106a8d, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    IgdtButton* background =
        new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40102fbe, 0, AsBackground(track), no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40102fbd, 0x40102fbd, up, down, indicator, background, 0, 100, 6);
}

// 0x0016f310 VTunerStationListPage::VTunerStationListPage
VTunerStationListPage::VTunerStationListPage()
    : m_list_changed(0),
      m_list_shown(0),
      m_popup_above(0),
      m_flag717(0),
      mBackBtn(0),
      mBtnUpdate(0),
      mDynamicList(0),
      m_title(0),
      mNoStation(0),
      m_is_fm(1),
      m_fm_count(0),
      m_fm_index(0),
      m_fm_top_idx(0),
      m_am_count(0),
      m_am_index(0),
      m_am_top_idx(0),
      m_scroll_idx(0),
      m_prev_active(0),
      m_cur_count(0),
      m_no_station(0),
      m_push_pressed(0),
      m_push_held(0),
      m_refresh_am(0),
      m_refresh_fm(0),
      m_update_pressed(0),
      m_list_msgs(0),
      m_list_ready(-1) {
    memset(m_fm_list, 0, sizeof(m_fm_list));
    memset(m_am_list, 0, sizeof(m_am_list));
    memset(m_list_header, 0, sizeof(m_list_header));

    uint32_t tint = kTintDefault;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kTintTags[i], tint);
    }

    ControlCreator::CreateComposite(this, kScreen, 0x40102e1b, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateComposite(this, kScreen, 0x4010079c, 0, 0x3f, 800, 0x19b, 3);
    mBackBtn = ControlCreator::CreateButton(this, kScreen, 0x40102fbf, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (!mBackBtn) {
        LogNull("mBackBtn", "VTunerStationListPage", 0x10e);
    } else {
        connect(mBackBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    }
    ControlCreator::CreateComposite(this, kScreen, 0x40102fc5, 0, 0x3d, 800, 0xc, 1);
    mBtnUpdate = ControlCreator::CreateButton(this, kScreen, 0x40102fc6, 0x275, 1, 0x5a, 0x3d, 1);
    if (!mBtnUpdate) {
        LogNull("mBtnUpdate", "VTunerStationListPage", 0x11c);
    } else {
        connect(mBtnUpdate, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBtnUpdateClicked()));
    }
    m_title = new IgdtTextItem(0xda4);
    AddChild(m_title);

    // The focus frame every row moves to (IgdtButton slot 0x130).
    ItemBase* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40102fbb, kRowX, kRowY, kRowW, kRowH, 3);
    ItemContainer rows;
    for (int i = 0; i < kRowCount; ++i) rows.push_back(CreateRow(this, i));
    for (size_t i = 0; i < rows.size(); ++i) {
        IgdtButton* button = dynamic_cast<IgdtButton*>(rows[i]);
        if (button) button->SetCursor(cursor);
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        // STOCK-QUIRK: stock calls slot 0x148 on the dynamic_cast result
        // without a NULL check; every row is a VStationListBtnCtrl.
        static_cast<VStationListBtnCtrl*>(rows[i])->SetIconState(0);
    }

    Scrollbar* scrollbar = CreateScrollbar();
    AddChild(scrollbar);
    StaticList* pool = new StaticList(kRowX, kRowY, 0x2f4, 0x19b, rows, scrollbar, 0x40102e1c, 0x4010079c, 0x44, -3,
                                      true);
    mDynamicList = new DynamicList(pool, this, 0);
    if (!mDynamicList) {
        LogNull("mDynamicList", "VTunerStationListPage", 0x3cd);
    } else {
        connect(mDynamicList, SIGNAL(SigItemClicked(Item*, int32_t, int32_t)), this,
                SLOT(OnItemClicked(Item*, int32_t, int32_t)));
        connect(mDynamicList, SIGNAL(SigItemLongPress(Item*, int32_t)), this, SLOT(OnItemLongPress(Item*, int32_t)));
        connect(mDynamicList, SIGNAL(SigListPosChanged(int)), this, SLOT(OnListPosChanged()));
        AddChild(mDynamicList);
    }
    mNoStation = new IgdtTextItem(0xda3);
    AddChild(mNoStation);
    connect(&m_display_timer, SIGNAL(timeout()), this, SLOT(OnDisplayTimeout()));
    connect(&m_update_timer, SIGNAL(timeout()), this, SLOT(OnUpdateTunerDynamicList()));
    if (VAMFMProxy::Instance()->GetCurrBand() == 2) m_is_fm = 0;
}

// 0x0016b664 VTunerStationListPage::~VTunerStationListPage
VTunerStationListPage::~VTunerStationListPage() {}

void VTunerStationListPage::RestartDisplayTimer() {
    m_display_timer.start(kDisplayTimerMs);
}

void VTunerStationListPage::StopTimers() {
    if (m_display_timer.isActive()) m_display_timer.stop();
    if (m_update_timer.isActive()) m_update_timer.stop();
}

// 0x0016b774 VTunerStationListPage::Start
void VTunerStationListPage::Start() {
    VBasePage::Start();
    m_refresh_fm = 1;
    m_refresh_am = 1;
    usleep(50000);
    m_list_ready = 0;
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    RestartDisplayTimer();
    m_update_timer.start(kUpdateTimerMs);
    mDynamicList->CaptureCursor();
    mNoStation->SetText("", 0);
    hmi_wrapper_igdt_set_branch(kBranchNoStation, 1);
}

// Leaving the list ends the VIP's station-list mode: StationlistBack
// unless the tuner is in state 12 / 13; on the first stop only the flag is
// set.
// 0x0016b814 VTunerStationListPage::Stop
void VTunerStationListPage::Stop() {
    VBasePage::Stop();
    StopTimers();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    if (amfm->GetStationListFlag() == 0) {
        amfm->SetStationListFlag(1);
    } else if (amfm->GetTunerState() != 12 && amfm->GetTunerState() != 13) {
        amfm->OnStationlistBackOpera();
    }
    hmi_wrapper_igdt_remove_page(kScreen, 0);
    m_refresh_fm = 0;
    m_refresh_am = 0;
}

// 0x0016b8b4 VTunerStationListPage::Pause
void VTunerStationListPage::Pause() {
    VBasePage::Pause();
    m_popup_above = VPageManager::Instance()->IsPopupAboveTop() ? 1 : 0;
    m_refresh_am = 0;
    m_refresh_fm = 0;
}

// 0x0016d65c VTunerStationListPage::Resume
void VTunerStationListPage::Resume() {
    VBasePage::Resume();
    memset(m_list_header, 0, sizeof(m_list_header));
    m_update_pressed = 0;
    m_list_msgs = 0;
    if (!m_popup_above) RestartDisplayTimer();
    if (!m_update_timer.isActive()) m_update_timer.start(kUpdateTimerMs);
    mNoStation->SetText(m_is_fm ? kStrNoStationFm : kStrNoStationAm);
    hmi_wrapper_igdt_set_branch(kBranchNoStation, m_no_station != 0 ? 1 : 0);
    m_refresh_am = 1;
    m_refresh_fm = 1;
    if (!m_popup_above) UpdatStationList();
}

// Station-list messages of VAMFMProxy (group 0x6f, sub 0): 0x40 the list,
// 0x41 the list parameters.
// Stock 0x0016d5e8 (vtable slot 0x100; no decompile export).
void VTunerStationListPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgVmf || msg.grp != 0x6f || msg.sub != 0) return;
    const uint8_t item = msg.data[0];
    if (item == 0x40) {
        ++m_list_msgs;
        StationListMsgHandler(msg);
        if (m_list_ready == 0) m_list_ready = 1;
    } else if (item == 0x41) {
        ListParamMsgHandler(msg);
    }
}

// 0x0016ba24 VTunerStationListPage::FormatSelectedStation
// Name is ours.
void VTunerStationListPage::FormatSelectedStation(int32_t one_based_index) {
    if (one_based_index < 1 || one_based_index > kMaxStations) return;
    const uint8_t* base = m_is_fm ? m_fm_list : m_am_list;
    const uint8_t* rec = base + one_based_index * kStationRecSize;
    const uint16_t freq = (uint16_t)(rec[0] | (rec[1] << 8));
    char freq_buf[32];
    FormatStationFreq(freq, m_is_fm != 0, freq_buf, sizeof(freq_buf));
    char ps_buf[10];
    CopyStationPs(rec, ps_buf);
    m_selected_station.freq = freq_buf;
    m_selected_station.ps = ps_buf;
    m_selected_station.empty = m_cur_count == 0 ? 1 : 0;
    m_no_station = m_selected_station.empty;
    VTunerData::Instance()->SetStoreStation(&m_selected_station);
}

// 0x0016d160 VTunerStationListPage::StationListMsgHandler
void VTunerStationListPage::StationListMsgHandler(const DISPLAY_MSG& msg) {
    if (VAMFMProxy::Instance()->GetTunerState() == 9) {
        memset(m_list_header, 0, sizeof(m_list_header));
        m_list_msgs = 0;
        return;
    }
    const bool is_fm = (msg.data[1] == 1);
    const size_t body_len = msg.len > 4 ? (size_t)(msg.len - 4) : 0;
    uint8_t header[12];
    memset(header, 0, sizeof(header));
    const size_t hdr_copy = body_len < sizeof(header) ? body_len : sizeof(header);
    if (hdr_copy > 0) memcpy(header, msg.data + 2, hdr_copy);

    m_is_fm = is_fm ? 1 : 0;
    const int32_t active_idx = header[0];
    const int32_t total_count = header[1];
    if (is_fm) {
        m_fm_count = total_count;
        m_fm_index = active_idx;
    } else {
        m_am_count = total_count;
        m_am_index = active_idx;
    }
    m_cur_count = total_count;

    if (total_count == 0 && m_list_msgs >= 2) {
        // Chunk-2 sentinel carrying count 0 after chunk 1: restore saved header.
        // STOCK-QUIRK: stock writes m_fm_count / m_fm_index here for both bands.
        memcpy(header, m_list_header, sizeof(header));
        memset(m_list_header, 0, sizeof(m_list_header));
        m_fm_count = header[1];
        m_cur_count = header[1];
        m_fm_index = header[0];
        m_list_msgs = 0;
        m_list_changed = 0;
        UpdatStationList();
    } else {
        if (hdr_copy > 0) memcpy(m_list_header, msg.data + 2, hdr_copy);
        uint8_t* dst = is_fm ? m_fm_list : m_am_list;
        const int32_t count = is_fm ? m_fm_count : m_am_count;
        const uint8_t chunk = header[11];
        if (chunk == 1) {
            memset(dst, 0, kListBufSize);
            if (count >= 1 && count <= 35) {
                // DEVIATION: stock copies (count + 1) * 12 without clamping to
                // the received message length; ours clamps to body_len and buffer size.
                size_t want = (size_t)(count + 1) * kStationRecSize;
                if (want > body_len) want = body_len;
                if (want > kListBufSize) want = kListBufSize;
                if (want > 0) memcpy(dst, msg.data + 2, want);
                m_list_changed = 1;
            } else if (count >= 36) {
                size_t want = 0x1b0;
                if (want > body_len) want = body_len;
                if (want > 0) memcpy(dst, msg.data + 2, want);
            }
        } else if (chunk == 2 && count >= 36 && count <= kMaxStations) {
            const size_t avail = body_len > 12 ? (body_len - 12) : 0;
            size_t want = (size_t)(count - 35) * kStationRecSize;
            if (want > avail) want = avail;
            if (want > kListBufSize - 0x1b0) want = kListBufSize - 0x1b0;
            if (want > 0) memcpy(dst + 0x1b0, msg.data + 14, want);
            m_list_changed = 1;
        }
        UpdatStationList();
    }

    if (m_cur_count > 0) {
        if (m_list_changed != 0) hmi_wrapper_igdt_set_branch(kBranchNoStation, 0);
        m_no_station = 0;
        return;
    }
    m_no_station = 1;
    if (!mNoStation) {
        LogNull("mNoStation", "StationListMsgHandler", m_is_fm ? 0x612 : 0x61b);
    } else {
        mNoStation->SetText(m_is_fm ? kStrNoStationFm : kStrNoStationAm);
    }
    hmi_wrapper_igdt_set_branch(kBranchNoStation, 1);
    memset(m_list_header, 0, sizeof(m_list_header));
    m_list_msgs = 0;
}

// 0x0016d5ac VTunerStationListPage::ListParamMsgHandler
// Name is ours.
void VTunerStationListPage::ListParamMsgHandler(const DISPLAY_MSG& msg) {
    if (VAMFMProxy::Instance()->GetCurrBand() == 2) {
        m_am_index = msg.data[1];
    } else {
        m_fm_index = msg.data[1];
    }
    m_list_changed = 1;
    UpdatStationList();
}

// 0x0016d754 VTunerStationListPage::IsListDataReady
bool VTunerStationListPage::IsListDataReady() {
    if (!mDynamicList) {
        LogNull("mDynamicList", "IsListDataReady", 0x7a8);
    } else if (mDynamicList->IsUpdating()) {
        return false;
    }
    return m_list_ready == 1;
}

// Raw touch: a release while the long-press menu (0xfd) has an entry ends
// the cursor; the page takes raw touches while active, or in the stack
// with no popup over it (releases always).
// 0x0016b8e4 VTunerStationListPage::TouchScreenEvent
void VTunerStationListPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (type == 5 && VPageManager::Instance()->HasScreenEntry(kScrStationListOption) && !m_push_held) {
        if (!mDynamicList) {
            LogNull("mDynamicList", "TouchScreenEvent", 0x4ee);
        } else {
            mDynamicList->ClearCursor();
        }
    }
    if (!IsActive()) {
        const bool reachable = VPageManager::Instance()->IsScreenInStack((uint8_t)GetScreenId()) &&
                               VDisplayProxy::Instance()->IsPopupStackClear();
        if (!reachable && type != 5) return;
    }
    ComplexControl::TouchScreenHandler(x, y, type);
}

bool VTunerStationListPage::KnobPermitted() const {
    if (IsActive()) return true;
    return VPageManager::Instance()->IsScreenInStack(kScreen) && VDisplayProxy::Instance()->IsPopupStackClear();
}

// Stock 0x0016ca44 (vtable slot 0x10c; no decompile export).
void VTunerStationListPage::RREUpHandler() {
    if (!KnobPermitted()) return;
    RestartDisplayTimer();
    mDynamicList->RREUpHandler();
}

// Stock 0x0016caa8 (vtable slot 0x110; no decompile export).
void VTunerStationListPage::RREDnHandler() {
    if (!KnobPermitted()) return;
    RestartDisplayTimer();
    mDynamicList->RREDnHandler();
}

// Stock 0x0016cb0c (vtable slot 0x114; no decompile export).
void VTunerStationListPage::RREPushHandler(int state) {
    m_push_pressed = (state == 3 || state == 5) ? 1 : 0;
    if (!KnobPermitted()) return;
    RestartDisplayTimer();
    mDynamicList->RREPushHandler(state);
}

// Stock 0x0016ebc0 (ListDataSource slot 4 through the thunk 0x0016ebb8;
// no decompile export): the row count of the list shown.
int32_t VTunerStationListPage::GetItemCount() {
    return m_is_fm ? m_fm_count : m_am_count;
}

// 0x0016d958 VTunerStationListPage::BindDataToItem
void VTunerStationListPage::BindDataToItem(int32_t index, Item* item) {
    if (!mDynamicList) {
        LogNull("mDynamicList", "BindDataToItem", 0x817);
        return;
    }
    VStationListBtnCtrl* row = dynamic_cast<VStationListBtnCtrl*>(item);
    if (!row) {
        LogNull("pTemp", "BindDataToItem", 0x81f);
        return;
    }
    if (index < 0 || index >= kMaxStations) return;

    const bool is_fm = (m_is_fm != 0);
    const uint8_t* base = is_fm ? m_fm_list : m_am_list;
    const uint8_t* rec = base + (index + 1) * kStationRecSize;
    const int32_t active_idx = is_fm ? m_fm_index : m_am_index;

    row->SetSecondIconIndex(rec[2] == 1 ? 0 : -1);
    if (index + 1 == active_idx) {
        row->SetFirstIConIndex(0);
        mDynamicList->SetActivedItem(index);
    } else {
        row->SetFirstIConIndex(-1);
    }

    char ps_buf[10];
    CopyStationPs(rec, ps_buf);
    const uint16_t freq = (uint16_t)(rec[0] | (rec[1] << 8));
    char freq_buf[32];
    FormatStationFreq(freq, is_fm, freq_buf, sizeof(freq_buf));

    IgdtTextItem* t0 = row->GetTextItem(0);
    IgdtTextItem* t1 = row->GetTextItem(1);
    const bool has_ps = (ps_buf[0] != '\0');
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        if (has_ps) {
            if (t0) t0->SetText(ps_buf, 0);
            if (t1) t1->SetText(freq_buf, 0);
            return;
        }
    } else if (has_ps && is_fm) {
        if (t0) t0->SetText(freq_buf, 0);
        if (t1) t1->SetText(ps_buf, 0);
        return;
    }
    if (t0) t0->SetText(freq_buf, 0);
    if (t1) t1->SetText("", 0);
}

// 0x0016ebd4 VTunerStationListPage::OnItemClicked
void VTunerStationListPage::OnItemClicked(Item* item, int32_t index, int32_t type) {
    (void)item;
    if (type != 0) return;
    VAMFMProxy::Instance()->OnStationListParamOpera((uint8_t)(index + 1));
    RestartDisplayTimer();
}

// 0x0016ec10 VTunerStationListPage::OnItemLongPress
void VTunerStationListPage::OnItemLongPress(Item* item, int32_t index) {
    (void)item;
    const uint8_t idx = (uint8_t)(index + 1);
    FormatSelectedStation(index + 1);
    VAMFMProxy::Instance()->SetStorePresetBand(idx);
    VAMFMProxy::Instance()->OnStationListParamOpera(idx);
    StopTimers();
    m_push_held = m_push_pressed;
    VDisplayProxy::Instance()->PushPage(kScrStationListOption);
}

// 0x0016ec7c VTunerStationListPage::OnBtnBackClicked
void VTunerStationListPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0016ec90 VTunerStationListPage::OnBtnUpdateClicked
void VTunerStationListPage::OnBtnUpdateClicked() {
    if (m_update_pressed != 0 || !IsActive()) return;
    m_update_pressed = 1;
    if (m_display_timer.isActive()) m_display_timer.stop();
    VDisplayProxy::Instance()->PushPage(kScrStationUpdate);
    VAMFMProxy::Instance()->OnStationListOpera();
    mDynamicList->ClearCursor();
}

// 0x0016ecfc VTunerStationListPage::OnDisplayTimeout
void VTunerStationListPage::OnDisplayTimeout() {
    StopTimers();
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x0016ed44 VTunerStationListPage::OnListPosChanged
void VTunerStationListPage::OnListPosChanged() {
    RestartDisplayTimer();
}

// The 32 ms refresh: the title follows the current band; new station data
// scrolls the list once so the active station sits on the second row.
// 0x0016ed58 VTunerStationListPage::OnUpdateTunerDynamicList
void VTunerStationListPage::OnUpdateTunerDynamicList() {
    if (VAMFMProxy::Instance()->GetCurrBand() == kCurrBandFm) {
        VTunerData::Instance()->SetStationListFm(1);
        m_title->SetText(kStrTitleFm);
    } else {
        VTunerData::Instance()->SetStationListFm(0);
        m_title->SetText(kStrTitleAm);
    }
    if (!m_list_changed) return;
    m_list_changed = 0;
    if (m_list_shown) return;
    StaticList* list = mDynamicList->GetStaticList();
    if (!list) {
        LogNull("pStList", "OnUpdateTunerDynamicList", 0x945);
    } else {
        const int32_t n = list->GetDisplayedItemCount();
        if (n > 6 && mDynamicList->GetActivedItem() != 0 && mDynamicList->GetActivedItem() < n - 4 &&
            mDynamicList->GetActivedItem() > 0) {
            mDynamicList->ScrollToItem(mDynamicList->GetActivedItem() - 1);
        }
    }
    m_list_shown = 1;
}

// 0x0016cb90 VTunerStationListPage::refresh_screen
void VTunerStationListPage::refresh_screen() {}

// 0x0016cd44 VTunerStationListPage::UpdatStationList
void VTunerStationListPage::UpdatStationList() {
    if (!mDynamicList || !mDynamicList->GetStaticList()) return;
    if (m_flag717 != 0) {
        m_flag717 = 0;
        UpdateActiveItem();
        if (m_scroll_idx > 0) mDynamicList->ScrollToItem(m_scroll_idx - 1);
        return;
    }
    const bool is_fm = (m_is_fm != 0);
    if (!VPageManager::Instance()->HasScreenEntry(kScrStationUpdate)) {
        if ((is_fm && m_refresh_fm == 0) || (!is_fm && m_refresh_am == 0)) {
            mDynamicList->UpdateList();
            return;
        }
    }
    if (is_fm) {
        m_refresh_fm = 0;
    } else {
        m_refresh_am = 0;
    }
    const int32_t count = is_fm ? m_fm_count : m_am_count;
    const int32_t active = is_fm ? m_fm_index : m_am_index;
    int32_t& top_idx = is_fm ? m_fm_top_idx : m_am_top_idx;
    if (count < 7) {
        top_idx = 1;
    } else if (active < 2) {
        top_idx = active;
    } else {
        const int32_t cand = active - 1;
        top_idx = (cand >= count - 4) ? (count - 5) : cand;
    }
    mDynamicList->UpdateList();
    if (top_idx > 0) mDynamicList->ScrollToItem(top_idx - 1);
    StaticList* list = mDynamicList->GetStaticList();
    if (!list) {
        LogNull("pStList", "UpdatStationList", is_fm ? 0x727 : 0x75c);
        return;
    }
    const int32_t displayed = list->GetDisplayedItemCount();
    for (int32_t i = 0; i < displayed; ++i) {
        StaticList* cur = mDynamicList->GetStaticList();
        ItemBase* raw = cur ? cur->GetItem(i) : 0;
        IgdtButton* btn = dynamic_cast<IgdtButton*>(raw);
        if (!btn) {
            LogNull("pBtn", "UpdatStationList", is_fm ? 0x72c : 0x762);
        } else {
            btn->SetState(0);
        }
    }
}

// 0x0016cb94 VTunerStationListPage::UpdateActiveItem
void VTunerStationListPage::UpdateActiveItem() {
    const int32_t cur_active = mDynamicList->GetActivedItem();
    if (!mDynamicList->GetStaticList()) {
        LogNull("pStList", "UpdateActiveItem", 0x787);
        return;
    }
    Item* prev_item = mDynamicList->GetDataItem(m_prev_active);
    VStationListBtnCtrl* prev_btn = dynamic_cast<VStationListBtnCtrl*>(prev_item);
    if (!prev_btn) {
        LogNull("pBtn", "UpdateActiveItem", 0x790);
    } else {
        prev_btn->SetFirstIConIndex(-1);
    }
    Item* cur_item = mDynamicList->GetDataItem(cur_active);
    VStationListBtnCtrl* cur_btn = dynamic_cast<VStationListBtnCtrl*>(cur_item);
    if (!cur_btn) {
        LogNull("pBtn", "UpdateActiveItem", 0x79b);
        return;
    }
    cur_btn->SetFirstIConIndex(0);
}

// Knob and push go to the list page's cursor; RADIO closes the page.
// 0x0016b56c VTunerStationListPage::IgdtKeyHandler
unsigned VTunerStationListPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    if (key == kKeyTuneUp) {
        VTunerStationListPage* page = dynamic_cast<VTunerStationListPage*>(VPageManager::Instance()->FindPage(kScreen));
        if (page) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(kKeyTuneUp) ? 1 : 0;
    }
    if (key == kKeyTuneDown) {
        VTunerStationListPage* page = dynamic_cast<VTunerStationListPage*>(VPageManager::Instance()->FindPage(kScreen));
        if (page) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(kKeyTuneDown) ? 1 : 0;
    }
    if (key == kKeyTunePush) {
        VTunerStationListPage* page = dynamic_cast<VTunerStationListPage*>(VPageManager::Instance()->FindPage(kScreen));
        if (page) page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(kKeyTunePush) ? 1 : 0;
    }
    if (key == kKeyRadio && (state == 4 || state == 6 || state == 8)) {
        VDisplayProxy::Instance()->RemovePage(kScreen);
    }
    return 0;
}
