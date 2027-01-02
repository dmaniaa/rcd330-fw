// Stock source: display/page/etm/vetmaudiofw.cpp
//
// Screen 0x2a: ETM Audio Framework Service status readout.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOFW_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOFW_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMAudioFwPage : public VBasePage {
    Q_OBJECT
public:
    VETMAudioFwPage();
    virtual ~VETMAudioFwPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateAudioFw();

    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x68
    int m_mic_level_mv;                               // +0x6c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOFW_H
