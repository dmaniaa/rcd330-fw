// Stock source: display/page/etm/vetmhwpartspage.cpp
//
// Screen 0x36: ETM Hardware Parts page (legacy stub; Screen_0x36 has 0 IGDT nodes in 5624_vw).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMHWPARTSPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMHWPARTSPAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VETMHardwarePartsPage : public VBasePage {
    Q_OBJECT
public:
    VETMHardwarePartsPage();
    virtual ~VETMHardwarePartsPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    uint8_t m_dirty;          // +0x70
    QString m_fields[10];     // +0x74..+0x98
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMHWPARTSPAGE_H
