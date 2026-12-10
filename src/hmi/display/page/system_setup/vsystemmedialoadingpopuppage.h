// Stock source: display/page/system_setup/vsystemmedialoadingpopuppage.cpp
// (printlog file names).
//
// VSystemMediaLoadingPopupPage (screen 0xc9, 0x84 bytes in stock), popup
// 0x5f: "Loading %1..." with a 12-frame spinner while a device mounts (the
// device is VMediaProxy's mount popup device). The media filter closes it
// when the mount ends; a touch release or a hard key closes it too. For
// the iPod a 2 s timer closes it and tells the media daemon.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIALOADINGPOPUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIALOADINGPOPUPPAGE_H

#include <stdint.h>

#include <QtCore/QTimer>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemMediaLoadingPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSystemMediaLoadingPopupPage();
    virtual ~VSystemMediaLoadingPopupPage();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();

    // IGDT key handler of screen 0xc9 (registered by VPageManager).
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnIpodLoadingTimeOut();

private:
    void InitDataToDynamicWare();
    void StartIpodLoadingTimer();
    void StopIpodLoading();

    uint8_t m_unused70;                                         // +0x70: the ctor sets 1, nothing reads it
    STDPlusLogicalControlLibrary::CompositeItem* m_background;  // +0x74
    VLoadingCtrl* m_DImgWaiting;                                // +0x78
    STDPlusLogicalControlLibrary::IgdtTextItem* m_Textline1;    // +0x7c
    QTimer* m_ipod_timer;                                       // +0x80: iPod mounts only
};

#endif // RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMMEDIALOADINGPOPUPPAGE_H
