// Stock source: display/page/etm/vetmsoftware.cpp
//
// Screen 0x3e: ETM Software System submenu (9 subsystem rows, filtered by App-Connect coding).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMSOFTWARE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMSOFTWARE_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMSoftwarePage : public VBasePage {
    Q_OBJECT
public:
    VETMSoftwarePage();
    virtual ~VETMSoftwarePage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnPowerClicked();
    void OnBtnAudioClicked();
    void OnBtnHmiClicked();
    void OnBtnCarClicked();
    void OnBtnPhoneClicked();
    void OnBtnBluetoothClicked();
    void OnBtnMirrorlinkClicked();
    void OnBtnCarplayClicked();
    void OnBtnAndroidautoClicked();

private:
    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x68
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMSOFTWARE_H
