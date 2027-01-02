// Stock source: display/page/etm/vetmswtelmainpage.cpp
//
// Screen 0x45: ETM Software Telephone main page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWTELMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWTELMAINPAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMSwTelMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMSwTelMainPage();
    virtual ~VETMSwTelMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateDisplayInfo();
    void RefreshScreen();

    STDPlusLogicalControlLibrary::StaticList* m_list;    // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_back;    // +0x6c
    STDPlusLogicalControlLibrary::Scrollbar* m_scroll;   // +0x70
    QString m_bt_status;                                 // +0x74
    uint8_t m_mic_count;                                 // +0x78
    QString m_dev_name;                                  // +0x7c
    uint8_t m_profile_count;                             // +0x80
    uint8_t m_battery;                                   // +0x81
    QString m_operator;                                  // +0x84
    QString m_call1;                                     // +0x88
    QString m_call2;                                     // +0x8c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMSWTELMAINPAGE_H
