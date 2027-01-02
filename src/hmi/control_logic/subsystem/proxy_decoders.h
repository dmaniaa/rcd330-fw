// File name is ours; stock name unknown.
//
// Portable (no Qt, no VMF) decoders for the subsystem proxy payloads, lifted
// out of the stock RecieveVmfMsg bodies so they can be host-tested. Every
// decoder rejects a NULL buffer, a NULL output and a payload too short for the
// bytes it reads; stock reads those bytes unchecked.
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_PROXY_DECODERS_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_PROXY_DECODERS_H

#include <stdint.h>
#include "control_logic/subsystem/bap/vbap_com_if.h"
#include "control_logic/subsystem/media/vmedia_com_def.h"

struct MediaDecodedEvent { uint8_t item; uint16_t len; uint8_t data[0xd49]; };
struct MediaBrowseWindow {
    uint8_t device;
    unsigned total;
    unsigned start;
    unsigned count;
};
bool DecodeMediaBrowseWindow(const uint8_t* data, uint16_t len, MediaBrowseWindow* out);
struct MediaPlayTime { uint32_t elapsed_seconds, total_seconds; uint8_t playing, device, ballache; };
struct MediaTagInfo { uint16_t title_len, album_len, artist_len, genre_len; uint8_t title[256], album[256], artist[256], genre[256]; };
struct MediaNameInfo { uint16_t folder_len, file_len; uint8_t folder[256], file[256]; };
bool DecodeMediaMsg(uint8_t grp,uint8_t sub,const uint8_t* data,uint16_t len,MediaDecodedEvent* out);
bool DecodeMediaPlayTime(const uint8_t* data,uint16_t len,MediaPlayTime* out);
bool ShouldAcceptMediaPlayTime(uint8_t* ballache_index,const MediaPlayTime& pt);
bool MediaEventMatchesAudioSource(uint8_t item,const uint8_t* data,uint16_t len,uint8_t audio_channel);
bool DecodeMediaTagInfo(const uint8_t* data,uint16_t len,MediaTagInfo* out);
bool DecodeMediaNameInfo(const uint8_t* data,uint16_t len,MediaNameInfo* out);
struct MediaSubsystemEvent { uint8_t kind, arg1, arg2; };
// VControlTask::MediasubsystemNotifyMsg (0x00033fc0): media items translated
// to subsystem 7 notifications; false for items with no filter notification.
bool DecodeMediaSubsystemEvent(const uint8_t* data,uint16_t len,MediaSubsystemEvent* out);
bool AudioChannelMatchesMediaDevice(uint8_t audio_channel,uint8_t media_device);
uint8_t NextActualMediaAudioChannel(uint8_t current_actual, uint8_t requested_channel);

// PA_OUT_DEV_STS (0x0C:0x04), VPowerProxy::RecieveVmfMsg 0x0005bab4.
struct PowerDevStatus {
    uint8_t acc_status;       // pData[0] & 0x03 (m_ucACCStatus, +0x65)
    uint8_t ignition_status;  // (pData[0] & 0x0c) >> 2 (m_ucIgnitionStatus, +0x66)
};
bool DecodePowerDevStatus(const uint8_t* data, uint16_t len, PowerDevStatus* out);

// PA_OUT_MODE_CHG (0x0C:0x01): pData[0] is the power mode (3 = RUN, 6 = TEMP_ON).
bool DecodePowerModeChange(const uint8_t* data, uint16_t len, uint8_t* mode_out);

// VIP notification 0x74:0x01 with pData[0] == 0x81
// (MSG_VIPHMI_APHMI_AUDIO_MODE): pData[1] is the audio mode.
bool DecodeVipAudioMode(const uint8_t* data, uint16_t len, uint8_t* audio_mode_out);

// App-Connect coding read back from PSS (0x72:0x04 / 0x8D:0x04),
// VAppConnectProxy::RecieveVmfMsg 0x0034ac5c and 0x003474a8.
struct AppConnectCoding {
    uint32_t region_mode;  // +0x24, pData[3] when pData[2] == 0
    uint32_t sub_mode;     // +0x28, pData[5] when pData[2] == 0
    bool cp;               // +0x2e CarPlay,     pData[5]  when pData[2] == 1
    bool aa;               // +0x34 AndroidAuto, pData[13] when pData[2] == 1
    bool ml;               // +0x30 MirrorLink,  pData[7]  when pData[2] == 1
    bool cl;               // +0x2f CarLife,     pData[6]  when pData[2] == 1
};
// Updates only the fields the record carries; false for an unknown pData[2].
bool DecodeAppConnectPss(const uint8_t* data, uint16_t len, AppConnectCoding* state);

bool DecodeCarAdaptation(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len, CarAdaptation* state);
int CarHeadlineTemperature(const CarStatus& car, bool ignition);
unsigned CarHeadlineBranch(const CarStatus& car, bool ignition);
bool DecodeCarStatus(const uint8_t* data, uint16_t len, CarStatus* state);
// Stock 0x000b6db8: computes climate function availability (+0x674..+0x697) from FSG, adaptation, speed and ignition.
void UpdateClimateFunctionList(CarStatus* car, const CarAdaptation& adapt, bool ignition);
// Stock 0x000b7710: computes climate display mode (1..4, +0x69c).
uint32_t ComputeClimateDisplayMode(uint8_t powerState, uint8_t callNum, uint8_t audioMode,
                                   bool standbyClock, bool screenOff);
// Stock 0x000b7970 / 0x000b7bfc: portable climate timer date/weekday computation.
void DecodeClimateTimerMode0(const uint8_t raw[6], int nowYear, int nowMonth, int nowDay,
                             int nowHour, int nowMinute, CarStatus::ClimTimer* out);
void ComputeClimateTimerNextDate(uint8_t minute, uint8_t hour, uint8_t weekday,
                                 int nowYear, int nowMonth, int nowDay,
                                 int nowHour, int nowMinute, CarStatus::ClimTimer* out);
// SafeCode region-2 guards (0x00053020, 0x000530e4, 0x00053d94, 0x001c5a90).
bool SafeCodeSuppressesScreen(uint8_t lockState, int regionMode, uint8_t scrId);
bool SafeCodeAllowsPopup(uint8_t lockState, int regionMode, uint8_t popId);
bool SafeCodeSuppressesExlap(uint8_t lockState, int regionMode);
// OPS availability (0x000afbe4) and sensor layout (0x000b1ec0: 0=4K, 1=8K, 2=360).
bool IsOpsAvailable(uint8_t platform, const CarStatus& car, const CarAdaptation& adapt, bool ignition);
int GetOpsSensorLayout(const CarStatus& car);
// FPA driving-profile availability (0x000afcc0).
bool IsFpaAvailable(const CarStatus& car, const CarAdaptation& adapt, bool ignition);

// BAP environment status (0xA2:0x05), VBAPProxy::RecieveVmfMsg 0x000b9970.
struct BapExtTemp {
    int16_t temp_half_c;  // pData[1] - 100: raw is (C + 50) * 2
    uint8_t unit_f;       // pData[2]
    bool invalid;         // pData[3] == 1 or pData[1] == 0
    bool night_mode;      // pData[5] != 0
};
bool DecodeBapEnvStatus(const uint8_t* data, uint16_t len, BapExtTemp* out);

// Audio manager status (group 0x3F), VAudioProxy::RecieveVmfMsg 0x00049f24.
// pData[0] == 0x00 is AUDIO_AM_PRIMARY_VOLUME_STATUS, 0x04 is
// AUDIO_AM_HMI_MUTE_STATUS; stock does not check the sub id.
struct AudioVolumeStatus {
    uint8_t active;      // volume: pData[1] (+0x16)
    uint8_t primary_p2;  // volume: pData[2] (+0x3a)
    uint8_t primary_p3;  // volume: pData[3] (+0x39)
    uint8_t mute_p2;     // mute:   pData[2] (+0x33)
    uint8_t mute_p3;     // mute:   pData[3] (+0x34)
    bool muted;          // mute:   pData[1] (+0x32)
};
// Updates only the volume or the mute fields; false for any other pData[0].
bool DecodeAudioVolumeOrMute(const uint8_t* data, uint16_t len, AudioVolumeStatus* state);

// Group 0x3f raw values, indexed by selector. 0x19 also carries announcement
// volume (TX 0x1c). Keep the 24-bit 0x15 result intact.
struct AudioSettings {
    int value[0x1d];
};
bool DecodeAudioSetting(const uint8_t* data, uint16_t len, AudioSettings* settings);
uint8_t BuildAudioRequest(uint8_t selector, uint8_t value, uint8_t operation, uint8_t (&msg)[8]);
bool AudioClickEnabled(bool touch_tone, uint8_t hmi_run);
enum AudioVolumeAction { kAudioNoAction, kAudioPause, kAudioResume, kAudioReleaseIpod };
AudioVolumeAction AudioVolumeTransition(uint8_t channel, uint8_t volume, uint8_t play_mode,
                                       uint8_t mute, bool pause_mute, uint8_t* resumed, bool* paused);

// The media side of an AUDIO_AM_HMI_MUTE_STATUS (VAudioProxy::RecieveVmfMsg
// 0x00049f24): set_play_mode is the VMediaProxy::SetHmiPlayMode argument
// (-1 none), pause a ControlHMIPlayMode(0, 0, 0). prev_* are the stored
// +0x32 / +0x33 before the message; volume is +0x16, ipod_status
// VMediaProxy +0x10, pause_mute_flag +0x45. Name is ours.
// TODO(phase3i): CarPlay / Android Auto / MirrorLink notifications.
struct AudioMuteMediaReaction {
    int set_play_mode;
    bool pause;
};
AudioMuteMediaReaction DecideAudioMuteMediaReaction(bool prev_muted, uint8_t prev_mute_p2, uint8_t hmi_mute,
                                                    uint8_t mute, uint8_t audio_mode, uint16_t volume,
                                                    uint8_t ipod_status, bool pause_mute_flag, uint8_t secondary = 0);

// VDisplayProxy::SetMainPage (0x00054fcc) audio source -> logical main page
// (table 0x003f3ac4 for sources 3..16, Tuner page 1 otherwise).
int MainPageForAudioSource(int audio_src);
// VDisplayProxy::InsertPage (0x00054314) logical page -> IGDT screen id
// (table 0x003f3850); 0 for a page past the table.
uint8_t ScreenForPage(int page_id);
// The IGDT screens VPageManager::ShowPage builds a page for in phase 2
// (0xf9 Tuner, 0x04 App-Connect idle, 0x03 App-Connect info) and the
// ported phase-3 pages (0xfa Tuner setup, 0xfb Station list, 0xfc Station
// update). ShowPage gates its switch on this list; every other screen is
// not ported yet.
bool ScreenHasPhase2Page(uint8_t scr_id);
// True when InsertPage can show the page in phase 2: its table screen is in
// kPhase2PageScreens. False for MirrorLink (10), which stock handles in its
// own branch and never maps through the table, for pages whose screen is
// phase 3 (e.g. 2 -> 0x52 media, 8 -> 0x02 App-Connect menu) and for pages
// without a screen (table value 0 or out of range).
bool PageHasPhase2Screen(int page_id);
// What VDisplayProxy::InsertPage does with a page request in phase 2. Name
// is ours (no stock counterpart: stock has every page).
enum Phase2PageAction {
    kPhase2PageShow = 0,      // show *show_page (= page_id)
    kPhase2PageFallBack = 1,  // show *show_page (= Tuner page 1) instead
    kPhase2PageIgnore = 2     // leave the page stack and the page state alone
};
// A main page (1..9) without a phase-2 screen falls back to the Tuner page
// while no main page is up yet (last_main_page == 0, g_lastMainPage) and is
// ignored once one is; MirrorLink (10) and the other pages without a phase-2
// screen are ignored. *show_page is written only for show / fall back.
Phase2PageAction ResolvePhase2Page(int page_id, int last_main_page, int* show_page);

// The start-up gate of the RUN / TEMP_ON / IGN branch of PA_OUT_MODE_CHG
// (VPowerProxy::RecieveVmfMsg 0x0005bab4, LAB_0005d7e4 and the audio-mode
// check after it), lifted out so the boot ordering can be host-tested.
struct PowerRunFlags {
    uint8_t startup_state;  // VPowerProxy +0x06: 1 = WS_IDLE / not yet started, 2 = startup done
    uint8_t hmi_run;        // VPowerProxy +0x04
    uint8_t running_init;   // VPowerProxy +0x16
};
enum PowerRunAction {
    kPowerRunIgnored = 0,     // dropped; flags unchanged
    kPowerRunNoAudioYet = 1,  // hmi_run is now 1, but no audio mode: no page
    kPowerRunShowMainPage = 2 // build the audio connection, recover the main page
};
// Applies the gate to `flags` (hmi_run / running_init) and says what follows.
PowerRunAction EvaluatePowerRunMode(PowerRunFlags* flags, uint8_t audio_mode);

// pwr_agent wake-state notify (group 0x6e sub 200, data[0]) in
// VPowerProxy::RecieveVmfMsg 0x0005bab4.
enum { kWakeStateIdle = 1, kWakeStateRunning = 2 };
// Applies WS_IDLE / WS_RUNNING to `flags`; true for WS_RUNNING, whose cascade
// re-reads the App-Connect PSS coding (0x003476a8) and asks the VIP for its
// audio mode (VAudioProxy::OnGetAudioModeFromVIP 0x0004776c); the 0x81 answer
// leads to a fresh RUN, which sets hmi_run again.
bool ApplyPowerWakeState(PowerRunFlags* flags, uint8_t wake_state);
// VAudioProxy::OnGetAudioModeFromVIP 0x0004776c: group 0x8f, sub 0x27, length 1, payload 2.
extern const uint8_t kGetAudioModeFromVipMsg[5];

// PSS read reply (group 0x72, sub 0xc9) in VPSSProxy::RecieveVmfMsg
// 0x001c5a90: pData[0] = block, pData[1] = status.
enum { kPssReadReplySub = 0xc9, kPssBlkSystemSetupNew = 0x4b };
enum PssReadOutcome {
    kPssReadIgnored = 0,  // status 1, 4 or >= 10: no action
    kPssReadOk = 1,       // status 0
    kPssReadFailed = 2    // status with a bit in 0x3ec (2, 3, 5..9)
};
PssReadOutcome ClassifyPssReadStatus(uint8_t status);
// Region chosen when the HMI_SYSTEM_SETUP_PSS_NEWBLK read fails: 1 unless the
// App-Connect coding (VAppConnectProxy::GetRegionMode 0x00347498) is region
// mode 2, then 0xff on platform type 1 (VPowerProxy +0x83), else 0.
uint8_t SetupNewBlkFailedRegion(int region_mode, uint8_t platform_type);
// Region -> language as VDisplayProxy::SetRegion 0x000509b0 decides it;
// false when that region leaves the language unchanged. `country` is the BAP
// vehicle country (VBAPProxy 0x000b1fd4, 0 when not valid).
bool RegionToLanguage(uint8_t region, int region_mode, uint8_t country, int* lang);
// Zero means the platform or coding suppresses the BAP command.
uint8_t BapLanguageCode(int lang, int region_mode, uint8_t platform);
bool VehicleLanguageChanged(int region, int mode, uint8_t valid, uint8_t country, int current, int* lang);
// pss handle_pss_read_req (pss 0x9a78) answers status 10 while its NVM data
// is not loaded yet (DAT_0002b8b2 == 0: cleared by pss_nvm_mgr_cold_reset
// 0xb310, set once the VIP warm-RAM backup is processed, 0xb54c).
// DEVIATION: ours starts earlier than stock and can ask that early. Stock
// (VPSSProxy::RecieveVmfMsg at 0x001c5a90) ignores status 10, so ours
// re-sends the 0x4b read up to kSetupReadMaxRetries times, kSetupReadRetryMs
// apart (10 s in all, slow hardware included), per fresh request.
enum { kPssStatusNotReady = 10, kSetupReadMaxRetries = 50, kSetupReadRetryMs = 200 };
// True when a 0x4b read reply with `status` should be retried after
// `retries_done` re-sends. Name is ours.
bool ShouldRetrySetupRead(uint8_t status, int retries_done);
// Retry bookkeeping of one setup-read episode (VPSSProxy, VMF thread only).
// Names are ours.
struct SetupReadRetryState {
    int retries;   // re-sends scheduled since the last reset
    bool gave_up;  // the bound was reached (logged once)
};
enum SetupReadRetryStep {
    kSetupReadNoRetry = 0,     // nothing to do (a real answer, or already gave up)
    kSetupReadRetryFirst = 1,  // schedule a re-send; the first of this episode
    kSetupReadRetry = 2,       // schedule a re-send
    kSetupReadGiveUp = 3       // bound reached: log once, stop re-sending
};
// A fresh OnSendPSSReadSystemSetupStatusRequest starts a new episode.
void ResetSetupReadRetry(SetupReadRetryState* state);
// Next step for a 0x4b read reply with `status`. Any status but 10 ends the
// episode and resets the state, so a later status 10 retries again.
SetupReadRetryStep OnSetupReadReply(SetupReadRetryState* state, uint8_t status);
// VPSSProxy::OnSendPSSReadSystemSetupStatusRequest 0x001c3ce0.
extern const uint8_t kPssReadSystemSetupMsg[10];
// 0x72:c9 reply = block, status, client tag, BE offset, BE size, payload.
enum { kSetupReplyBytes = 7 + 20, kSetupWriteBytes = 4 + kSetupReplyBytes, kTouchToneIndex = 7 + 2 };
bool IsCompleteSetupReply(const uint8_t* data, uint16_t len);
enum SetupField { kSetupBrightness = 8, kSetupTouchTone = kTouchToneIndex, kSetupClock = 10, kSetupRegion = 11, kSetupKeyboard = 12,
                  kSetupPhoneFlag = 13, kSetupActive = 22, kSetupAppFlag = 23 };
bool FactoryResetAvailable(int row, bool phone_available, bool calling, bool app_available, bool connected);
extern const uint8_t kFactoryMedia[4], kFactorySound[6], kFactoryPhone[4];
extern const uint8_t kFactoryBtName[51], kFactoryRadioName[13], kFactoryPreferList[731], kFactoryCmList[514];
bool ValidSetupField(SetupField field, uint8_t value);
bool FailedSetupWrite(uint8_t sub, const uint8_t* data, uint16_t len);
bool BuildPssSetupWrite(const uint8_t* data, uint16_t len, SetupField field, uint8_t value,
                        uint8_t (&out)[kSetupWriteBytes]);
bool DecodeExlapReply(const uint8_t* data, uint16_t len, bool* enabled);
bool BuildPssWriteTouchTone(const uint8_t* data, uint16_t len, bool enabled, uint8_t (&out)[kSetupWriteBytes]);
extern const uint8_t kPssReadMediaSubfolderMsg[10];
// VPSSProxy::OnSendPSSWriteMediaSubfolderincRequest 0x001c4048: writes the
// media "including subfolders" flag (PSS block 0x4f) as {01, value}.
void BuildPssWriteMediaSubfolderincMsg(uint8_t value, uint8_t out[12]);

// AM/FM tuner notifications (group 0x6f, sub 0), VAMFMProxy::RecieveVmfMsg
// 0x000ae28c. data[0] is the item; `out` holds the payload after it, so out[i]
// is stock param_4[i + 1]. Payload offsets below index `out`.
//
// The PS loop of 0x000ae28c: trailing spaces -> NUL, leading spaces dropped, NUL-padded to 8.
void NormalizeTunerPs(uint8_t ps[8]);
// Payload sizes: 0x3d status / 0x3e band changed, 0x3f preset matrix, 0x3b
// tuner monitor, 0x42 parameter block.
enum { kAmfmStatusLen = 0xe, kAmfmPresetsLen = 0x48, kAmfmInfoLen = 0x18, kAmfmExtLen = 0x20 };
// 0x44 band limits (copied to proxy +0x40) and 0x43 seek mode (proxy +0x3a).
enum { kAmfmBandLimitsLen = 10, kAmfmSeekModeLen = 1 };
// 0x40 station list: [list_band (1 = FM, 2 = AM), n x 12-byte entries], PS at
// entry +3. The stock VIP sends a 12-byte header record and up to 35
// stations, 1 + 36 * 12 = 0x1b1 bytes, the largest payload; `out` must hold
// kAmfmListMaxLen bytes.
enum { kAmfmListEntryLen = 12, kAmfmListMaxEntries = 36, kAmfmListMaxLen = 1 + 36 * 12 };
// Status layout: [0..1] freq (LE), [2..9] PS, [10] band (0..2 FM, 3..5 AM),
// [11] active preset, [12] tuner state, [13] 0.
enum { kAmfmStatusPs = 2, kAmfmStatusBand = 10, kAmfmStatusPreset = 11, kAmfmStatusState = 12 };
// data[0] is the item. Copies min(len - 1, size(item)) payload bytes, zero-fills to size(item),
// normalises PS fields (0x3d: ps at +2 when [10] < 3; 0x40: each entry +3, whole entries
// only). The 0x3b PS (+2) is left as received: VAMFMProxy::RecieveVmfMsg trims it only
// while the ETM tuner setup value (0x00207eb4) is 1. Returns false for NULL/empty input and for the 0x3d drop rule
// (proxy_state 0x0c/0x0d and [12] - 0x0c < 2).
// proxy_state is the tuner state of the last kept status (VAMFMProxy +0x14).
// 0x40 keeps only whole entries (at most kAmfmListMaxEntries) and normalises
// them only for an FM list ([0] == 1); 0x3c / 0x41, which stock forwards
// unread, are copied up to kAmfmListMaxLen. Items stock does not handle
// (outside 0x3b..0x44) return false: stock neither stores nor forwards them.
// `out` is unspecified when false is returned.
bool DecodeAmfmMsg(const uint8_t* data, uint16_t len, uint8_t proxy_state, uint8_t* out, uint16_t* out_len);

// Phase 3g Task 2: System popup trigger evaluators (portable non-Qt logic).
// BEM battery low / shutdown warnings (VBAPProxy 0x000b7130 / 0x000b71f4).
struct BatteryWarningState {
    uint8_t warn1;     // +0x5a2 -> popup 0x6b (screen 0xbe)
    uint8_t warn2;     // +0x5a3 -> popup 0x64 (screen 0x93)
    uint8_t last_ign;  // +0x5a4
};
struct BatteryWarningAction {
    bool close_6b;
    bool close_64;
    bool show_6b;
    bool show_64;
};
BatteryWarningAction EvaluateBatteryLowWarning(
    BatteryWarningState* state, uint8_t power_state, uint8_t platform_type,
    uint8_t ignition, uint8_t warn1, uint8_t warn2,
    bool safecode_locked_region2, bool scr_be_shown, bool scr_93_shown);

// VIP temperature warning & display protection (VPowerProxy 0x0005bab4 sub 7).
struct VipTempAction {
    bool show_69;
    bool show_6a;
    bool show_6d;
    bool close_69;
    bool close_6a;
    bool close_6d;
    bool turn_off_backlight;
    bool restore_backlight_check;
    bool reset_media_temp_ui;
};
VipTempAction EvaluateVipTemperature(
    uint8_t* prev_temp_state, uint8_t* temp_protect,
    int16_t disp_temp, uint8_t temp_state,
    bool pop_69_shown, bool pop_6a_shown);

// Climate error popup 0x65 (VBAPProxy::showClimateErrorPOP 0x000b80f4).
bool ShouldShowClimateErrorPopup(uint8_t platform_type, uint8_t fsg_id,
                                 uint8_t fsg35_status, uint8_t fsg35_detail,
                                 uint8_t climate_err_once_flag);

// OPS error popup 0x66 (VBAPProxy::showOpsErrorPOP 0x000b8180).
bool ShouldShowOpsErrorPopup(uint8_t fsg_id, uint8_t status, uint8_t detail,
                             uint8_t ops_err_once_flag);

// Phase 3g Task 3: SafeCode anti-theft helpers (portable non-Qt logic).
// PSS block 0x58 password decode (VPSSProxy 0x001c5a90).
bool DecodeSafeCodePasswordPss(const uint8_t* data, uint16_t len, char out[5]);
// Exact VMF TX frame builders for SafeCode PSS/VIP commands.
void BuildSafeCodeRemainingAttemptWrite(uint8_t attempts, uint8_t out[12]);
void BuildSafeCodeAssemblyUnlockWrite(uint8_t enable, uint8_t count, uint8_t out[13]);
void BuildSafeCodeShutdownRadioMsg(uint8_t out[6]);
void BuildSafeCodeDisableHourModeMsg(bool disable, uint8_t out[6]);

enum SafeCodePinResult {
    kSafeCodePinMatch = 0,
    kSafeCodePinWrong = 1,
    kSafeCodePinWrongLock = 2,
};
// VSystemSafecodeInputPage::OnOkClicked (0x0037d034).
SafeCodePinResult EvaluateSafeCodePinSubmit(const char* entered, const char* expected,
                                            uint8_t* remaining_attempts);

struct SafeCodeAssemblyAction {
    bool unlock;
    bool sync_pss;
};
// VPowerProxy::RecieveVmfMsg 0x74:0x01 0x83 assembly-line key unlock (0x0005bab4).
SafeCodeAssemblyAction EvaluateSafeCodeAssemblyUnlock(uint8_t key_code, uint8_t* key_flag,
                                                      uint8_t* enable, uint8_t* count);

// Phase 3h Task 1: Service Mode / SWDL (0xBD/0xBE), Diag/EOL (0xA0/0xA1/0x73), and ETM portable helpers.
void BuildServiceSWDownloadModeMsg(uint8_t mode, uint8_t out[5]);
// Stock opt/hmi 0x00201744 & opt/sysupdate 0x00018358 use VMF 0xBD:0x06.
void BuildServiceSystemUpdateEntryMsg(uint8_t mode, uint8_t out[5]);
void BuildServiceReleasePackageMsg(uint8_t idx, uint8_t out[5]);
void BuildServiceUpdateStartMsg(uint8_t out[4]);
void BuildServiceUpdateExitMsg(uint8_t out[4]);
void BuildServiceRadioMonitorTypeMsg(uint8_t type, uint8_t out[6]);
bool BuildServiceScreenShotMsg(bool projection_active, const uint8_t* path, uint8_t path_len,
                               uint8_t out[256], uint16_t* out_len);

enum ServiceRxAction {
    kServiceRxIgnore = 0,
    kServiceRxBeep,
    kServiceRxSwdlInfo0,
    kServiceRxSwdlInfo1,
    kServiceRxSwdlInfo2PushE4,
    kServiceRxSwdlExitPushE2,
    kServiceRxSwdlAbortPushE2,
    kServiceRxSwdlDetail,
    kServiceRxSwdlReleasePkg1,
    kServiceRxSwdlReleasePkg2,
    kServiceRxSwdlClearProgress,
    kServiceRxSwdlProgress,
};

struct ServiceRxEvent {
    ServiceRxAction action;
    uint8_t progress;         // clamped 0..100 for kServiceRxSwdlProgress
    uint8_t text_len;         // capped to target buffer limit
    uint8_t text[101];        // NUL-terminated copy
    uint8_t pkg_slot;         // 0 or 1 for release package records
    bool set_update_btn_flag; // stock sets +0x10111 = 1 on 0xbe:0x01 data[0]==3
};
bool DecodeServiceVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                         ServiceRxEvent* out);

struct DiagThresholdState {
    uint8_t speed_limit;     // +0x80
    uint8_t speed_hyst;      // +0x81
    uint8_t carmenu_limit;   // +0x82
    uint8_t carmenu_hyst;    // +0x83
    uint8_t bt_limit;        // +0x84
    uint8_t bt_hyst;         // +0x85
    bool invalid;            // any limit < hysteresis (0x001fdcd4)
};
bool DecodeDiagThresholds(const uint8_t* data, uint16_t len, DiagThresholdState* out);
bool DecodeDiagEngineeringMode(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                               uint8_t* out);
uint8_t DiagMapRegionFromBrand(uint8_t raw);
uint8_t DiagMapMlCountryCode(int region_mode, uint8_t raw);
void DecodeDiagMmiLangMask(uint8_t mask, uint8_t out[5]);

struct DiagDisplayTestState {
    uint8_t status;           // +0x0b (0 = idle, 0xc0 = active)
    uint8_t color;            // +0x11
    uint8_t sub_pattern;      // +0x12
    uint8_t pattern;          // +0x13 (1..9)
    bool show_screen_59;      // queued InsertPage(0x14) -> screen 0x59
    bool close_screen_59;     // queued RemovePage(0x59)
};
bool DecodeDiagDisplayTestCmd(const uint8_t* data, uint16_t len, bool disp_ready,
                              DiagDisplayTestState* out);

struct DiagEolState {
    uint8_t status;           // +0x06 (default 0x0d)
};
uint8_t StepDiagEolStatus(int step_mode, DiagEolState* state);

// Phase 3h Task 3: Diag Display Test (0x25/0x59) & EOL Test (0x27/0x28) helpers.
uint8_t DiagDisplayTestNextStyle(uint8_t style);
bool DiagDisplayTestTick(uint8_t* style, uint8_t* ticks, uint8_t* out_state);
int DiagMqbDisplayTestStateIndex(uint8_t pattern);
void BuildDiagEolResponse(uint8_t hdr0, uint8_t hdr1, uint8_t status, uint8_t out[5]);
void BuildDiagStatusResponse0x14(uint8_t key_status, uint8_t disp_status, uint8_t bt_status,
                                 uint8_t hdr0, uint8_t hdr1, uint8_t out[6]);
void BuildDiagTouchCheckResponse(bool touched, uint8_t out[8]);
enum DiagTouchTimerAction {
    kDiagTouchTimerNone = 0,
    kDiagTouchTimerStart,
    kDiagTouchTimerStop
};
bool StepDiagTouchCheck(uint8_t platform_type, int32_t touch_state, bool timer_active,
                        DiagTouchTimerAction* timer_action, uint8_t out_msg[8]);
bool UpdateDiagTouchState(int32_t gesture, uint32_t count, const int32_t state[3],
                          int32_t* touch_state);
void BuildBapEolResponse(uint8_t type, uint8_t ok, uint8_t out[6]);

struct BapEolAction {
    bool send_resp;
    uint8_t resp_type;
    uint8_t resp_ok;
    bool push_screen_27;
    bool close_screen_27;
    bool push_screen_28;
    bool update_eol_type;
    uint8_t eol_type;
    bool update_lcd_style;
    uint8_t lcd_style;
    bool update_pattern;
    uint8_t pattern;
    bool update_gesture;
    uint8_t gesture;
};
bool DecodeBapEolCmd(uint8_t sub, const uint8_t* data, uint16_t len, BapEolAction* out);

int EolTestStyleStateIndex(uint8_t style);
int EolTestPatternStateIndex(uint8_t pattern);
uint8_t EolTestAutoCyclePattern(uint32_t ticks);
uint8_t EolTouchPanelTagBit(uint32_t tag);
bool EolTouchBlocked(uint8_t diag_mode, uint8_t eol_touch_block);
bool ShouldSwallowHardKeyForDiag(uint8_t diag_mode, uint8_t eol_touch_block);

// Portable backing store for VServiceData (0x001e3ed8).
struct ServiceDataState {
    uint8_t release_pkg_len[2];       // +0x08, +0x6d
    uint8_t release_pkg[2][101];      // +0x09..+0x6c, +0x6e..+0xd1 (max 100 chars + NUL)
    uint8_t swdl_detail_len;          // +0xd2
    uint8_t swdl_detail[100];         // +0xd3..+0x135 (max 99 chars + NUL)
    uint8_t info_len[3];              // +0x136, +0x176, +0x1b6
    uint8_t info[3][63];              // max 62 chars + NUL
    uint32_t eng_ps[8];               // +0x1f8..+0x217 (8 PS chars widened to UTF-32)
    uint8_t service_mode_cursor_pos;  // +0x21c
    uint8_t radio_monitor_cursor_pos; // +0x21d
    uint8_t select_release_cursor_pos;// +0x21e
    uint8_t cursor_flag;              // +0x21f
    uint8_t download_type;            // +0x220
    uint8_t show_page_mode;           // +0x221
    uint8_t fm_am_input_rre;          // +0x222 (default 1)
    uint8_t all_show_input_title_type;// +0x223
    uint8_t fm_am_show_type;          // +0x224
    uint8_t audio_channel_backup;     // +0x225
    uint8_t download_text_type;       // +0x226
    uint8_t release_number;           // +0x227 (default 2)
    uint16_t eng_frequency;           // +0x228 (default 0x28c8)
    uint16_t signal_quality;          // +0x22a (default 50)
    uint8_t multipath;                // +0x22c
    uint8_t nk;                       // +0x22d
    uint8_t antenna;                  // +0x22e
    uint8_t field_strength;           // +0x22f (default 35)
    uint8_t swdl_progress;            // +0x230 (0..100)
    uint8_t swdl_progress_flag;       // +0x231
    uint8_t fm_am_input_title_type;   // +0x232
    uint8_t tuner_engineer_info_type; // +0x233
    int32_t fm_am_input_mode;         // +0x234
    uint8_t mode_input_title_type;    // +0x238
};
void ServiceDataInit(ServiceDataState* state);
void ServiceDataSetProgress(ServiceDataState* state, uint8_t progress);
void ServiceDataSetInfo(ServiceDataState* state, uint8_t slot, const uint8_t* src, uint16_t len);
void ServiceDataSetDetail(ServiceDataState* state, const uint8_t* src, uint16_t len);
void ServiceDataSetReleasePkg(ServiceDataState* state, uint8_t slot, const uint8_t* src, uint16_t len);
bool DecodeServiceRadioMonitor(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len,
                               ServiceDataState* state, bool update_field_strength,
                               bool* is_full_status);
uint16_t ServiceSwdlProgressWidth(uint8_t progress);
uint16_t ServiceFmAmFieldWidth(uint8_t field_strength);

// Portable backing store for VETMData (0x00207bfc).
struct EtmSettingData {
    uint8_t bytes[0x1a];
};
struct EtmBtInquiryEntry {
    uint8_t bytes[0x90];
};
struct EtmDataState {
    int32_t radio_monitor_type;            // +0x00 (default 2)
    int32_t adjust_value_type;             // +0x04 (default 6)
    EtmSettingData setting_data;           // +0x08 (0x1a bytes)
    EtmBtInquiryEntry bt_inquiry[30];      // +0x30 (0x10e0 bytes)
    int32_t bt_inquiry_count;              // +0x1110
    uint32_t bt_devices_selected_index;    // +0x1114
    uint8_t power_speller_type;            // +0x1118
};
void EtmDataInit(EtmDataState* state);
void EtmDataSetSetting(EtmDataState* state, const EtmSettingData* data);
void EtmDataGetSetting(const EtmDataState* state, EtmSettingData* out);
bool EtmDataSetBtInquiry(EtmDataState* state, const EtmBtInquiryEntry* entry);
int EtmDataGetBtInquiry(const EtmDataState* state, EtmBtInquiryEntry out[30]);

// Task 4: ETM root, version, software, audio & sound pure helpers.
uint8_t EtmMainTargetScreen(int row);
uint8_t EtmSoftwareTargetScreen(int row);
bool EtmRadioMonitorDisabled(uint8_t audio_mode, uint8_t bt_call_num, int carplay_state);
bool EtmSoftwareRowVisible(int row, int region_mode, bool ml, bool cp, bool aa);
void EtmFormatSignedToneOffset(int raw_value, char out[16]);
void EtmFormatGalaSpeedKmh(uint16_t raw_speed, char out[24]);
void EtmFormatMicLevelMv(int32_t mv, char out[24]);
const char* EtmYesNo(uint8_t flag);

// Task 5: ETM radio/tuner monitor, speller, special setup & adjust pure helpers.
bool EtmSpellerInputAllowed(const char* current, const char* ch);
bool EtmValidateSpellerFreq(const char* text, bool is_am, int region_mode,
                            const uint8_t band_limits[kAmfmBandLimitsLen], uint16_t* parsed_out);
bool EtmSpecialSetupStep(uint8_t setting[0x1a], int param_id, bool inc, uint8_t* off_station_idx);
struct EtmAdjustSpec {
    int32_t value;
    int32_t min_val;
    int32_t max_val;
    int32_t step;
};
bool EtmAdjustLoadSpec(int type, const uint8_t setting[0x1a], EtmAdjustSpec* out);
bool EtmAdjustApplyStep(int type, EtmAdjustSpec* spec, bool inc, uint8_t setting[0x1a]);
int EtmRadioMonitorCo(uint8_t b21, uint8_t b22);
const char* EtmRadioMonitorAnt(uint8_t ant);
const char* EtmRadioMonitorIb(bool is_am, uint8_t ib);
int EtmBuildItem32Frame(const uint8_t setting[0x1a], uint8_t out[5 + 0x1a]);

// Task 6: ETM hardware, HMI look-feel, touch test, power & drive-level pure helpers.
bool EtmValidatePowerSpellerValue(uint8_t type, const char* text, uint16_t* out);
int EtmBuildPowerTimerSetFrame(uint8_t type, uint16_t value, uint8_t out[7]);
int EtmBuildPowerTimerGetFrame(uint8_t type, uint8_t out[5]);
bool EtmValidateDriveLevel(const char* text, uint8_t* out);
int EtmBuildAaOptionFrame(uint8_t opt1, uint8_t opt2, uint8_t drive_level, uint8_t out[14]);
void EtmFormatHardwareTime(uint8_t f0, uint8_t f1, int year, int mon, int mday,
                           int hour, int min, int sec, char out[32]);
bool EtmIsPictureFilename(const char* name);
void EtmFormatTouchCoord(char axis, int32_t coord, char out[24]);

// Task 7: ETM Bluetooth, Car, Telephone & Media pure helpers.
void EtmFormatBtMac(const uint8_t entry[0x90], char out[20]);
void EtmFormatBtDeviceLabel(const uint8_t entry[0x90], char out[128]);
const char* EtmBtErrorLabel(uint8_t is_cfm, uint8_t code);
void EtmFormatBtErrorTimestamp(const uint8_t today_ymd[3], const char* raw_ts, char out[24]);
const char* EtmBtTelStatus(bool powered, bool has_paired, bool hfp_connected);
void EtmFormatBtCall1(const uint8_t raw_call[0xf8], char out[128]);
const char* EtmBtOperatorString(bool roaming, uint8_t service, const char* op_name);
void EtmFormatCarSpeed(uint16_t raw_speed, char out[24]);
void EtmFormatCarBattery(uint16_t tenths_v, char out[24]);
const char* EtmMediaTypeName(uint8_t code);
const char* EtmMediaCategoryName(uint8_t code);
const char* EtmMediaErrorName(uint8_t code);
const char* EtmMediaCodecName(uint8_t code);
const char* EtmMediaChannelName(uint8_t code);
void EtmDecodeMediaRecord(const uint8_t raw[7], uint8_t* dev, uint8_t* codec,
                          uint16_t* samplerate, uint16_t* bitrate, uint8_t* channel);

// Task 8: ETM App-Connect / Projection diagnostics pure helpers.
void EtmFormatAaDriveLevelBits(uint8_t mask, char out[6]);
const char* EtmMirrorLinkCertName(uint32_t cert);
bool EtmMirrorLinkShowOptions(int region_mode);
uint32_t EtmProjectionThemeColor(int region_mode, int platform_type);

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_PROXY_DECODERS_H
