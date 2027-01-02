// Stock source: display/page/etm/vetmmediamonitor.cpp
//
// Screen 0x3b: ETM Media Monitor page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMMEDIAMONITOR_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMMEDIAMONITOR_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMMediaMonitorPage : public VBasePage {
    Q_OBJECT
public:
    VETMMediaMonitorPage();
    virtual ~VETMMediaMonitorPage();

    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnFileInfoClicked();

private:
    void UpdateDisplayInfo();
    void RefreshScreen();

    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_back; // +0x6c
    QString m_speed_str;                              // +0x70
    QString m_type_str;                               // +0x74
    QString m_cat_str;                                // +0x78
    QString m_mode_str;                               // +0x7c
    QString m_err_str;                                // +0x80
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMMEDIAMONITOR_H
