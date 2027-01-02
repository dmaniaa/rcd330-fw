// Stock source: display/page/etm/vetmhmilookfeelpage.cpp
//
// Screen 0x37: ETM HMI Look and Feel menu (Brightness [PQ], Touchscreen Test, SD Picture Viewer).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMHMILOOKFEELPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMHMILOOKFEELPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMHmiLookFeelPage : public VBasePage {
    Q_OBJECT
public:
    VETMHmiLookFeelPage();
    virtual ~VETMHmiLookFeelPage();

    virtual void Start();
    virtual void Stop();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackButton();
    void OnBrightButton();
    void OnScreenTestButton();
    void OnLoadPicButton();

private:
    void FindPictureFromSD();

    STDPlusLogicalControlLibrary::IgdtButton* m_screen_test; // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_brightness;  // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_load_pic;    // +0x70
    STDPlusLogicalControlLibrary::StaticList* m_list;        // +0x78
    uint8_t m_rre_pushed;                                    // +0x7c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMHMILOOKFEELPAGE_H
