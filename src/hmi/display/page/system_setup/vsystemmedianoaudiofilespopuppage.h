// Stock source: display/page/system_setup/vsystemmedianoaudiofilespopuppage.cpp
// (printlog file names).
//
// VSystemMediaNoAudioFilesPopupPage (screen 0xca, 0x80 bytes in stock),
// popup 0x6e: "%1: No playable files." for the device of the media error
// code (2 CD, 4 USB, 6 SD, 8 iPod). The iPod variant adds an OK button,
// a divider and a second background. It closes on a touch release, a hard
// key or the popup timer (5 s, held at least 2 s).
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIANOAUDIOFILESPOPUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIANOAUDIOFILESPOPUPPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemMediaNoAudioFilesPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemMediaNoAudioFilesPopupPage();
    virtual ~VSystemMediaNoAudioFilesPopupPage();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // IGDT key handler of screen 0xca (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;         // +0x68
    STDPlusLogicalControlLibrary::CompositeItem* m_background_second;  // +0x6c
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;     // +0x70
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;                 // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_Textline1;           // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_Textline2;           // +0x7c
};

#endif // RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIANOAUDIOFILESPOPUPPAGE_H
