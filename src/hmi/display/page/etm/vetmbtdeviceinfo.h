// Stock source: display/page/etm/vetmbtdeviceinfo.cpp
//
// Screen 0x2d: ETM Bluetooth device info page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTDEVICEINFO_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTDEVICEINFO_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMBtDeviceInfoPage : public VBasePage {
    Q_OBJECT
public:
    VETMBtDeviceInfoPage();
    virtual ~VETMBtDeviceInfoPage();

    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateDisplayInfo();
    void RefreshScreen();

    uint8_t m_dirty;                                     // +0x68
    QString m_mac;                                       // +0x6c
    QString m_name;                                      // +0x70
    QString m_class_str;                                 // +0x74
    uint8_t m_security_support;                          // +0x78
    uint8_t m_afh_support;                               // +0x79
    uint8_t m_connected;                                 // +0x7a
    uint8_t m_paired;                                    // +0x7b
    uint8_t m_hfp;                                       // +0x7c
    uint8_t m_a2dp;                                      // +0x7d
    uint8_t m_avrcp;                                     // +0x7e
    uint8_t m_map;                                       // +0x7f
    uint8_t m_pbap;                                      // +0x80
    STDPlusLogicalControlLibrary::StaticList* m_list;    // +0x88
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title; // +0x8c
    STDPlusLogicalControlLibrary::IgdtButton* m_back;    // +0x90
    STDPlusLogicalControlLibrary::Scrollbar* m_scroll;   // +0x94
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMBTDEVICEINFO_H
