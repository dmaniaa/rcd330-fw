// Stock source: display/page/tuner/vtunermainpage.cpp (printlog file names).
//
// Radio main page (screen 0xf9, layer 0), the boot page. It owns
// VTunerMainPageImpl_ (m_pImpl_): the control bar (band, station list,
// manual tune, setup), the manual tune bar, prev / next, the presets bar,
// the station texts and the FM / AM push-up. The IGDT key handler of screen
// 0xf9 (IgdtKeyHandler, stock 0x00121884) drives the tune knob
// (RRE*Handler), RADIO (band change) and the seek / scan cancel keys.
//
// Threading: VDisplayTask thread only (timers, slots, IGDT key handler).
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERMAINPAGE_H

#include <stdint.h>

#include <QtCore/QTimer>

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Slider;
class VDynamicItem;
class VlpushupCtrl;
class VMultiTextCtrl;
class VSelectButtonCtrl;
class VTunerPresetsBar;
} // namespace STDPlusLogicalControlLibrary

class VTunerMainPage;

// Stock VTunerMainPageImpl_ (0x154 bytes). Offsets are stock's; member
// names are stock's where a log string gives them (m_pControlBar*,
// m_pTuneBar, m_pTuneIndi*, m_pPrev, m_pNext, m_pPresets, m_pPushUp), else
// ours.
class VTunerMainPageImpl_ {
public:
    explicit VTunerMainPageImpl_(VTunerMainPage* page);

    // Drawing from the station / presets copies (stock 0x0012226c /
    // 0x001232e4, impl as this).
    void UpdateStationInfo();
    void UpdatePresetsInfo();
    // Inlined in stock (names from their log strings).
    void ShowScan(bool scanning);
    void UpdateBankChanging();
    void UpdateFreqInfo();
    // Copies VTunerData's station info into m_station and handles the
    // tune-bar show timer (Start / Resume / ReceiveMsg). Name is ours.
    void CopyStationInfo();
    // Lowline platform, coding bit +0x88 and AM: drawing is skipped.
    bool IsDrawingLocked() const;
    uint16_t SliderPosToFreqForBand(int pos) const;

    VTunerMainPage* m_page;                                   // +0x00
    QTimer m_fast_timer;                                      // +0x04: 30 ms single shot, OnTuneFastTimeOut
    QTimer m_show_timer;                                      // +0x1c: 10 s, OnTuneShowTimeOut
    QTimer m_fresh_timer;                                     // +0x34: 32 ms, OnFreshInfoTimeOut
    uint8_t m_flag4c;                                         // +0x4c
    int32_t m_step_count;                                     // +0x50: knob detents not yet sent
    uint8_t m_station[kAmfmStatusLen];                        // +0x54: station info copy (+0x60 tuner state)
    uint8_t m_presets[kAmfmPresetsLen];                       // +0x62: presets copy
    uint8_t m_presets_shown[kAmfmPresetsLen];                 // +0xaa
    uint8_t m_flagf2;                                         // +0xf2
    uint8_t m_station_dirty;                                  // +0xf3: station copy not drawn yet
    uint8_t m_presets_dirty;                                  // +0xf4: presets copy not drawn yet
    int32_t m_valf8;                                          // +0xf8: -1
    int32_t m_valfc;                                          // +0xfc: -1
    uint8_t m_band_limits[kAmfmBandLimitsLen];                // +0x100
    STDPlusLogicalControlLibrary::VDynamicItem* m_pControlBar;       // +0x10c: 0 buttons, 1 tune bar
    STDPlusLogicalControlLibrary::VDynamicItem* m_pTuneBar;          // +0x110
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_pControlBarBand;  // +0x114
    STDPlusLogicalControlLibrary::IgdtButton* m_pControlBarSend;     // +0x118: station list
    STDPlusLogicalControlLibrary::IgdtButton* m_pControlBarManu;     // +0x11c
    STDPlusLogicalControlLibrary::IgdtButton* m_pControlBarSetup;    // +0x120
    STDPlusLogicalControlLibrary::IgdtButton* m_pTuneDown;           // +0x124
    STDPlusLogicalControlLibrary::IgdtButton* m_pTuneUp;             // +0x128
    STDPlusLogicalControlLibrary::IgdtButton* m_pTuneIndiBtn;        // +0x12c: slider knob
    STDPlusLogicalControlLibrary::Slider* m_pTuneIndi;               // +0x130
    STDPlusLogicalControlLibrary::IgdtButton* m_pPrev;               // +0x134
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_pNext;        // +0x138
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pStationText;      // +0x13c
    STDPlusLogicalControlLibrary::VMultiTextCtrl* m_pRadioText;      // +0x140
    STDPlusLogicalControlLibrary::VTunerPresetsBar* m_pPresets;      // +0x144
    STDPlusLogicalControlLibrary::VlpushupCtrl* m_pPushUp;           // +0x148: FM / AM push-up
    uint8_t m_has_station;                                    // +0x14c
    uint8_t m_flag14d;                                        // +0x14d
    uint8_t m_updating;                                       // +0x14e: igdtTask skips the show
    // DEVIATION: stock keeps the band-changing flag here (+0x14f); ours is a
    // volatile byte in tuner_band_flag.cpp so that VAMFMProxy's VMF thread
    // never touches a page object (see SetTunerBandChangingFlagFromVmf).
    uint8_t m_resumed;                                        // +0x150: set by Resume, cleared by Pause
    uint8_t m_flag151;                                        // +0x151: 1; 0 on lowline + coding flag
};

class VTunerMainPage : public VBasePage {
    Q_OBJECT
public:
    VTunerMainPage();
    virtual ~VTunerMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Always 0xf9 (stock 0x0011df50), also before InsertPage assigns it.
    virtual int GetScreenId() const;

    // Stock vtable slots 0x10c / 0x110 / 0x114: tune knob up / down and the
    // knob push (key 6) with its state.
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    bool IsTuneBarShow() const;
    void ShowManualTuneBar(bool show);
    bool IsPushUpShow() const;
    void HidePushUp();
    // mode 1: FM -> AM, 0: AM -> FM; no-op when already on that side.
    void ChangeTunerBand(int mode);
    void ChangeTunerBand();
    void SetTunerBandChangingFlag(uint8_t on);
    // VAMFMProxy::RecieveVmfMsg (VMF thread): SetTunerBandChangingFlag on
    // the 0xf9 page, if one is live, without the page mutex. Name is ours.
    // DEVIATION: stock finds the page in its unlocked stack (0x0002b8b8)
    // and writes impl +0x14f from the VMF thread; ours writes only the
    // flag (no page access, no lock, no wait).
    static void SetTunerBandChangingFlagFromVmf(uint8_t on);
    uint8_t IsTunerBandChanging() const;
    // igdtTask::OnTimeOut skips the show while this is set (+0x14e).
    bool IsUpdating() const;

    // IGDT key handler of screen 0xf9 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    // Slot signatures spell Item* as the control signals do (moc matches
    // the text).
    typedef STDPlusLogicalControlLibrary::Item Item;

private slots:
    // Stock moc order (0x003b3d74).
    void OnPushUpCtrlVisibilityChanged(Item* item);
    void OnUpdating();
    void OnTunePress(Item* item);
    void OnTuneLeave(Item* item);
    void OnTuneClicked(Item* item);
    void OnTuneLongPress(Item* item);
    void OnTuneValueChanged(int32_t iVal);
    void OnTuneBtnPress();
    void OnTuneBtnRelease();
    void OnTuneFastTimeOut();
    void OnTuneShowTimeOut();
    void OnFreshInfoTimeOut();
    void OnBankSwitcherPress();
    void OnBankIndexChanged(int32_t index);
    void OnPresetClicked(int32_t index, int32_t x, int32_t y, int32_t type);
    void OnPresetLongPress(int32_t index);
    void OnControlBarBandClicked();
    void OnControlBarStationListClicked();
    void OnControlBarManuClicked();
    void OnControlBarSetupClicked();
    void OnPushUpFMClicked();
    void OnPushUpAMClicked();
    void OnTuneSlidingIndiClicked();
    void OnTuneSlidingEnd(Item* item, int32_t iValue);

private:
    void TuneStep(int delta, const char* func, int line);
    void CopyTunerData();
    void RestartShowTimer();
    void ReceiveAmfmStatus(const uint8_t* st);

    VTunerMainPageImpl_* m_pImpl_;  // +0x68
    // +0x6c: cleared by Resume (0x0011ffdc); while set, ReceiveMsg redraws
    // the station text (0x0012226c).
    uint8_t m_flag6c;
};

#endif
