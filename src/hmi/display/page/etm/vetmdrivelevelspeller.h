// Stock source: display/page/etm/vetmdrivelevelspeller.cpp
//
// Screen 0x42: ETM USB/AA Drive Level numeric speller ({0, 1, 2, 4, 8, 16}).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMDRIVELEVELSPELLER_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMDRIVELEVELSPELLER_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VETMDriveLevelSpellerPage : public VBasePage {
    Q_OBJECT
public:
    VETMDriveLevelSpellerPage();
    virtual ~VETMDriveLevelSpellerPage();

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

private:
    void InitScreen();
    void UpdateSpeller();
    void InputString(const QString& ch);

    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;   // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;     // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_enter;    // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_digits[10]; // +0x74..+0x98
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_bksp;     // +0x9c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_edit_text;  // +0xa0
    QString m_input;                                          // +0xa4
    uint8_t m_drive_level;
    bool m_valid;
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMDRIVELEVELSPELLER_H
