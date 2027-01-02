// Stock source: display/page/etm/vetmradiomonitor.cpp
//
// Screen 0x3d: ETM Radio Monitors menu (AM Monitor / FM Monitor).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMRADIOMONITOR_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMRADIOMONITOR_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMRadioMonitorPage : public VBasePage {
    Q_OBJECT
public:
    VETMRadioMonitorPage();
    virtual ~VETMRadioMonitorPage();

    virtual void Start();
    virtual void Resume();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnAMMonitorClicked();
    void OnBtnFMMonitorClicked();

private:
    STDPlusLogicalControlLibrary::StaticList* m_list;     // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;  // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back; // +0x70
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMRADIOMONITOR_H
