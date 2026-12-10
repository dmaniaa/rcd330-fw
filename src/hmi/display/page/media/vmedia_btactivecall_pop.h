// Stock source: display/page/media/vmedia_btactivecall_pop.cpp (printlog
// file names).
//
// vmedia_btactivecall_pop (screen 0x7f, 0x8c bytes in stock), popup 0x1c:
// "This function is not available when a call is in progress." It closes on
// a touch release, on a hard key, or by itself after 250 display ticks.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_BTACTIVECALL_POP_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_BTACTIVECALL_POP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class vmedia_btactivecall_pop : public VBasePage {
    Q_OBJECT
public:
    vmedia_btactivecall_pop();
    virtual ~vmedia_btactivecall_pop();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    // Counts the display ticks while the popup shows.
    virtual void UpdateHeadlineDisplay();

    // IGDT key handler of screen 0x7f (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void InitDataToDynamicWare();

    uint8_t m_counting;                                         // +0x68
    int m_ticks;                                                // +0x6c
    STDPlusLogicalControlLibrary::CompositeItem* m_background;  // +0x70
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];     // +0x74..+0x88
};

#endif // RCD330_HMI_DISPLAY_PAGE_MEDIA_VMEDIA_BTACTIVECALL_POP_H
