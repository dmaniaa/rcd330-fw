// Stock source: display/page/tuner/vtunerstationupdate.cpp (printlog file names).
//
// Station update loading page (screen 0xfc, 0x90 bytes in stock), pushed by
// VTunerStationListPage::OnBtnUpdateClicked (0x0016ec90) while the VIP scans
// the band and rebuilds the station list. Shows the band title, a 12-frame
// VLoadingCtrl spinner, Back and Cancel buttons, and closes automatically when
// the VIP sends the terminating 0x40 message (header[11] == 2).
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTATIONUPDATE_H
#define RCD330_HMI_DISPLAY_PAGE_TUNER_VTUNERSTATIONUPDATE_H

#include <stdint.h>

#include <QtCore/QTimer>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
} // namespace STDPlusLogicalControlLibrary

class VTunerStationUpdatePage : public VBasePage {
    Q_OBJECT
public:
    VTunerStationUpdatePage();
    virtual ~VTunerStationUpdatePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    // +0x8d: set by hard-key handlers when leaving the page must cancel the scan.
    void SetCancelOnStop(uint8_t cancel) { m_cancel_on_stop = cancel; }

    // IGDT key handler of screen 0xfc (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnBtnCancelClicked();
    void OnDisplayTimeout();

private:
    QTimer m_display_timer;                            // +0x68: 120 s, single-shot
    STDPlusLogicalControlLibrary::IgdtButton* mBtnBack;    // +0x80
    STDPlusLogicalControlLibrary::IgdtButton* mBtnCancel;  // +0x84
    VLoadingCtrl* mLoading;                            // +0x88
    uint8_t m_back_pressed;                            // +0x8c: Back also closes 0xfb
    uint8_t m_cancel_on_stop;                          // +0x8d: Stop sends OnAutoStoreCancelOpera
};

#endif
