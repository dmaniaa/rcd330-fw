// Stock source: display/page/etm/vetmswbtmainpage.cpp
//
// Screen 0x40: ETM Software Bluetooth main page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWBTMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWBTMAINPAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMSwBtMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMSwBtMainPage();
    virtual ~VETMSwBtMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnErrorLogClicked();
    void OnBtnDeviceRangeClicked();
    void OnBtnAuthProcedureClicked();

private:
    void InitScreen();
    void UpdateDisplayInfo();
    void RefreshScreen();

    STDPlusLogicalControlLibrary::StaticList* m_list;    // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_back;    // +0x6c
    uint8_t m_auth_block;                                // +0x70
    uint8_t m_inquiry_done;                              // +0x71
    QString m_bt_state_str;                              // +0x74
    uint8_t m_matched_paired;                            // +0x78
    QString m_dev_name;                                  // +0x7c
    uint8_t m_profile_count;                             // +0x80
    uint8_t m_max_range;                                 // +0x81
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWBTMAINPAGE_H
