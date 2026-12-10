// Stock source: display/page/media/vpopup_com.cpp (printlog file names).
//
// vpopup_com (screen 0x00, 0x94 bytes in stock): the shared one-bar message
// popup of popups 0x15, 0x16, 0x1d, 0x1e and 0x21. The message it shows is
// VPageManager's popup message (+0xfc) when it is built: "Please wait..."
// while an unmount runs (2 / 3 / 4), "... can be removed" (5..7), "... not
// removed safely" (8..10), "Function / Device is not available." (0xe /
// 0xf) and a few engineering texts. A 1 s timer counts the message down and
// then closes its popup, or turns an unmount wait into its result.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_VPOPUP_COM_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_VPOPUP_COM_H

#include <stdint.h>

#include <QtCore/QTimer>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class vpopup_com : public VBasePage {
    Q_OBJECT
public:
    vpopup_com();
    virtual ~vpopup_com();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();

    // IGDT key handler of screen 0x00 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnTimeOut();

private:
    void InitDataToDynamicWare();
    // 0x00142238: the same texts for the current message, counted down from
    // 100 unless the message sets its own count.
    void RefreshDataToDynamicWare();
    void ShowMessage(bool refresh);

    int m_msg;                                           // +0x68
    uint8_t m_counting;                                  // +0x6c
    int m_count;                                         // +0x70
    STDPlusLogicalControlLibrary::CompositeItem* m_background;   // +0x74
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];      // +0x78..+0x8c
    QTimer* m_timer;                                     // +0x90
};

#endif // RCD330_HMI_DISPLAY_PAGE_MEDIA_VPOPUP_COM_H
