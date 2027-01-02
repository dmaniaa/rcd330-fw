// File name is ours; stock name unknown.
// Host tests for the notify filter chain (control_logic/mode): VBaseFilter
// routing, VPowerNotifyFilter, VIPCLNotifyFilter with its VHMIKey state
// machine, and VDisplayCmdFilter. Proxies, VPageManager and VControlTask are
// replaced by MockActions (IFilterActions).
#include "control_logic/mode/amfm/vamfmnotifyfilter.h"
#include "control_logic/mode/amfm_filter_msg.h"
#include "control_logic/mode/audio/vaudiocmdfilter.h"
#include "control_logic/mode/camera/vcameranotifyfilter.h"
#include "control_logic/mode/display/vdisplaycmdfilter.h"
#include "control_logic/mode/ifilteractions.h"
#include "control_logic/mode/ipcl/vhmikey.h"
#include "control_logic/mode/ipcl/vipclnotifyfilter.h"
#include "control_logic/mode/media/vmedianotifyfilter.h"
#include "control_logic/mode/power/vpowernotifyfilter.h"
#include "control_logic/mode/vbasefilter.h"
#include "control_logic/mode/vprehandlefilter.h"
#include "control_logic/subsystem/display/pop_page_table.h"
#include "control_logic/subsystem/media/media_proxy_state.h"
#include "tests/test_runner.h"

#include <string.h>

#include <vector>

struct MockActions : public IFilterActions {
    std::vector<int> main_pages;
    std::vector<int> inserted_pages;
    std::vector<int> shown_pops;
    std::vector<int> closed_pops;
    std::vector<int> force_screens;
    std::vector<int> audio_modes;
    std::vector<int> key_events;  // (key << 8) | state
    std::vector<int> bap_keys;    // (key << 8) | state
    std::vector<int> key_timer;   // ms for start, -1 for stop
    int tuner_queries;
    int scan_stops;
    int beeps;
    int hmi_on_notifies;
    int backlight_updates;
    int cur_display_page;
    int top_pop_page;
    bool igdt_shown;
    int cur_screen;
    int base_screen;
    std::vector<int> shown_screens;
    std::vector<int> stacked_screens;
    int audio_mode;
    int tuner_band;
    int tuner_state;
    int prev_tuner_state;
    bool hmi_on;
    bool temp_protect;
    int aux_mode;
    int region_mode;
    int app_device_type;
    bool browse_play_timer;
    int media_flags;
    int media_state;
    int mirrorlink_state;
    int active_key;
    bool multi_permit;
    // Phase 3b media state.
    std::vector<int> force_closed_pops;
    std::vector<int> reset_pop_timers;
    std::vector<int> target_channels;
    std::vector<int> actual_channels;
    std::vector<int> cleared_media;     // clearMediaData modes
    std::vector<int> no_media_switches; // SwitchToNoMediaMode channels
    std::vector<int> screen_entries;    // HasScreenEntry
    std::vector<int> covered_screens;   // IsScreenCovered
    std::vector<int> removed_main_pages;
    std::vector<int> removed_audio_modes;
    int pop_state[0xb4];
    int prev_audio_mode;
    int secondary_channel;
    int actual_channel;
    int power_state;
    int platform_type;
    int car_page_flag;
    int car_page_state;
    bool remote_wake;
    int sd_slot_status;
    int disc_status;
    int key_wake_sets;
    int sub_mode;
    int carplay_state;
    uint32_t mount_popup_device;
    int mount_device;
    uint8_t error_type[4];
    uint8_t device_ready[4];
    int error_code;
    uint8_t iap_active;
    uint8_t bt_connected;
    int bt_call_count;
    int bt_call_state[2];
    bool bt_voice_dial;
    int bt_voice_dial_stops;
    int bt_audio_completions_cleared;
    int phone_key_actions;
    bool track_audio_mode;  // SetAudioMode also updates audio_mode
    int ops_popup_mode;
    bool ops_rvc_flag;
    int app_session_state;
    int rvc_on_notifies;
    int rvc_off_notifies;
    int backlight_camera_checks;
    bool popup_consumed_key;
    int remove_highest_calls;
    bool eng_mode_enabled;
    bool safecode_locked;
    int service_prepares;
    int service_finishes;
    std::vector<int> closed_screens;

    MockActions()
        : tuner_queries(0), scan_stops(0), beeps(0), hmi_on_notifies(0), backlight_updates(0), cur_display_page(0),
          top_pop_page(0xb4), igdt_shown(true), cur_screen(0xf9), base_screen(0xf9), audio_mode(1), tuner_band(1),
          tuner_state(0), prev_tuner_state(0), hmi_on(true), temp_protect(false), aux_mode(0), region_mode(2),
          app_device_type(0), browse_play_timer(false), media_flags(0), media_state(0), mirrorlink_state(0), active_key(0xffff),
          multi_permit(true), prev_audio_mode(0), secondary_channel(0), actual_channel(0), power_state(3),
          platform_type(1), car_page_flag(0), car_page_state(0), remote_wake(false), sd_slot_status(1), disc_status(0), key_wake_sets(0), sub_mode(0),
          carplay_state(0), mount_popup_device(0), mount_device(0xff), error_code(0), iap_active(0),
          bt_connected(0), bt_call_count(0), bt_voice_dial(false), bt_voice_dial_stops(0),
          bt_audio_completions_cleared(0), phone_key_actions(0), track_audio_mode(false),
          ops_popup_mode(0), ops_rvc_flag(false), app_session_state(0),
          rvc_on_notifies(0), rvc_off_notifies(0), backlight_camera_checks(0),
          popup_consumed_key(false), remove_highest_calls(0),
          eng_mode_enabled(true), safecode_locked(false),
          service_prepares(0), service_finishes(0) {
        memset(pop_state, 0, sizeof(pop_state));
        memset(error_type, 0, sizeof(error_type));
        memset(device_ready, 0, sizeof(device_ready));
        memset(bt_call_state, 0, sizeof(bt_call_state));
    }

    MediaChannelContext ChannelCtx() const {
        MediaChannelContext c;
        c.sd_slot_status = static_cast<uint8_t>(sd_slot_status);
        c.iap_active = iap_active;
        c.bt_a2dp_connected = bt_connected;
        c.error_type = error_type;
        return c;
    }

    static bool Has(const std::vector<int>& v, int x) {
        for (size_t i = 0; i < v.size(); ++i) {
            if (v[i] == x) return true;
        }
        return false;
    }

    void SetMainPage(int audio_src, int force) { main_pages.push_back((audio_src << 8) | force); }
    void InsertPage(int page_id) { inserted_pages.push_back(page_id); }
    void ShowPopPage(uint8_t pop_id) {
        shown_pops.push_back(pop_id);
        top_pop_page = pop_id;
        if (pop_id < 0xb4) pop_state[pop_id] = 1;
    }
    void ClosePopPage(uint8_t pop_id) {
        closed_pops.push_back(pop_id);
        if (top_pop_page == pop_id) top_pop_page = 0xb4;
        if (pop_id < 0xb4) pop_state[pop_id] = 2;
    }
    int GetPopPageState(uint8_t pop_id) const { return pop_id < 0xb4 ? pop_state[pop_id] : 0; }
    void ForceClosePopPage(uint8_t pop_id) {
        force_closed_pops.push_back(pop_id);
        if (pop_id < 0xb4) pop_state[pop_id] = 2;
    }
    void ResetPopTimer(uint8_t pop_id) { reset_pop_timers.push_back(pop_id); }
    bool HasScreenEntry(uint8_t scr) const { return Has(screen_entries, scr); }
    bool IsScreenCovered(uint8_t scr) const { return Has(covered_screens, scr); }
    void RemoveMainPage(int src) { removed_main_pages.push_back(src); }
    bool GetPopupConsumedKey() const { return popup_consumed_key; }
    void SetPopupConsumedKey(bool consumed) { popup_consumed_key = consumed; }
    void RemoveHighestPage() { ++remove_highest_calls; }
    bool IsEngineeringModeEnabled() const { return eng_mode_enabled; }
    bool IsSafeCodeLocked() const { return safecode_locked; }
    void PrepareServiceModeEntry() { ++service_prepares; }
    void FinishServiceModeEntry() { ++service_finishes; }
    void CloseScreen(uint8_t scr_id) { closed_screens.push_back(scr_id); }
    void RemoveAudioMode(int mode) { removed_audio_modes.push_back(mode); }
    int GetCarPageFlag() const { return car_page_flag; }
    int GetCarPageState() const { return car_page_state; }
    int GetPrevAudioMode() const { return prev_audio_mode; }
    int GetSecondaryAudioChannel() const { return secondary_channel; }
    int GetActualAudioChannel() const { return actual_channel; }
    void SetActualAudioChannel(int ch) { actual_channels.push_back(ch); }
    void SetTargetAudioChannel(int ch) { target_channels.push_back(ch); }
    bool IsMediaDeviceAvailable(int index) const {
        switch (index) {
        case 0: return (media_flags & 1) != 0;
        case 1: return (media_flags & 8) != 0;
        case 2: return (media_flags & 2) != 0;
        case 3: return (media_flags & 4) != 0;
        default: return false;
        }
    }
    int GetPowerState() const { return power_state; }
    int GetPlatformType() const { return platform_type; }
    bool GetRemoteWakeFlag() const { return remote_wake; }
    int GetSdSlotStatus() const { return sd_slot_status; }
    int GetDiscStatus() const { return disc_status; }
    void SetKeyWakeFlag() { ++key_wake_sets; }
    int GetAppConnectSubMode() const { return sub_mode; }
    void GetAppleDeviceStatus(uint8_t* a, uint8_t* b, uint8_t* c) const { *a = 0; *b = 0; *c = 0; }
    int GetAppConnectSessionState() const { return 0; }
    int GetCarPlayState() const { return carplay_state; }
    void ClearMediaData(int mode) { cleared_media.push_back(mode); }
    uint32_t GetMountPopupDevice() const { return mount_popup_device; }
    void SetMountPopupDevice(uint32_t dev) { mount_popup_device = dev; }
    int GetMountDevice() const { return mount_device; }
    void SetMediaErrorType(uint8_t device, uint8_t type) { if (device < 4) error_type[device] = type; }
    int GetMediaErrorType(uint8_t device) const { return device < 4 ? error_type[device] : 0; }
    void SetMediaDeviceReady(uint8_t device) { if (device < 4) device_ready[device] = 1; }
    void SetMediaErrorCode(uint8_t code) { error_code = code; }
    uint8_t GetFirstMediaChannel(uint8_t mask) const { return MediaFirstAvailableChannel(mask, ChannelCtx()); }
    bool IsMediaChannelAvailable(uint8_t ch, uint8_t mask) const { return MediaChannelAvailable(ch, mask, ChannelCtx()); }
    uint8_t GetNextMediaChannel(uint8_t ch, uint8_t mask) const { return MediaNextChannel(ch, mask, ChannelCtx()); }
    bool MediaChannelHasError(uint8_t ch) const { return MediaChannelErrorSet(ch, error_type); }
    int GetTopPopPage() const { return top_pop_page; }
    void ForceShowScreen(uint8_t scr_id) { force_screens.push_back(scr_id); }
    void NotifyHmiOn() { ++hmi_on_notifies; }
    int GetMainPage() const { return base_screen == 0x63 ? 4 : 1; }
    int GetCurDisplayPage() const { return cur_display_page; }
    bool IsIgdtShown() const { return igdt_shown; }
    void UpdateBacklight() { ++backlight_updates; }
    int GetCurrentScreen() const { return cur_screen; }
    int GetBaseScreen() const { return base_screen; }
    bool IsScreenShown(uint8_t scr) const { return Has(shown_screens, scr); }
    bool IsScreenInStack(uint8_t scr) const { return Has(stacked_screens, scr); }
    int GetAudioMode() const { return audio_mode; }
    void SetAudioMode(int mode) {
        audio_modes.push_back(mode);
        if (track_audio_mode) audio_mode = mode;
    }
    void SwitchToNoMediaMode(uint8_t channel) { no_media_switches.push_back(channel); }
    void QueryTunerInfo() { ++tuner_queries; }
    int GetTunerBand() const { return tuner_band; }
    int GetTunerState() const { return tuner_state; }
    int GetPrevTunerState() const { return prev_tuner_state; }
    void TunerScanStop() { ++scan_stops; }
    void PlayKeyBeep() { ++beeps; }
    bool IsHMIOn() const { return hmi_on; }
    bool IsTempProtect() const { return temp_protect; }
    int GetAuxMode() const { return aux_mode; }
    int GetRegionMode() const { return region_mode; }
    int GetAppDeviceType() const { return app_device_type; }
    bool IsBrowsePlayModeTimerActive() const { return browse_play_timer; }
    int GetMediaDeviceFlags() const { return media_flags; }
    int GetMediaDeviceState() const { return media_state; }
    int GetBtA2dpConnectState() const { return bt_connected; }
    int GetBtCallCount() const { return bt_call_count; }
    int GetBtCallState(uint8_t index) const { return bt_call_state[index]; }
    bool IsBtVoiceDialActive() const { return bt_voice_dial; }
    void DeactivateBtVoiceDial() { ++bt_voice_dial_stops; }
    void ResetBtAudioCmdComplete() { ++bt_audio_completions_cleared; }
    void HandlePhoneKey() { ++phone_key_actions; }
    bool IsCurrentMediaSource(uint8_t device) const {
        return (audio_mode == 3 && device == 0) || (audio_mode == 5 && device == 1) ||
               (audio_mode == 6 && device == 3) || (audio_mode == 7 && device == 2);
    }
    int GetMirrorLinkState() const { return mirrorlink_state; }
    void StartKeyTimer(int ms) { key_timer.push_back(ms); }
    void StopKeyTimer() { key_timer.push_back(-1); }
    int GetActiveKeyCode() const { return active_key; }
    bool IsMultiHardkeyPermit() const { return multi_permit; }
    void NotifyDisplayKey(uint8_t key, uint8_t state) { key_events.push_back((key << 8) | state); }
    void NotifyBapKey(uint8_t key, uint8_t state) { bap_keys.push_back((key << 8) | state); }
    int GetOpsPopupMode() const { return ops_popup_mode; }
    bool GetOpsRvcFlag() const { return ops_rvc_flag; }
    void SetRvcOnNotify() { ++rvc_on_notifies; }
    void SetRvcOffNotify() { ++rvc_off_notifies; }
    void CheckBacklightAfterCamera() { ++backlight_camera_checks; }
};

static FILTER_MSG MakeMsg(uint8_t valid, uint32_t type, uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3);

static FILTER_MSG MediaNotify(uint8_t kind, uint8_t dev, uint8_t arg) {
    return MakeMsg(kFilterNotify, 3, 7, kind, dev, arg);
}

// VMediaNotifyFilter: HandleMediaMount (0x0004432c, kind 10), HandleMediaDevice
// (0x00044854, kind 1), HandleMediaReDevice (0x000445f8, kind 8).
static void test_media_mount_and_remove_lifecycle() {
    MockActions act;
    act.region_mode = 0;
    act.audio_mode = 1;
    act.power_state = 3;
    VMediaNotifyFilter media(&act);

    // USB mount started: popup 0x5f, backlight, mount popup device 1. The
    // notification itself is consumed (stock returns a zeroed message).
    FILTER_MSG out = media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x5f);
    CHECK_EQ(act.backlight_updates, 1);
    CHECK_EQ(act.mount_popup_device, 1u);
    CHECK_EQ(out.valid, kFilterInvalid);
    CHECK_EQ(out.type, 0u);

    // Mount popup devices: CD 2, USB 1, SD 3, iPod 4.
    media.HandleMsg(MediaNotify(10, 2, 1));
    CHECK_EQ(act.mount_popup_device, 3u);
    media.HandleMsg(MediaNotify(10, 3, 1));
    CHECK_EQ(act.mount_popup_device, 4u);
    media.HandleMsg(MediaNotify(10, 0, 1));
    CHECK_EQ(act.mount_popup_device, 2u);

    // A failed mount of the device the popup waits for closes it.
    act.mount_popup_device = 1;
    act.closed_pops.clear();
    media.HandleMsg(MediaNotify(10, 1, 0));
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x5f);
    media.HandleMsg(MediaNotify(10, 2, 0));  // not the waiting device
    CHECK_EQ(act.closed_pops.size(), 1u);

    // Device ready (0x16): closes 0x5f, marks USB ready and asks the audio
    // command filter to build the USB source (CTRL_CMD_SOURCE_BUILD {1, 4}).
    act.mount_popup_device = 1;
    act.error_type[1] = 3;
    act.closed_pops.clear();
    out = media.HandleMsg(MediaNotify(1, 1, 0));
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x5f);
    CHECK_EQ(act.mount_popup_device, 0u);
    CHECK_EQ(act.device_ready[1], 1);
    CHECK_EQ(act.error_type[1], 0);
    CHECK_EQ(out.valid, kFilterCmd);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 1);
    CHECK_EQ(out.para[1], 4);
    CHECK_EQ(out.para[2], 1);

    // SD ready builds source 5 (audio channel 7), not 5.
    act.mount_popup_device = 3;
    out = media.HandleMsg(MediaNotify(1, 2, 0));
    CHECK_EQ(out.valid, kFilterCmd);
    CHECK_EQ(out.para[0], 1);
    CHECK_EQ(out.para[1], 5);
    CHECK_EQ(act.device_ready[2], 1);

    // Ready for a device nobody waits for: nothing to build.
    act.mount_popup_device = 0;
    out = media.HandleMsg(MediaNotify(1, 1, 0));
    CHECK_EQ(out.valid, kFilterNotify);

    // Mount of the device that already plays: no popup.
    act.audio_mode = 5;
    act.shown_pops.clear();
    media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK(act.shown_pops.empty());

    // Removing the active USB stick: popups 0x17 and 0x5f are force-closed,
    // the error is cleared and the audio command filter removes source 4.
    act.mount_device = 1;
    act.mount_popup_device = 1;
    act.pop_state[0x17] = 1;
    act.error_type[1] = 2;
    out = media.HandleMsg(MediaNotify(8, 1, 0));
    CHECK_EQ(act.force_closed_pops.size(), 2u);
    CHECK_EQ(act.force_closed_pops[0], 0x17);
    CHECK_EQ(act.force_closed_pops[1], 0x5f);
    CHECK_EQ(act.mount_popup_device, 0u);
    CHECK_EQ(act.error_type[1], 0);
    CHECK_EQ(out.valid, kFilterCmd);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 4);
    CHECK_EQ(out.para[1], 4);
    CHECK_EQ(out.para[2], 1);
    // Source codes: CD 3, SD 5, iPod 6.
    CHECK_EQ(media.HandleMsg(MediaNotify(8, 0, 0)).para[1], 3);
    CHECK_EQ(media.HandleMsg(MediaNotify(8, 2, 0)).para[1], 5);
    CHECK_EQ(media.HandleMsg(MediaNotify(8, 3, 0)).para[1], 6);

    // Under No-Media there is nothing to remove: the notification passes.
    act.audio_mode = 0x10;
    out = media.HandleMsg(MediaNotify(8, 1, 0));
    CHECK_EQ(out.valid, kFilterNotify);
    CHECK_EQ(out.para[0], 7);

    // Chain (region 2): unmounting the active source changes the source
    // exactly once (one SwitchToNoMediaMode, no extra page or audio-mode
    // call). Other regions: test_audio_cmd_filter_remove_source.
    MockActions chain_act;
    chain_act.region_mode = 2;
    chain_act.audio_mode = 5;
    VMediaNotifyFilter n(&chain_act);
    VPrehandleFilter pre(&chain_act);
    VAudioCmdFilter audio(&chain_act);
    VDisplayCmdFilter display(&chain_act);
    n.AddNextFilter(&pre);
    pre.AddNextFilter(&audio);
    pre.AddNextFilter(&display);
    n.DispatchMsg(MediaNotify(8, 1, 0));
    CHECK_EQ(chain_act.no_media_switches.size(), 1u);
    CHECK_EQ(chain_act.no_media_switches[0], 5);
    CHECK(chain_act.main_pages.empty());
    CHECK(chain_act.audio_modes.empty());
    CHECK(chain_act.inserted_pages.empty());
}

// VMediaNotifyFilter::HandleMediaError (0x0004535c, kind 7 from 0x1a).
static void test_media_error_popups() {
    MockActions act;
    act.region_mode = 0;
    act.audio_mode = 5;
    VMediaNotifyFilter media(&act);

    // USB error 3 while USB plays: popup 0x6e, error code 4, the mount popup
    // closes and the USB source is removed ({4, 4}).
    act.mount_popup_device = 1;
    FILTER_MSG out = media.HandleMsg(MediaNotify(7, 1, 3));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x6e);
    CHECK_EQ(act.error_code, 4);
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x5f);
    CHECK_EQ(act.mount_popup_device, 0u);
    CHECK_EQ(out.valid, kFilterCmd);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 4);
    CHECK_EQ(out.para[1], 4);
    CHECK_EQ(out.para[3], 3);

    // SD error 2 while USB plays: popup 0x95, code 11, nothing removed.
    out = media.HandleMsg(MediaNotify(7, 2, 2));
    CHECK_EQ(act.shown_pops.back(), 0x95);
    CHECK_EQ(act.error_code, 11);
    CHECK_EQ(out.valid, kFilterNotify);

    // CD: other errors show 0x96 (code 1), 3 shows 0x6e (code 2).
    media.HandleMsg(MediaNotify(7, 0, 1));
    CHECK_EQ(act.shown_pops.back(), 0x96);
    CHECK_EQ(act.error_code, 1);
    media.HandleMsg(MediaNotify(7, 0, 3));
    CHECK_EQ(act.shown_pops.back(), 0x6e);
    CHECK_EQ(act.error_code, 2);

    // iPod: 3 -> 0x17 (code 8), 2 -> 0x95 (code 12), others -> 0x18 (code 7).
    media.HandleMsg(MediaNotify(7, 3, 3));
    CHECK_EQ(act.shown_pops.back(), 0x17);
    CHECK_EQ(act.error_code, 8);
    media.HandleMsg(MediaNotify(7, 3, 2));
    CHECK_EQ(act.shown_pops.back(), 0x95);
    CHECK_EQ(act.error_code, 12);
    media.HandleMsg(MediaNotify(7, 3, 4));
    CHECK_EQ(act.shown_pops.back(), 0x18);
    CHECK_EQ(act.error_code, 7);

    // Error 0 is no error.
    const size_t shown = act.shown_pops.size();
    out = media.HandleMsg(MediaNotify(7, 1, 0));
    CHECK_EQ(act.shown_pops.size(), shown);
    CHECK_EQ(out.valid, kFilterNotify);
}

static FILTER_MSG MakeMsg(uint8_t valid, uint32_t type, uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3) {
    FILTER_MSG m;
    m.Reset();
    m.valid = valid;
    m.type = type;
    m.para[0] = p0;
    m.para[1] = p1;
    m.para[2] = p2;
    m.para[3] = p3;
    return m;
}

// Records every message it sees; returns it unchanged (base pass-through).
class RecordingFilter : public VBaseFilter {
public:
    RecordingFilter() : VBaseFilter(0) {}
    std::vector<FILTER_MSG> seen;
    virtual FILTER_MSG HandleMsg(const FILTER_MSG& msg) {
        seen.push_back(msg);
        return VBaseFilter::HandleMsg(msg);
    }
};

static void test_filter_chain_dedup() {
    VBaseFilter a(0), b(0);
    CHECK(a.AddNextFilter(&b));
    CHECK(!a.AddNextFilter(&b));  // duplicate rejected like 0x00039780
    CHECK(!a.AddNextFilter(0));
    CHECK_EQ(a.NextCount(), 1u);
}

static void test_dispatch_stops_on_invalid_and_forwards_result() {
    RecordingFilter head, tail;
    CHECK(head.AddNextFilter(&tail));

    // type 0 is rejected by HandleMsg (valid forced to 0): nothing forwarded.
    head.DispatchMsg(MakeMsg(2, 0, 2, 5, 0x10, 0));
    CHECK_EQ(head.seen.size(), 1u);
    CHECK_EQ(tail.seen.size(), 0u);

    // A notify for a subsystem nobody handles passes through unchanged.
    head.DispatchMsg(MakeMsg(2, 3, 0x0d, 1, 2, 3));
    CHECK_EQ(tail.seen.size(), 1u);
    CHECK_EQ(tail.seen[0].para[0], 0x0d);
    CHECK_EQ(tail.seen[0].valid, 2);

    // valid == 0 on input is forwarded nowhere either.
    head.DispatchMsg(MakeMsg(0, 3, 0x0d, 1, 2, 3));
    CHECK_EQ(tail.seen.size(), 1u);
}

static void test_power_audio_mode_status() {
    MockActions act;
    VPowerNotifyFilter f(&act);

    // 0x00046054: para[2] >> 4 == 1 (default branch) -> audio mode 1, main
    // page via SetMainPage(1, 1) since para[2] & 0xf == 0, then tuner queries.
    FILTER_MSG out = f.HandleMsg(MakeMsg(2, 3, 2, 5, 0x10, 0));
    CHECK_EQ(act.audio_modes.size(), 1u);
    CHECK_EQ(act.audio_modes[0], 1);
    CHECK_EQ(act.main_pages.size(), 1u);
    CHECK_EQ(act.main_pages[0], (1 << 8) | 1);
    CHECK_EQ(act.tuner_queries, 1);
    CHECK_EQ(out.valid, 2);
    CHECK_EQ(out.para[2], 0x10);

    // 0x23: mode 2, explicit page 3 -> InsertPage(3); mode < 2 index -> query.
    f.HandleMsg(MakeMsg(2, 3, 2, 5, 0x23, 0));
    CHECK_EQ(act.audio_modes[1], 2);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 3);
    CHECK_EQ(act.tuner_queries, 2);

    // 0x50: mode 5, no tuner query (index 4 >= 2).
    f.HandleMsg(MakeMsg(2, 3, 2, 5, 0x50, 0));
    CHECK_EQ(act.audio_modes[2], 5);
    CHECK_EQ(act.main_pages[1], (5 << 8) | 1);
    CHECK_EQ(act.tuner_queries, 2);

    // 0x40 without aux/media flag falls back to mode 1; with aux it is 4.
    f.HandleMsg(MakeMsg(2, 3, 2, 5, 0x40, 0));
    CHECK_EQ(act.audio_modes[3], 1);
    act.aux_mode = 1;
    f.HandleMsg(MakeMsg(2, 3, 2, 5, 0x40, 0));
    CHECK_EQ(act.audio_modes[4], 4);

    // 0xd0 (MirrorLink) only with MirrorLink state 2, else mode 1.
    f.HandleMsg(MakeMsg(2, 3, 2, 5, 0xd0, 0));
    CHECK_EQ(act.audio_modes[5], 1);
}

static void test_power_eject_and_unhandled_subs() {
    MockActions act;
    VPowerNotifyFilter f(&act);
    // 0x00045ec4: eject 0 -> media command {0x0b, 9}, 1 -> {0x0b, 10}.
    FILTER_MSG out = f.HandleMsg(MakeMsg(2, 3, 2, 4, 0, 0));
    CHECK_EQ(out.valid, 1);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 0x0b);
    CHECK_EQ(out.para[1], 9);
    out = f.HandleMsg(MakeMsg(2, 3, 2, 4, 1, 0));
    CHECK_EQ(out.para[1], 10);
    out = f.HandleMsg(MakeMsg(2, 3, 2, 4, 7, 0));
    CHECK_EQ(out.valid, 2);
    CHECK_EQ(out.para[0], 2);

    // VControlTask::PowersubsystemNotifyMsg sends {2, 0} for 0x74:0x81:
    // sub 0 has no handler and passes through without side effects.
    out = f.HandleMsg(MakeMsg(2, 3, 2, 0, 0, 0));
    CHECK_EQ(out.valid, 2);
    CHECK_EQ(act.audio_modes.size(), 0u);
    CHECK_EQ(act.main_pages.size(), 0u);
}

static void test_hmikey_short_long_release() {
    MockActions act;
    VIPCLNotifyFilter f(&act);
    VHMIKey& keys = f.Keys();
    (void)keys;

    // Press: callback with old state 1 -> NotifyDisplayKey(key, 3); timer 1000.
    FILTER_MSG out = f.HandleMsg(MakeMsg(2, 3, 4, 1, 10, 1));
    CHECK_EQ(out.valid, 0);
    CHECK_EQ(act.key_timer.size(), 1u);
    CHECK_EQ(act.key_timer[0], 1000);
    CHECK_EQ(act.key_events.size(), 1u);
    CHECK_EQ(act.key_events[0], (10 << 8) | 3);

    // Release before 2000 ms: short release -> (key, 4) + BAP (key, 4).
    out = f.HandleMsg(MakeMsg(2, 3, 4, 1, 10, 2));
    CHECK_EQ(out.valid, 0);
    CHECK_EQ(act.key_timer[1], -1);
    CHECK_EQ(act.key_events.size(), 2u);
    CHECK_EQ(act.key_events[1], (10 << 8) | 4);
    CHECK_EQ(act.bap_keys.size(), 1u);
    CHECK_EQ(act.bap_keys[0], (10 << 8) | 4);

    // Long press: two 1000 ms ticks reach the 2000 ms threshold -> (key, 5),
    // then release -> (key, 6).
    f.HandleMsg(MakeMsg(2, 3, 4, 1, 1, 1));
    f.KeyTimeout(1000);
    CHECK_EQ(act.key_events.size(), 3u);
    f.KeyTimeout(1000);
    CHECK_EQ(act.key_events.size(), 4u);
    CHECK_EQ(act.key_events[3], (1 << 8) | 5);
    f.HandleMsg(MakeMsg(2, 3, 4, 1, 1, 2));
    CHECK_EQ(act.key_events[4], (1 << 8) | 6);

    // A key VIPCLNotifyFilter does not register (0x0c) is ignored.
    f.HandleMsg(MakeMsg(2, 3, 4, 1, 0x0c, 1));
    CHECK_EQ(act.key_events.size(), 5u);
}

static void test_ipcl_app_and_radio_on_reposted_release() {
    MockActions act;
    VIPCLNotifyFilter f(&act);

    // VDisplayTask re-posts (key, 4) as {2, 4, {4, 1, key, 4}} when no IGDT
    // page consumed it; the active driver key must match.
    act.active_key = 10;
    act.cur_screen = 0xf9;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 10, 4));
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 9);  // App-Connect, no device -> screen 0x04

    // An App-Connect screen in the stack routes to page 8 instead.
    act.stacked_screens.push_back(0x55);
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 10, 4));
    CHECK_EQ(act.inserted_pages[1], 8);
    act.stacked_screens.clear();

    // Region not decided (0) ignores APP.
    act.region_mode = 0;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 10, 4));
    CHECK_EQ(act.inserted_pages.size(), 2u);
    act.region_mode = 2;

    // RADIO from the App-Connect screen in tuner audio mode: page 1 + queries.
    act.active_key = 1;
    act.cur_screen = 0x04;
    act.audio_mode = 1;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(act.inserted_pages.size(), 3u);
    CHECK_EQ(act.inserted_pages[2], 1);
    CHECK_EQ(act.tuner_queries, 1);

    // Already on the tuner screen: nothing.
    act.cur_screen = 0xf9;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(act.inserted_pages.size(), 3u);

    // Non-tuner audio mode: RADIO asks the audio command filter for a source
    // switch {1, 2, {2, band<3 ? 1 : 2}} and shows no page itself.
    act.cur_screen = 0x04;
    act.audio_mode = 5;
    act.tuner_band = 3;
    FILTER_MSG out = f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(out.valid, 1);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 2);
    CHECK_EQ(out.para[1], 2);
    CHECK_EQ(act.inserted_pages.size(), 3u);

    // Tuner state 6 / 8 (scan): RADIO shows the tuner page and stops the
    // scan (VAMFMProxy 0x000adbd0).
    act.tuner_state = 6;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(act.inserted_pages.size(), 4u);
    CHECK_EQ(act.inserted_pages[3], 1);
    CHECK_EQ(act.scan_stops, 1);
    act.cur_screen = 0xf9;
    act.tuner_state = 8;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(act.inserted_pages.size(), 4u);
    CHECK_EQ(act.scan_stops, 2);
    act.cur_screen = 0x04;
    act.tuner_state = 0;
    act.inserted_pages.pop_back();

    // Mismatching active key: the handler is not called.
    act.audio_mode = 1;
    act.active_key = 10;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(act.inserted_pages.size(), 3u);

    // Before the first igdt_show (VDisplayProxy +0xc8 == 0) keys are dropped.
    act.active_key = 1;
    act.igdt_shown = false;
    out = f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(out.valid, 0);
    CHECK_EQ(act.inserted_pages.size(), 3u);
}

static void test_setup_key() {
    MockActions act;
    VIPCLNotifyFilter filter(&act);
    act.active_key = 4;
    act.audio_mode = 1;
    for (int state = 1; state <= 10; ++state)
        filter.HandleMsg(MakeMsg(2, 4, 4, 1, 4, state));
    const int expected[] = {11, 11, 17, 13};
    CHECK(act.inserted_pages == std::vector<int>(expected, expected + 4));
    CHECK(act.removed_audio_modes.empty());
    act.shown_screens.push_back(0x4f);
    act.browse_play_timer = true;
    act.inserted_pages.clear();
    filter.HandleMsg(MakeMsg(2, 4, 4, 1, 4, 4));
    CHECK(act.inserted_pages.empty());
    act.browse_play_timer = false;
    act.bt_call_state[1] = 5;
    act.audio_mode = 0xe;
    filter.HandleMsg(MakeMsg(2, 4, 4, 1, 4, 4));
    CHECK(act.inserted_pages == std::vector<int>(1, 11));
    CHECK(act.closed_pops == std::vector<int>(1, 0x2f));
    CHECK(act.removed_audio_modes == std::vector<int>(1, 0xe));
}

// Review focus 5: VOICE, PHONE, EJECT and unknown codes are
// logged once and dropped without page changes; APP/RADIO still work after.
static void test_voice_car_key() {
    MockActions act;
    VIPCLNotifyFilter filter(&act);
    act.active_key = 3;
    const FILTER_MSG release = MakeMsg(2, 4, 4, 1, 3, 4);
    filter.HandleMsg(release);
    CHECK(act.inserted_pages.empty());
    act.platform_type = 2;
    act.region_mode = 1;
    act.browse_play_timer = true;
    act.shown_screens.push_back(0x4f);
    filter.HandleMsg(release);
    CHECK(act.inserted_pages.empty());
    act.browse_play_timer = false;
    filter.HandleMsg(MakeMsg(2, 4, 4, 1, 3, 3));
    CHECK(act.inserted_pages.empty());
    filter.HandleMsg(release);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    act.region_mode = 2;
    filter.HandleMsg(MakeMsg(2, 4, 4, 1, 3, 6));
    filter.HandleMsg(release);
    CHECK_EQ(act.inserted_pages.size(), 3u);
    CHECK(act.main_pages.empty());
    CHECK(act.removed_audio_modes.empty());
    act.base_screen = 0x63;
    act.audio_mode = 9;
    act.bt_call_state[0] = 2;
    filter.HandleMsg(release);
    CHECK_EQ(act.inserted_pages.size(), 4u);
    CHECK(act.removed_audio_modes.empty());
    act.bt_call_state[0] = 5;
    filter.HandleMsg(release);
    CHECK_EQ(act.removed_audio_modes.size(), 1u);
    act.bt_call_state[0] = 0;
    act.bt_voice_dial = true;
    filter.HandleMsg(release);
    CHECK_EQ(act.bt_voice_dial_stops, 1);
    CHECK_EQ(act.removed_audio_modes.size(), 2u);
    CHECK_EQ(act.inserted_pages.size(), 6u);
    for (size_t i = 0; i < act.inserted_pages.size(); ++i) CHECK_EQ(act.inserted_pages[i], 3);
    act.cur_screen = 0xec;
    filter.HandleMsg(release);
    CHECK_EQ(act.inserted_pages.size(), 6u);
}

static void test_ipcl_phase3_keys_are_safe() {
    MockActions act;
    VIPCLNotifyFilter f(&act);
    act.cur_screen = 0x04;
    const uint8_t phase3[] = {3, 5, 9, 0x0b, 0x63};
    for (int round = 0; round < 2; ++round) {
        for (size_t i = 0; i < sizeof(phase3); ++i) {
            act.active_key = phase3[i];
            f.HandleMsg(MakeMsg(2, 3, 4, 1, phase3[i], 1));
            f.HandleMsg(MakeMsg(2, 3, 4, 1, phase3[i], 2));
            f.HandleMsg(MakeMsg(2, 4, 4, 1, phase3[i], 4));
            f.HandleMsg(MakeMsg(2, 4, 4, 1, phase3[i], 6));
        }
    }
    CHECK_EQ(act.inserted_pages.size(), 0u);
    CHECK_EQ(act.main_pages.size(), 0u);

    act.active_key = 1;
    act.audio_mode = 1;
    f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 4));
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 1);
}

static void test_tune_down_long_release_requests_seek() {
    MockActions act;
    VIPCLNotifyFilter f(&act);
    // 0x00041990: state 4 in tuner mode -> AMFM command {1, 2, {0x0c, 7}}.
    FILTER_MSG out = f.HandleMsg(MakeMsg(2, 4, 4, 1, 8, 4));
    CHECK_EQ(out.valid, 1);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 0x0c);
    CHECK_EQ(out.para[1], 7);
    // TUNE_UP passes the message on unchanged.
    out = f.HandleMsg(MakeMsg(2, 4, 4, 1, 7, 4));
    CHECK_EQ(out.valid, 2);
    CHECK_EQ(out.para[0], 4);
}

static void test_display_cmd_filter() {
    MockActions act;
    VDisplayCmdFilter f(&act);
    // 0x00040e38: para[0] 7 = op list of para[1] entries: 2 = InsertPage,
    // 6 = ClosePage(popup).
    FILTER_MSG cmd = MakeMsg(1, 2, 7, 2, 2, 9);
    cmd.para[4] = 6;
    cmd.para[5] = 0x2a;
    FILTER_MSG out = f.HandleMsg(cmd);
    CHECK_EQ(out.valid, 1);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 9);
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x2a);
    CHECK_EQ(act.hmi_on_notifies, 1);

    // RADIO source commands are consumed by VAudioCmdFilter.
    VAudioCmdFilter audio(&act);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 1, 0, 0));
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 2, 0, 0));
    CHECK_EQ(act.audio_modes.size(), 2u);
    CHECK_EQ(act.audio_modes[0], 1);
    CHECK_EQ(act.audio_modes[1], 2);
    CHECK_EQ(act.tuner_queries, 2);
    CHECK_EQ(act.inserted_pages.size(), 3u);
    CHECK_EQ(act.inserted_pages[1], 1);
    CHECK_EQ(act.inserted_pages[2], 1);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 1, 0x0c, 0, 0));
    CHECK_EQ(act.audio_modes.back(), 4);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 1, 0x11, 0, 0));
    CHECK_EQ(act.audio_modes.back(), 0x10);
    CHECK_EQ(act.inserted_pages.back(), 2);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 1, 9, 0, 0));
    CHECK_EQ(act.audio_modes.back(), 9);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 4, 9, 0, 0));
    CHECK_EQ(act.removed_audio_modes.back(), 9);

    // An op list running past the end of para is cut off, not over-read.
    FILTER_MSG bad = MakeMsg(1, 2, 7, 200, 2, 1);
    f.HandleMsg(bad);
    CHECK(act.inserted_pages.size() >= 2u);

    // Notifies are not commands: untouched.
    f.HandleMsg(MakeMsg(2, 3, 7, 1, 2, 9));
    CHECK(act.inserted_pages.size() < 40u);
}

static void test_chain_power_to_prehandle_to_display() {
    MockActions act;
    VPowerNotifyFilter power(&act);
    VPrehandleFilter pre(&act);
    VDisplayCmdFilter display(&act);
    CHECK(power.AddNextFilter(&pre));
    CHECK(pre.AddNextFilter(&display));
    power.DispatchMsg(MakeMsg(2, 3, 2, 5, 0x10, 0));
    // Handled once in VPowerNotifyFilter, not again downstream.
    CHECK_EQ(act.audio_modes.size(), 1u);
    CHECK_EQ(act.main_pages.size(), 1u);
}

// VIPCLNotifyFilter::HandleLPCLHardKeyMedia (0x00043c1c): MEDIA released
// picks a source and asks the audio command filter for it ({2, code}).
static FILTER_MSG MediaKey(VIPCLNotifyFilter& ipcl) {
    return ipcl.HandleMsg(MakeMsg(kFilterNotify, 4, kFilterSubIpcl, 1, 2, 4));
}

static void CheckSourceCmd(const FILTER_MSG& out, uint8_t code) {
    CHECK_EQ(out.valid, kFilterCmd);
    CHECK_EQ(out.type, 2u);
    CHECK_EQ(out.para[0], 2);
    CHECK_EQ(out.para[1], code);
}

static void test_media_hardkey_source_selection() {
    MockActions act;
    act.active_key = 2;
    act.region_mode = 0;
    act.audio_mode = 1;
    VIPCLNotifyFilter ipcl(&act);

    // No media: the No-Media page and source 0x11 (channel 0x10).
    CheckSourceCmd(MediaKey(ipcl), 0x11);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 2);
    CHECK_EQ(act.mount_popup_device, 0u);

    // USB -> channel 5 (code 4), SD -> 7 (code 5), AUX -> 4 (code 0x0c).
    act.media_flags = 0x02;
    CheckSourceCmd(MediaKey(ipcl), 4);
    act.media_flags = 0x04;
    CheckSourceCmd(MediaKey(ipcl), 5);
    act.media_flags = 0;
    act.aux_mode = 1;
    CheckSourceCmd(MediaKey(ipcl), 0x0c);
    act.aux_mode = 0;

    // The last media source wins while it is still there.
    act.media_flags = 0x06;
    act.prev_audio_mode = 7;
    CheckSourceCmd(MediaKey(ipcl), 5);

    // A device with an error is skipped; none left -> No-Media.
    act.media_flags = 0x02;
    act.prev_audio_mode = 0;
    act.error_type[1] = 2;
    CheckSourceCmd(MediaKey(ipcl), 0x11);
    act.error_type[1] = 0;

    // Repeat presses on the media page cycle USB -> SD -> USB.
    act.media_flags = 0x06;
    act.cur_screen = 0x52;
    act.audio_mode = 5;
    CheckSourceCmd(MediaKey(ipcl), 5);
    act.audio_mode = 7;
    CheckSourceCmd(MediaKey(ipcl), 4);
    // The only source: nothing to switch to, the key passes.
    act.media_flags = 0x02;
    act.audio_mode = 5;
    CHECK_EQ(MediaKey(ipcl).valid, kFilterNotify);

    // From another screen MEDIA first returns to the media page.
    act.cur_screen = 0x53;
    act.inserted_pages.clear();
    FILTER_MSG out = MediaKey(ipcl);
    CHECK_EQ(out.valid, kFilterNotify);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 2);

    // Press (state 1) does not select.
    act.cur_screen = 0x52;
    act.media_flags = 0x06;
    out = ipcl.HandleMsg(MakeMsg(kFilterNotify, 3, kFilterSubIpcl, 1, 2, 1));
    CHECK(out.valid != kFilterCmd);

    // Audio command filter: {2, 4} builds USB: target, insert, media page.
    MockActions a2;
    VAudioCmdFilter audio(&a2);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 4, 0, 0));
    CHECK_EQ(a2.target_channels.size(), 1u);
    CHECK_EQ(a2.target_channels[0], 5);
    CHECK_EQ(a2.audio_modes.size(), 1u);
    CHECK_EQ(a2.audio_modes[0], 5);
    CHECK_EQ(a2.cleared_media.size(), 1u);
    CHECK_EQ(a2.inserted_pages.size(), 1u);
    CHECK_EQ(a2.inserted_pages[0], 2);
    CHECK_EQ(a2.hmi_on_notifies, 1);
    // Already on the USB media page: only the audio request.
    a2.actual_channel = 5;
    a2.cur_screen = 0x52;
    a2.base_screen = 0x52;
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 4, 0, 0));
    CHECK_EQ(a2.audio_modes.size(), 2u);
    CHECK_EQ(a2.inserted_pages.size(), 1u);
    // SD code 5 -> channel 7, No-Media 0x11 -> 0x10.
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 5, 0, 0));
    CHECK_EQ(a2.audio_modes.back(), 7);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 0x11, 0, 0));
    CHECK_EQ(a2.audio_modes.back(), 0x10);
}

static void test_source_keys_during_phone_audio() {
    MockActions act;
    act.audio_mode = 9;
    act.region_mode = 0;
    act.media_flags = 0x02;
    act.bt_call_count = 1;
    act.bt_call_state[0] = 1;
    VIPCLNotifyFilter ipcl(&act);

    act.active_key = 2;
    CHECK_EQ(MediaKey(ipcl).valid, kFilterNotify);
    CHECK_EQ(act.shown_pops.size(), 1u);
    if (!act.shown_pops.empty()) CHECK_EQ(act.shown_pops[0], 0x1c);
    act.shown_pops.clear();
    act.shown_screens.push_back(0x7f);
    CHECK_EQ(MediaKey(ipcl).valid, kFilterNotify);
    CHECK(act.shown_pops.empty());

    act.active_key = 1;
    act.shown_screens.clear();
    const FILTER_MSG radio_key = MakeMsg(kFilterNotify, 4, kFilterSubIpcl, 1, 1, 4);
    CHECK_EQ(ipcl.HandleMsg(radio_key).valid, kFilterNotify);
    CHECK_EQ(act.shown_pops.size(), 1u);

    act.bt_call_state[0] = 5;
    CheckSourceCmd(ipcl.HandleMsg(radio_key), 1);
    act.bt_call_state[0] = 0;
    act.bt_voice_dial = true;
    act.active_key = 2;
    CheckSourceCmd(MediaKey(ipcl), 4);
    CHECK_EQ(act.bt_voice_dial_stops, 1);
    CHECK_EQ(act.removed_audio_modes.size(), 1u);
    if (!act.removed_audio_modes.empty()) CHECK_EQ(act.removed_audio_modes[0], 9);
}

static void test_audio_cmd_filter_a2dp() {
    MockActions act;
    VAudioCmdFilter audio(&act);
    act.audio_mode = 5;
    act.screen_entries.push_back(0x53);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 1, 0x0b, 0, 0));
    CHECK_EQ(act.audio_modes.size(), 1u);
    if (!act.audio_modes.empty()) CHECK_EQ(act.audio_modes[0], 8);
    CHECK_EQ(act.cleared_media.size(), 1u);
    CHECK_EQ(act.bt_audio_completions_cleared, 1);
    CHECK(act.main_pages.empty());
    CHECK_EQ(act.hmi_on_notifies, 0);

    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 4, 0x0b, 0, 0));
    CHECK_EQ(act.no_media_switches.size(), 1u);
    if (!act.no_media_switches.empty()) CHECK_EQ(act.no_media_switches[0], 8);

    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 0x0b, 0, 0));
    CHECK_EQ(act.bt_audio_completions_cleared, 2);
    CHECK_EQ(act.cleared_media.size(), 1u);
    act.cur_screen = 0x52;
    act.base_screen = 0x52;
    act.actual_channel = 8;
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 0x0b, 0, 0));
    CHECK_EQ(act.bt_audio_completions_cleared, 2);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 2, 0x11, 0, 0));
    CHECK_EQ(act.bt_audio_completions_cleared, 3);
}

static void test_phone_key_wake_and_debounce() {
    MockActions act;
    act.active_key = 5;
    VIPCLNotifyFilter ipcl(&act);
    const FILTER_MSG press = MakeMsg(kFilterNotify, 4, kFilterSubIpcl, 1, 5, 3);
    const FILTER_MSG release = MakeMsg(kFilterNotify, 4, kFilterSubIpcl, 1, 5, 4);

    act.cur_screen = 0xec;
    ipcl.HandleMsg(release);
    CHECK_EQ(act.phone_key_actions, 0);
    ipcl.HandleMsg(press);
    ipcl.HandleMsg(release);
    CHECK_EQ(act.phone_key_actions, 1);

    act.hmi_on = false;
    act.cur_screen = 0x63;
    ipcl.HandleMsg(release);
    CHECK_EQ(act.backlight_updates, 1);
    CHECK_EQ(act.phone_key_actions, 1);
    act.cur_screen = 0xf9;
    ipcl.HandleMsg(release);
    CHECK_EQ(act.key_wake_sets, 1);
    CHECK_EQ(act.phone_key_actions, 2);
}

// VAudioCmdFilter::HandleCmdMsg (0x0003e68c) remove path outside region 2.
static void test_audio_cmd_filter_remove_source() {
    MockActions act;
    act.region_mode = 0;
    act.audio_mode = 5;
    VAudioCmdFilter audio(&act);
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 4, 4, 1, 0));
    CHECK_EQ(act.removed_audio_modes.size(), 2u);
    CHECK_EQ(act.removed_audio_modes[0], 5);
    CHECK_EQ(act.removed_audio_modes[1], 0x10);
    CHECK_EQ(act.removed_main_pages.size(), 1u);
    CHECK_EQ(act.removed_main_pages[0], 5);
    CHECK_EQ(act.main_pages.size(), 1u);
    CHECK_EQ(act.hmi_on_notifies, 1);
    CHECK(act.no_media_switches.empty());
    // Removing a source that does not play leaves the page alone.
    act.audio_mode = 1;
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 4, 5, 2, 0));
    CHECK_EQ(act.removed_main_pages.back(), 7);
    CHECK_EQ(act.main_pages.size(), 1u);
    // Source build {1, 4} (device ready): target, clear, insert, main page.
    act.audio_mode = 1;
    audio.HandleMsg(MakeMsg(kFilterCmd, 2, 1, 4, 1, 0));
    CHECK_EQ(act.target_channels.back(), 5);
    CHECK_EQ(act.audio_modes.back(), 5);
    CHECK_EQ(act.main_pages.size(), 2u);
}

static void test_display_popup_timer_table() {
    // Stock popup table 0x00967a68: auto-close and minimum hold (ms).
    CHECK_EQ(PopPageAutoCloseMs(0x16), 2000u);
    CHECK_EQ(PopPageHoldMs(0x16), 0u);
    CHECK_EQ(PopPageAutoCloseMs(0x5f), 0u);
    CHECK_EQ(PopPageHoldMs(0x5f), 2000u);
    CHECK_EQ(PopPageAutoCloseMs(0x5e), 10000u);
    CHECK_EQ(PopPageAutoCloseMs(0x6e), 5000u);
    CHECK_EQ(PopPageHoldMs(0x6e), 2000u);
    CHECK_EQ(PopPageAutoCloseMs(0x17), 0u);
    CHECK_EQ(PopPageAutoCloseMs(0x95), 2000u);
    CHECK_EQ(PopPageAutoCloseMs(0xb4), 0u);

    // 1 s tick (0x00054c50).
    PopTimerSlot slot;
    slot.auto_ms = 2000;
    slot.hold_ms = 0;
    slot.pending = 0;
    CHECK_EQ(PopTimerTick(0x16, &slot), false);
    CHECK_EQ(slot.auto_ms, 1000u);
    CHECK_EQ(PopTimerTick(0x16, &slot), false);
    CHECK_EQ(slot.auto_ms, 0u);
    CHECK_EQ(PopTimerTick(0x16, &slot), true);  // auto close
    // Hold: a close during the hold waits for it.
    slot.auto_ms = 0;
    slot.hold_ms = 3000;
    slot.pending = 1;
    CHECK_EQ(PopTimerTick(0x5f, &slot), false);
    CHECK_EQ(PopTimerTick(0x5f, &slot), false);
    CHECK_EQ(PopTimerTick(0x5f, &slot), true);
}

// FILTER_MSG build of VControlTask::AMFMsubsystemNotifyMsg (0x0003098c).
static void test_amfm_filter_msg_mapping() {
    FILTER_MSG m;
    // 0x3d -> kind 1, payload copied to para[2..]; type = len + 1.
    const uint8_t st[4] = {0x3d, 0x2e, 0x22, 0x07};
    CHECK_EQ(PackAmfmFilterMsg(st, sizeof(st), &m), 0x3d);
    CHECK_EQ(m.valid, kFilterNotify);
    CHECK_EQ(m.type, 5);
    CHECK_EQ(m.para[0], kFilterSubAmfm);
    CHECK_EQ(m.para[1], 1);
    CHECK_EQ(m.para[2], 0x2e);
    CHECK_EQ(m.para[4], 0x07);
    CHECK_EQ(m.para[5], 0);
    // 0x3f -> kind 2; a full 0x48-byte preset matrix fits.
    uint8_t pre[1 + 0x48];
    for (size_t i = 0; i < sizeof(pre); ++i) pre[i] = static_cast<uint8_t>(i);
    pre[0] = 0x3f;
    CHECK_EQ(PackAmfmFilterMsg(pre, sizeof(pre), &m), 0x3f);
    CHECK_EQ(m.type, 0x4a);
    CHECK_EQ(m.para[1], 2);
    CHECK_EQ(m.para[2], 1);
    CHECK_EQ(m.para[2 + 0x47], 0x48);
    CHECK_EQ(m.para[2 + 0x48], 0);
    // An oversized payload is capped at kFilterParaSize - 2 bytes.
    uint8_t big[0x100];
    memset(big, 0xab, sizeof(big));
    big[0] = 0x3d;
    PackAmfmFilterMsg(big, sizeof(big), &m);
    CHECK_EQ(m.type, 0x101);
    CHECK_EQ(m.para[kFilterParaSize - 1], 0xab);
    // 0x40 -> kind 3, no payload; 0x3e and other items -> kind 0.
    const uint8_t lst[3] = {0x40, 1, 2};
    CHECK_EQ(PackAmfmFilterMsg(lst, sizeof(lst), &m), 0x40);
    CHECK_EQ(m.para[1], 3);
    CHECK_EQ(m.para[2], 0);
    const uint8_t band[2] = {0x3e, 1};
    CHECK_EQ(PackAmfmFilterMsg(band, sizeof(band), &m), 0x3e);
    CHECK_EQ(m.para[1], 0);
    CHECK_EQ(m.para[2], 0);
    const uint8_t other[2] = {0x43, 1};
    PackAmfmFilterMsg(other, sizeof(other), &m);
    CHECK_EQ(m.para[1], 0);
    // len 1: kind set, nothing copied; len 0: item 0, kind 0, type 1.
    CHECK_EQ(PackAmfmFilterMsg(st, 1, &m), 0x3d);
    CHECK_EQ(m.type, 2);
    CHECK_EQ(m.para[1], 1);
    CHECK_EQ(m.para[2], 0);
    CHECK_EQ(PackAmfmFilterMsg(st, 0, &m), 0);
    CHECK_EQ(m.type, 1);
    CHECK_EQ(m.para[0], kFilterSubAmfm);
    CHECK_EQ(m.para[1], 0);
}

static void test_radio_ultralong_beeps_then_init_auto_store() {
    MockActions act;
    VIPCLNotifyFilter f(&act);
    // RADIO ultralong press (state 9) in tuner audio mode on the tuner page:
    // stock 0x00042934 beeps (0x000490cc), then forwards {0x0c, 0x10}.
    act.active_key = 1;
    act.audio_mode = 1;
    act.cur_display_page = 1;
    FILTER_MSG out = f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 9));
    CHECK_EQ(act.beeps, 1);
    CHECK_EQ(out.valid, 1);
    CHECK_EQ(out.para[0], 0x0c);
    CHECK_EQ(out.para[1], 0x10);
    // Another page: no beep, no command.
    act.cur_display_page = 9;
    out = f.HandleMsg(MakeMsg(2, 4, 4, 1, 1, 9));
    CHECK_EQ(act.beeps, 1);
    CHECK(out.para[0] != 0x0c);
}

static void test_amfm_notify_and_display_autostore_popup() {
    MockActions act;
    VAMFMNotifyFilter amfm(&act);
    VPrehandleFilter pre(&act);
    VDisplayCmdFilter disp(&act);
    amfm.AddNextFilter(&pre);
    pre.AddNextFilter(&disp);

    // 1. VDisplayCmdFilter opens popup 0x78 on {0x0c, 0x10} (RADIO ultralong).
    disp.HandleMsg(MakeMsg(kFilterCmd, 2, 0x0c, 0x10, 0, 0));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x78);
    // Already top popup: not re-shown.
    disp.HandleMsg(MakeMsg(kFilterCmd, 2, 0x0c, 0x10, 0, 0));
    CHECK_EQ(act.shown_pops.size(), 1u);

    // 2. VAMFMNotifyFilter transitions 0x0c -> 1: force-shows 0xf9 (when 0xdd
    //    is shown on tuner page) and rewrites to ClosePopPage(0x78).
    act.shown_screens.push_back(0xdd);
    act.cur_display_page = 1;
    act.prev_tuner_state = 0x0c;
    act.tuner_state = 1;
    FILTER_MSG m;
    m.Reset();
    m.valid = kFilterNotify;
    m.type = 16;
    m.para[0] = kFilterSubAmfm;
    m.para[1] = 1;
    m.para[14] = 1;
    amfm.DispatchMsg(m);
    CHECK_EQ(act.force_screens.size(), 1u);
    CHECK_EQ(act.force_screens[0], 0xf9);
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x78);

    // 3. After a normal-state notify (para[14]=1), entering 0x0c opens 0x78.
    act.prev_tuner_state = 1;
    act.tuner_state = 0x0c;
    m.para[14] = 0x0c;
    amfm.DispatchMsg(m);
    CHECK_EQ(act.shown_pops.size(), 2u);
    CHECK_EQ(act.shown_pops[1], 0x78);
}

static void test_media_filters_with_car_page_state() {
    MockActions act;
    act.platform_type = 2;
    act.region_mode = 1;
    act.power_state = 3;
    act.audio_mode = 1;
    VMediaNotifyFilter media(&act);

    // Absent Car (0x0a not shown): mount shows popup 0x5f even if flag/state set.
    act.car_page_flag = 1;
    act.car_page_state = 1;
    media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x5f);

    // Current Car with flag=1, state=1: mount popup suppressed.
    act.shown_pops.clear();
    act.shown_screens.push_back(0x0a);
    act.cur_screen = 0x0a;
    media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK(act.shown_pops.empty());

    // Current Car with flag=1, state=3 (view push-up): mount popup IS shown.
    act.car_page_state = 3;
    media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x5f);

    // Covered Car (cur_screen != 0x0a, not in stack): mount popup IS shown.
    act.shown_pops.clear();
    act.car_page_state = 1;
    act.cur_screen = 0xee;
    media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x5f);

    // Current Car with flag=0: mount popup IS shown.
    act.shown_pops.clear();
    act.cur_screen = 0x0a;
    act.car_page_flag = 0;
    media.HandleMsg(MediaNotify(10, 1, 1));
    CHECK_EQ(act.shown_pops.size(), 1u);

    // HandleMediaError on MQB Car with flag=1: error 1 suppressed, error 2 shown.
    act.shown_pops.clear();
    act.car_page_flag = 1;
    act.audio_mode = 5;
    FILTER_MSG err1 = media.HandleMsg(MediaNotify(7, 1, 1));
    CHECK(act.shown_pops.empty());
    CHECK_EQ(err1.para[0], 4);

    FILTER_MSG err2 = media.HandleMsg(MediaNotify(7, 1, 2));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(err2.para[0], 4);
}

static void test_camera_ops_priority() {
    MockActions act;
    VCameraNotifyFilter cam(&act);
    FILTER_MSG msg;

    // rvc = 1, mode 1 (OPS): shows popup 0x0b, closes 0x0e & 0x11, notifies RVC on, returns msg.
    act.ops_popup_mode = 1;
    msg = MakeMsg(kFilterNotify, 3, 0x0b, 3, 1, 0);
    FILTER_MSG out = cam.HandleMsg(msg);
    CHECK_EQ(out.valid, kFilterNotify);
    CHECK_EQ(out.para[2], 1);
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x0b);
    CHECK_EQ(act.closed_pops.size(), 2u);
    CHECK_EQ(act.closed_pops[0], 0x0e);
    CHECK_EQ(act.closed_pops[1], 0x11);
    CHECK_EQ(act.rvc_on_notifies, 1);

    // rvc = 1, mode 5 (toggle) with RVC (0x0e) shown: switches to OPS (0x0b).
    act.shown_pops.clear();
    act.closed_pops.clear();
    act.pop_state[0x0e] = 1;
    act.ops_popup_mode = 5;
    cam.HandleMsg(MakeMsg(kFilterNotify, 3, 0x0b, 3, 1, 0));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x0b);
    CHECK_EQ(act.closed_pops.size(), 2u);
    CHECK_EQ(act.closed_pops[0], 0x0e);
    CHECK_EQ(act.closed_pops[1], 0x11);
    CHECK_EQ(act.rvc_on_notifies, 2);

    // rvc = 1, mode 4 (direct RVC) with appSession = 0: shows RVC (0x0e), closes OPS (0x0b).
    act.shown_pops.clear();
    act.closed_pops.clear();
    act.ops_popup_mode = 4;
    cam.HandleMsg(MakeMsg(kFilterNotify, 3, 0x0b, 3, 1, 0));
    CHECK_EQ(act.shown_pops.size(), 1u);
    CHECK_EQ(act.shown_pops[0], 0x0e);
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x0b);
    CHECK_EQ(act.rvc_on_notifies, 3);

    // rvc = 0 (dismiss): closes 0x0b & 0x0e, checks backlight, notifies RVC off.
    act.closed_pops.clear();
    act.pop_state[0x0b] = 1;
    act.pop_state[0x0e] = 1;
    cam.HandleMsg(MakeMsg(kFilterNotify, 3, 0x0b, 3, 0, 0));
    CHECK_EQ(act.closed_pops.size(), 2u);
    CHECK_EQ(act.backlight_camera_checks, 1);
    CHECK_EQ(act.rvc_off_notifies, 1);
}

static void test_popup_key_blocking_and_consume() {
    // 1. PopPageBlocksKeys blocks hard keys in PopupKeyPasses.
    CHECK(PopPageBlocksKeys(0x78));
    CHECK(!PopPageBlocksKeys(0x64));
    PopupKeyPassInput in;
    in.key = 2;
    in.platform = 1;
    in.group = 6;
    in.audio_mode = 7;
    in.popup_blocks = PopPageBlocksKeys(0x78);
    in.tuner_blocks = false;
    in.page_1f_shown = false;
    in.phone_page_shown = false;
    in.page_67_shown = false;
    CHECK(!PopupKeyPasses(in));
    in.popup_blocks = PopPageBlocksKeys(0x64);
    CHECK(PopupKeyPasses(in));

    // 2. VIPCLNotifyFilter honors popup-consumed MEDIA key flag (0x00050b88 / 0x002018e4).
    MockActions act;
    act.active_key = 2;
    VIPCLNotifyFilter ipcl(&act);
    act.audio_mode = 1;      // Tuner
    act.media_flags = 0x04;  // SD available
    act.cur_screen = 0xf9;
    act.popup_consumed_key = true;
    FILTER_MSG out = ipcl.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 2, 4));
    CHECK(!act.popup_consumed_key);       // cleared after consuming
    CHECK(out.valid != kFilterCmd);       // did not switch media source

    // Subsequent MEDIA release switches normally once flag is clear.
    out = ipcl.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 2, 4));
    CHECK_EQ(out.valid, kFilterCmd);
    CHECK_EQ(out.para[0], 2);

    // 3. Covered media screen 0x52 calls RemoveHighestPage before InsertPage(2).
    act.audio_mode = 7;
    act.base_screen = 0x52;
    act.cur_screen = 0x4f;
    act.covered_screens.push_back(0x52);
    act.inserted_pages.clear();
    ipcl.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 2, 4));
    CHECK_EQ(act.remove_highest_calls, 1);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    if (!act.inserted_pages.empty()) CHECK_EQ(act.inserted_pages[0], 2);

    // 4. VDisplayCmdFilter handles para[0] == 0x10 (close popup 0x43) and 0x0e.
    VDisplayCmdFilter disp(&act);
    act.closed_pops.clear();
    disp.HandleMsg(MakeMsg(kFilterCmd, 2, 0x10, 5, 0, 0));
    CHECK_EQ(act.closed_pops.size(), 1u);
    CHECK_EQ(act.closed_pops[0], 0x43);
    disp.HandleMsg(MakeMsg(kFilterCmd, 2, 0x10, 6, 0, 0));
    CHECK_EQ(act.closed_pops.size(), 2u);
    CHECK_EQ(act.closed_pops[1], 0x43);
    disp.HandleMsg(MakeMsg(kFilterCmd, 2, 0x10, 1, 0, 0));
    CHECK_EQ(act.closed_pops.size(), 2u);
    FILTER_MSG res_0e = disp.HandleMsg(MakeMsg(kFilterCmd, 2, 0x0e, 1, 0, 0));
    CHECK_EQ(res_0e.para[0], 0x0e);
    CHECK_EQ(res_0e.para[1], 1);
}

static void test_service_etm_entry_gates() {
    MockActions act;
    VIPCLNotifyFilter filter(&act);
    act.active_key = 4;
    act.audio_mode = 1;

    // 1. Releasing early (at 2 s after long press) opens Setup main (0x0b), not Service/ETM.
    filter.HandleMsg(MakeMsg(kFilterNotify, 3, 4, 1, 4, 1));
    filter.KeyTimeout(1000);
    filter.KeyTimeout(1000);
    filter.HandleMsg(MakeMsg(kFilterNotify, 3, 4, 1, 4, 2));
    // Re-post the emitted key state 6 (long release) like VDisplayTask does.
    filter.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 4, 6));
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 0x0b);
    CHECK_EQ(act.service_prepares, 0);

    // 2. Extend long press (state 7) enters Service Mode (page 0x11 -> screen 0xe1),
    // clears/prepares service state, and closes 0xfe and 0x39.
    act.inserted_pages.clear();
    act.closed_screens.clear();
    act.shown_screens.push_back(0xfe);
    act.shown_screens.push_back(0x39);
    act.eng_mode_enabled = true;
    act.safecode_locked = false;
    filter.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 4, 7));
    CHECK_EQ(act.service_prepares, 1);
    CHECK_EQ(act.service_finishes, 1);
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 0x11);
    CHECK_EQ(act.closed_screens.size(), 2u);
    CHECK_EQ(act.closed_screens[0], 0xfe);
    CHECK_EQ(act.closed_screens[1], 0x39);

    // 3. Ultralong press (state 9) enters ETM (page 0x0d -> screen 0x39) ONLY when Ch 50 enabled.
    act.inserted_pages.clear();
    act.eng_mode_enabled = true;
    filter.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 4, 9));
    CHECK_EQ(act.inserted_pages.size(), 1u);
    CHECK_EQ(act.inserted_pages[0], 0x0d);
    CHECK_EQ(ScreenForPage(0x0d), 0x39);

    // Ch 50 disabled blocks ETM entry.
    act.inserted_pages.clear();
    act.eng_mode_enabled = false;
    filter.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 4, 9));
    CHECK(act.inserted_pages.empty());

    // 4. SafeCode-locked state blocks both Service Mode and ETM entry.
    act.eng_mode_enabled = true;
    act.safecode_locked = true;
    act.service_prepares = 0;
    act.inserted_pages.clear();
    filter.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 4, 7));
    filter.HandleMsg(MakeMsg(kFilterNotify, 4, 4, 1, 4, 9));
    CHECK(act.inserted_pages.empty());
    CHECK_EQ(act.service_prepares, 0);
}

int main() {
    RUN_TEST(test_camera_ops_priority);
    RUN_TEST(test_media_filters_with_car_page_state);
    RUN_TEST(test_media_mount_and_remove_lifecycle);
    RUN_TEST(test_filter_chain_dedup);
    RUN_TEST(test_dispatch_stops_on_invalid_and_forwards_result);
    RUN_TEST(test_power_audio_mode_status);
    RUN_TEST(test_power_eject_and_unhandled_subs);
    RUN_TEST(test_hmikey_short_long_release);
    RUN_TEST(test_ipcl_app_and_radio_on_reposted_release);
    RUN_TEST(test_setup_key);
    RUN_TEST(test_voice_car_key);
    RUN_TEST(test_ipcl_phase3_keys_are_safe);
    RUN_TEST(test_tune_down_long_release_requests_seek);
    RUN_TEST(test_radio_ultralong_beeps_then_init_auto_store);
    RUN_TEST(test_display_cmd_filter);
    RUN_TEST(test_chain_power_to_prehandle_to_display);
    RUN_TEST(test_media_hardkey_source_selection);
    RUN_TEST(test_source_keys_during_phone_audio);
    RUN_TEST(test_audio_cmd_filter_a2dp);
    RUN_TEST(test_phone_key_wake_and_debounce);
    RUN_TEST(test_audio_cmd_filter_remove_source);
    RUN_TEST(test_display_popup_timer_table);
    RUN_TEST(test_media_error_popups);
    RUN_TEST(test_amfm_filter_msg_mapping);
    RUN_TEST(test_amfm_notify_and_display_autostore_popup);
    RUN_TEST(test_popup_key_blocking_and_consume);
    RUN_TEST(test_service_etm_entry_gates);
    return test_summary();
}
