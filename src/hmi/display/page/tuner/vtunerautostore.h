// Stock source: display/page/tuner/vtunerautostore.cpp (printlog in 0x001b05bc).
//
// Screen 0xdd (popup slot 0x78): "Storing automatically..." popup shown during
// initial auto-store (triggered by holding the RADIO hardkey -> {0x0c, 0x10},
// or on 0x3d state 0x0c/0x0d). Cancels via OnInitAutoStoreCancelOpera (3f 02 00)
// and closes itself after 500 ms (or immediately when VIP returns to state 1
// via VAMFMNotifyFilter, or on 0 -> 0x0e transition).
//
// Threading: VDisplayTask (Qt main) thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERAUTOSTORE_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERAUTOSTORE_H

#include <stdint.h>

#include <QtCore/QTimer>

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
}

class VTunerAutoStorePage : public VBasePage {
    Q_OBJECT
public:
    VTunerAutoStorePage();
    virtual ~VTunerAutoStorePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // Stock IGDT screen 0xdd key handler (0x001b0434).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnCancelClicked();
    void OnCancelPopup();

private:
    void InitUI();

    uint8_t m_status[kAmfmStatusLen];                         // +0x68
    STDPlusLogicalControlLibrary::CompositeItem* m_bg_line;   // +0x78
    STDPlusLogicalControlLibrary::CompositeItem* m_bg;        // +0x7c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;   // +0x80
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];   // +0x84..+0x98
    QTimer* m_init_timer;                                     // +0x9c: 180 s region-2 timeout
    QTimer m_cancel_timer;                                    // +0xa0: 500 ms cancel close timer
};

#endif // RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERAUTOSTORE_H
