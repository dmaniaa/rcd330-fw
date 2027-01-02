// Stock source: display/page/etm/vetmdevicespreferencestatus.cpp
//
// Screen 0x33: ETM Devices Preference Status List page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMDEVICESPREFERENCESTATUS_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMDEVICESPREFERENCESTATUS_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMDevicesPreferenceStatusPage : public VBasePage {
    Q_OBJECT
public:
    VETMDevicesPreferenceStatusPage();
    virtual ~VETMDevicesPreferenceStatusPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateDeviceList();

    STDPlusLogicalControlLibrary::StaticList* m_list;       // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;   // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline; // +0x70
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;   // +0x74
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMDEVICESPREFERENCESTATUS_H
