// Stock source: display/page/tuner/vtunerdeletepreset.cpp (printlog in 0x0017a8dc).
//
// Screen 0xf8: Delete FM/AM presets page pushed from VTunerSetupPage (0xfa).
// Shows the three 5-slot preset banks with empty slots disabled ("Emp."), an
// "All" header button (disabled when all 15 slots are empty), and an inline
// confirmation popup (branch 0x1000ff9) that sends OnDeletePresetOpera or
// OnDeletePresetAllOpera on confirm.
//
// Threading: VDisplayTask (Qt main) thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERDELETEPRESET_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERDELETEPRESET_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
class VTunerPresetsBar;
}

class VTunerDeletePresetPage : public VBasePage {
    Q_OBJECT
public:
    VTunerDeletePresetPage();
    virtual ~VTunerDeletePresetPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);

    // Stock IGDT screen 0xf8 key handler (0x00179b1c).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBankIndexChanged(int32_t bank);
    void OnBtnBackClicked();
    void OnBtnDelAllClicked();
    void OnPresetClicked(int32_t index, int32_t x, int32_t y, int32_t type);
    void OnBtnDelClicked();
    void OnBtnCancelClicked();

private:
    void UpdatePresetData();
    void UpdateBankIndex();
    void ShowConfirmPopup(bool show, int mode);

    uint8_t m_presets[kAmfmPresetsLen];                          // +0x68
    uint8_t m_popup_shown;                                       // +0xb0
    int32_t m_del_mode;                                          // +0xb4: 0 all, 1 single, 2 none
    uint8_t m_status[kAmfmStatusLen];                            // +0xb8
    STDPlusLogicalControlLibrary::VTunerPresetsBar* m_pPresets;  // +0xc8
    STDPlusLogicalControlLibrary::IgdtButton* m_back_button;     // +0xcc
    STDPlusLogicalControlLibrary::IgdtButton* m_del_all_btn;     // +0xd0
    STDPlusLogicalControlLibrary::CompositeItem* m_pop_bg;       // +0xd4
    STDPlusLogicalControlLibrary::CompositeItem* m_pop_line;     // +0xd8
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;      // +0xdc
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_delete;      // +0xe0
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_txt1;      // +0xe4
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_txt2;      // +0xe8
    int32_t m_del_idx;                                           // +0xec
};

#endif // RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERDELETEPRESET_H
