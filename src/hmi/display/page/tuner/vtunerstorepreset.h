// Stock source: display/page/tuner/vtunerstorepreset.cpp (printlog in 0x0017847c).
//
// Screen 0xfd: "Store: <station>" preset-slot picker pushed from
// VTunerStationListPage on long press. Shows the three 5-slot preset banks
// (auto-selecting the first bank with an empty slot), lets the user pick any
// slot to store the station via VAMFMProxy::OnPrestSetOpera + OnBandModeOpera,
// and closes itself.
//
// Threading: VDisplayTask (Qt main) thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTOREPRESET_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTOREPRESET_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class VTunerPresetsBar;
}

class VTunerStorePresetPage : public VBasePage {
    Q_OBJECT
public:
    VTunerStorePresetPage();
    virtual ~VTunerStorePresetPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    // Stock IGDT screen 0xfd key handler (0x00178404).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBankIndexChanged(int32_t bank);
    void OnPresetClicked(int32_t index, int32_t x, int32_t y, int32_t type);
    void OnPresetLongPress(int32_t index);
    void OnBtnBackClicked();

private:
    void UpdatePresetData();

    uint8_t m_status[kAmfmStatusLen];                            // +0x68
    uint8_t m_presets[kAmfmPresetsLen];                          // +0x76
    STDPlusLogicalControlLibrary::VTunerPresetsBar* m_pPresets;  // +0xc0
    uint8_t m_flag_c4;                                           // +0xc4
    STDPlusLogicalControlLibrary::IgdtButton* m_back_btn;        // +0xc8
    STDPlusLogicalControlLibrary::IgdtTextItem* m_head_freq;     // +0xcc
    uint8_t m_auto_select_bank;                                  // +0xd0
    uint8_t m_need_update_text;                                  // +0xd1
    uint8_t m_bank;                                              // +0xd2
};

#endif // RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTOREPRESET_H
