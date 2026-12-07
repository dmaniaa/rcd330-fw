// Stock source: display/page/tuner/vtunersetup.cpp
//
// VTunerSetupPage (IGDT screen 0xfa, vtable 0x008efa70): the FM / AM settings
// page opened from the main page's Setup button. Four-row StaticList (Scan,
// Sound, Arrow buttons seek-mode dropdown, Delete presets), a two-row
// VDropdownCtrl (Preset list / Station list), and a back button.
//
// IGDT key handler of screen 0xfa (IgdtKeyHandler, stock 0x001743cc):
// TUNE_UP / TUNE_DOWN / TUNE_OK drive VBasePage's VCursorLogic handlers, and
// releasing RADIO removes the page.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSETUP_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSETUP_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
class VDropdownCtrl;
} // namespace STDPlusLogicalControlLibrary

// 0x00174344: IGDT presentation callback for screen 0xfa.
void hmi_tuner_setup_present_handler(const uint8_t* status);

class VTunerSetupPage : public VBasePage {
    Q_OBJECT
public:
    VTunerSetupPage();
    virtual ~VTunerSetupPage();

    virtual int GetScreenId() const;
    virtual void Start();
    // Stock PopFront (0x00174550, vtable slot 0xfc).
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // Stock 0x001743cc: IGDT key handler for screen 0xfa.
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    // Stock 0x00174628 (vtable slot 0xb8).
    virtual void OnVisibilityChanged(STDPlusLogicalControlLibrary::Item* item);

    void OnBtnBackClicked();
    void OnBtnScanClicked();
    void OnBtnSoundClicked();
    void OnBtnArrowClicked();
    void OnBtnDeletePresetClicked();
    void OnBtnPresetListsClicked();
    void OnBtnStationListClicked();
    void OnBtnKeypadClicked();
    void OnBtnArrowPressed();
    void OnBtnDeletePresetPressed();
    void OnNaviUpdateSoundState(bool active);

private:
    void InitiatData();
    void UpdateSeekModeData();
    void UpdateDisplay();
    void UpdateSoundState();

    uint8_t m_scan_clicked;                                  // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pHeadLineText;      // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_pBtnKeypadInDD;       // +0x70
    STDPlusLogicalControlLibrary::StaticList* m_pListTunerSetup;      // +0x74
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_pDropdown;         // +0x78
    int m_seek_mode;                                         // +0x7c: 0 station list, 1 preset list
    uint8_t m_status[kAmfmStatusLen];                        // +0x80..+0x8d
};

#endif // RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSETUP_H
