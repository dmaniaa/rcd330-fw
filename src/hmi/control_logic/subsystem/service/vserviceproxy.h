// Stock source: control_logic/subsystem/service/vserviceproxy.cpp
//
// Service mode / SWDL proxy (opt/sysupdate): VMF TX group 0xBD (plus
// 0x8F:0x22 radio monitor selector and 0xC0 screenshot trigger), RX groups
// 0xBE, 0x6F, 0x80. All shared flags and OptLog buffer are mutex-guarded;
// UI transitions always go through VDisplayProxy / VDisplayTask (queued).
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_SERVICE_VSERVICEPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_SERVICE_VSERVICEPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>

#include "service/utility/vbaseproxy.h"

class VServiceProxy : public VBaseProxy {
public:
    enum { kOptLogSize = 0x1010c };

    static VServiceProxy* Instance();

    void Init();
    void Uninit();

    void SendSWDownloadMode(uint8_t mode);
    void SendSystemUpdateEntry(uint8_t mode);
    void SendReleasePackage(uint8_t idx);
    void SendUpdateStart();
    void SendUpdateExit();
    void SendRadioMonitorType(uint8_t type);

    bool GetScreenShotFlag() const;
    void SetScreenShotFlag(bool flag);
    void SendScreenShot();
    void LaunchScreenShot(uint8_t key);

    bool get_systeminfo_update_btn_send() const;
    void enable_systeminfo_update_btn_send();
    void disable_systeminfo_update_btn_send();

    void CopylogtoSDHandler();

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VServiceProxy();
    ~VServiceProxy();

    mutable QMutex m_lock;
    uint8_t m_optlog[kOptLogSize];       // +0x04..+0x1010f
    bool m_screen_shot_flag;             // +0x10110
    bool m_systeminfo_update_btn_send;   // +0x10111
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_SERVICE_VSERVICEPROXY_H
