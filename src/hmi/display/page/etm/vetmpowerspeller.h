// Stock source: display/page/etm/vetmpowerspeller.cpp
//
// Screen 0x44: ETM Power Management timer numeric speller.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMPOWERSPELLER_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMPOWERSPELLER_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VETMPowerSpellerPage : public VBasePage {
    Q_OBJECT
public:
    VETMPowerSpellerPage();
    virtual ~VETMPowerSpellerPage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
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
    void InitScreen();
    void UpdateSpeller();
    void InputString(const QString& ch);

    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;     // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;       // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_enter;      // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_digits[11]; // +0x74..+0x9c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_bksp;       // +0xa0
    STDPlusLogicalControlLibrary::IgdtTextItem* m_edit_text;    // +0xa4
    uint8_t m_started_clear;                                    // +0xa8
    QString m_input;                                            // +0xac
    uint8_t m_val8;                                             // +0xb0
    uint8_t m_type;                                             // +0xb1
    uint16_t m_val16;                                           // +0xb2
    bool m_valid;
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMPOWERSPELLER_H
