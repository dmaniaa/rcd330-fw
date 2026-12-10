// Stock source: display/page/system_setup/vsystemmedia_error_popuppage.cpp
// (printlog file names).
//
// VSystemMediaErrorPopupPage (screen 0x51, 0x94 bytes in stock): the media
// error popup of popups 0x17, 0x61, 0x62, 0x63, 0x95 and 0x96. The media
// error code picks the text: "Error: %1" (odd codes), "%1: No playable
// files." (2 / 4 / 6), "Device is not supported." (9..0xc), "USB hub is
// not supported." (0xd), "Device is not responding." (0xe), and the iPod
// "No playable files available." with an OK button (8). It closes on a
// touch release, a hard key, or 200 display ticks.
//
// The device error pages of screens 0xc8 (CD), 0xcb (SD) and 0xcc (USB)
// live here too; no popup maps to their screens.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIA_ERROR_POPUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIA_ERROR_POPUPPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemMediaErrorPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemMediaErrorPopupPage();
    virtual ~VSystemMediaErrorPopupPage();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Counts the display ticks down from 200, then closes the popups.
    virtual void UpdateHeadlineDisplay();

    // IGDT key handler of screen 0x51 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    // moc matches slot signatures by text: the connect says Item*.
    typedef STDPlusLogicalControlLibrary::Item Item;

private slots:
    void OnCancelClicked(Item* item, int32_t x, int32_t y, int32_t type);

private:
    void InitDataToDynamicWare();

    uint8_t m_ticks;                                                   // +0x68
    STDPlusLogicalControlLibrary::CompositeItem* m_background;         // +0x6c
    STDPlusLogicalControlLibrary::CompositeItem* m_background_second;  // +0x70
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;     // +0x74
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;                 // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];            // +0x7c..+0x90
};

// Screens 0xc8 (CD), 0xcb (SD) and 0xcc (USB), 0x68 bytes in stock: the
// screen's scene artwork without controls. No popup maps to these screens.
// STOCK-QUIRK: the CD page's Start is empty, so it is never inserted (and
// the page manager never frees it).
class VSystemMediaCDDeviceErrorPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemMediaCDDeviceErrorPopupPage();
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
};

// The SD and USB pages insert their screen and ignore touches.
class VSystemMediaSDDeviceErrorPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemMediaSDDeviceErrorPopupPage();
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
};

class VSystemMediaUSBDeviceErrorPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemMediaUSBDeviceErrorPopupPage();
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
};

#endif // RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIA_ERROR_POPUPPAGE_H
