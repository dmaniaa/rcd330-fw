// Stock source: display/page/etm/vetmpowermanage.cpp
//
// Screen 0x43: ETM Power Management timer settings menu.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMPOWERMANAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMPOWERMANAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMPowerManagerPage : public VBasePage {
    Q_OBJECT
public:
    VETMPowerManagerPage();
    virtual ~VETMPowerManagerPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnHourClicked();
    void OnBtnStandbyClicked();
    void OnBtnWakeupClicked();
    void OnBtnTelClicked();
    void OnBtnRestorClicked();

private:
    void RefreshScreen();
    void UpdateDisplayInfo();

    uint8_t m_dirty;                                     // +0x68
    QString m_hour_str;                                  // +0x6c
    QString m_standby_str;                               // +0x70
    QString m_tel_str;                                   // +0x74
    QString m_wakeup_str;                                // +0x78
    QString m_off_str;                                   // +0x7c
    STDPlusLogicalControlLibrary::StaticList* m_list;    // +0x80
    STDPlusLogicalControlLibrary::IgdtTextItem* m_val[5]; // +0x84..+0x94
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMPOWERMANAGE_H
