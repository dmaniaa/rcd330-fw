// Stock source: display/page/etm/vetmtunerspecialsetup.cpp
//
// Screen 0x4a: ETM Tuner Special Setup scrollable parameter list (18 rows).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSPECIALSETUP_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSPECIALSETUP_H

#include <stdint.h>

#include <vector>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class Scrollbar;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VETMTunerSpecialSetupPage : public VBasePage {
    Q_OBJECT
public:
    VETMTunerSpecialSetupPage();
    virtual ~VETMTunerSpecialSetupPage();

    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackButton(Item*, int32_t, int32_t, int32_t);
    void OnListButton(Item* item, int32_t, int32_t, int32_t);
    void OnLeftButton(Item* item, int32_t, int32_t, int32_t);
    void OnRightButton(Item* item, int32_t, int32_t, int32_t);

private:
    void InitScreen();
    void UpdateSpecialSettingInfo();
    void RefreshScreen();
    void AdjustParam(int param_id, bool inc);

    uint8_t m_if_auto;                                              // +0x7c
    uint8_t m_measure;                                              // +0x7d
    uint8_t m_ch_eq;                                                // +0x7e
    uint8_t m_refresh_pending;                                      // +0x7f
    uint8_t m_if_bw;                                                // +0x80
    uint8_t m_hc_static;                                            // +0x81
    uint8_t m_hc_dynamic;                                           // +0x82
    uint8_t m_ms_transition;                                        // +0x83
    uint8_t m_soft_mute;                                            // +0x84
    int8_t m_off_station;                                           // +0x85
    uint8_t m_limiter;                                              // +0x86
    uint8_t m_agc_mapped;                                           // +0x87
    uint16_t m_ms_blending;                                         // +0x88
    uint8_t m_q_in;                                                 // +0x8c
    uint8_t m_q_out;                                                // +0x8d
    uint8_t m_am_accept;                                            // +0x8e
    uint8_t m_noise_blanker;                                        // +0x8f
    uint8_t m_deemph;                                               // +0x91
    uint8_t m_off_station_idx;                                      // +0x9b
    uint8_t m_agc_raw;                                              // +0xba
    uint8_t m_agc_map[4];                                           // +0xbb..+0xbe
    STDPlusLogicalControlLibrary::CompositeItem* m_cursor;          // +0xc4
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;           // +0xc8
    STDPlusLogicalControlLibrary::StaticList* m_list;               // +0xcc
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_if_auto_btn; // +0xd0
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_measure_btn; // +0xd4
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_ch_eq_btn;   // +0xdc
    STDPlusLogicalControlLibrary::IgdtButton* m_timer_btn;          // +0xe0
    std::vector<STDPlusLogicalControlLibrary::IgdtButton*> m_rows;       // +0xe4
    std::vector<STDPlusLogicalControlLibrary::IgdtButton*> m_left_btns;  // +0xf0
    std::vector<STDPlusLogicalControlLibrary::IgdtButton*> m_right_btns; // +0xf4
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSPECIALSETUP_H
