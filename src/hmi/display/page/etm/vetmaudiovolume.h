// Stock source: display/page/etm/vetmaudiovolume.cpp
//
// Screen 0x2c: ETM Volume Level readout (Media Source, Phone Ringtone).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOVOLUME_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOVOLUME_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMAudioVolumePage : public VBasePage {
    Q_OBJECT
public:
    VETMAudioVolumePage();
    virtual ~VETMAudioVolumePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateVolume();

    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x68
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMAUDIOVOLUME_H
