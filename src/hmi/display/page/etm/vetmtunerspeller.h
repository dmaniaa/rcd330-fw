// Stock source: display/page/etm/vetmtunerspeller.cpp
//
// Screen 0x48: ETM numeric AM/FM frequency speller.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSPELLER_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSPELLER_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VETMTunerSpellerPage : public VBasePage {
    Q_OBJECT
public:
    VETMTunerSpellerPage();
    virtual ~VETMTunerSpellerPage();

    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnFMClicked();
    void OnBtnAMClicked();
    void OnBtnAutoClicked();
    void OnBtnEnterClicked();
    void OnBtnBackspaceClicked();
    void OnBtnDialNo0Clicked();
    void OnBtnDialNo1Clicked();
    void OnBtnDialNo2Clicked();
    void OnBtnDialNo3Clicked();
    void OnBtnDialNo4Clicked();
    void OnBtnDialNo5Clicked();
    void OnBtnDialNo6Clicked();
    void OnBtnDialNo7Clicked();
    void OnBtnDialNo8Clicked();
    void OnBtnDialNo9Clicked();
    void OnBtnDialDotClicked();

private:
    void InputString(const QString& ch);
    void UpdateSpeller();
    void RefreshScreen();
    void TimeOut();
    void SwitchBand(int etm_type, int list_type, uint8_t audio_mode, uint8_t band_cmd);

    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;  // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;    // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_fm;      // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_am;      // +0x74
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_auto;    // +0x78
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_enter;   // +0x7c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_digits[11]; // +0x80..+0xa8
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_bksp;    // +0xac
    STDPlusLogicalControlLibrary::IgdtTextItem* m_edit_text; // +0xb0
    uint8_t m_refresh_pending;                               // +0xb4
    uint8_t m_is_am;                                         // +0xb5
    uint8_t m_auto_flag;                                     // +0xb6
    int32_t m_ticks;                                         // +0xb8
    uint16_t m_current_freq;                                 // +0xbc
    uint16_t m_parsed_freq;                                  // +0xbe
    QString m_freq_str;                                      // +0xc0
    bool m_valid;                                            // ours: guards OnBtnEnterClicked
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSPELLER_H
