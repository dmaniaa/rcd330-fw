// Stock source: display/page/etm/vetmhmipicviewerpage.cpp
//
// Screen 0x38: ETM HMI SD Picture Viewer (3-slot runtime image cache).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMHMIPICVIEWERPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMHMIPICVIEWERPAGE_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VETMHmiPicViewPage : public VBasePage {
    Q_OBJECT
public:
    VETMHmiPicViewPage();
    virtual ~VETMHmiPicViewPage();

    virtual void Start();
    virtual void Stop();
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void GetPictureInfo();
    void GetDisplayImageInfo();

    int32_t m_count;       // +0x68
    int32_t m_index;       // +0x6c
    QString m_paths;       // +0x70
    uint8_t m_rre_pushed;  // +0x74
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMHMIPICVIEWERPAGE_H
