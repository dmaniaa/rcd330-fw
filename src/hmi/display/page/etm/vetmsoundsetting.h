// Stock source: display/page/etm/vetmsoundsetting.cpp
//
// Screen 0x3f: ETM Sound settings readout (Mid, Trebble, Bass, GALA(gain), Fader, Balance).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMSOUNDSETTING_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMSOUNDSETTING_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMSoundSettingPage : public VBasePage {
    Q_OBJECT
public:
    VETMSoundSettingPage();
    virtual ~VETMSoundSettingPage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateSoundSetting();

    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x68
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMSOUNDSETTING_H
