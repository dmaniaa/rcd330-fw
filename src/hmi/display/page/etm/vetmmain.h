// Stock source: display/page/etm/vetmmain.cpp
//
// Screen 0x39: Engineering Test Mode (ETM) main menu & navigation hub.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMMAIN_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMMainPage();
    virtual ~VETMMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnVersionsClicked();
    void OnBtnHardwareClicked();
    void OnBtnRadioMonitorClicked();
    void OnBtnMediaMonitorClicked();
    void OnBtnSoftSystemClicked();
    void OnBtnResetPersistenceClicked();
    void OnBtnResetEngineeringClicked();
    void OnBtnScreenShotModeClicked();
    void OnBtnCancelClicked();
    void OnBtnRestoreClicked();

private:
    void UpdateData();
    void UpdateScreenShot();
    void UpdateButtonState();

    STDPlusLogicalControlLibrary::StaticList* m_list;      // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;   // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;  // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_restore; // +0x74
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;  // +0x78
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;  // +0x7c
    uint8_t m_screenshot_mode;                             // +0x80
    uint8_t m_restore_prompt;                              // +0x81
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMMAIN_H
