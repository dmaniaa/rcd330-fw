// Stock source: display/page/etm/vetmirrorlinkmain.cpp
//
// Screen 0x3c: ETM MirrorLink diagnostics page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMIRRORLINKMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMIRRORLINKMAIN_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
class VDropdownCtrl;
} // namespace STDPlusLogicalControlLibrary

class VETMMirrorLink_Main : public VBasePage {
    Q_OBJECT
public:
    VETMMirrorLink_Main();
    virtual ~VETMMirrorLink_Main();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void OnVisibilityChanged(STDPlusLogicalControlLibrary::Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnDistanceClicked();
    void OnBtnDropdownDistanceItem1Clicked();
    void OnBtnDropdownDistanceItem2Clicked();
    void OnBtnDeviceLoceClicked(STDPlusLogicalControlLibrary::Item* item, int32_t x, int32_t y);
    void OnBtnScreenSaverClicked(STDPlusLogicalControlLibrary::Item* item, int32_t x, int32_t y);

private:
    STDPlusLogicalControlLibrary::StaticList* m_list;        // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;  // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;    // +0x70
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown; // +0x74
    uint8_t m_cert;                                          // +0x78 (VMirrorLinkProxy +0x18 fallback)
    uint8_t m_device_lock;                                   // +0x79
    uint8_t m_screen_saver;                                  // +0x7a
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMIRRORLINKMAIN_H
