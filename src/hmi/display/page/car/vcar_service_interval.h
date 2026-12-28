// Stock source: display/page/car/vcar_service_interval.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SERVICE_INTERVAL_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SERVICE_INTERVAL_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
} // namespace STDPlusLogicalControlLibrary

class VCarServiceIntervalPage : public VBasePage {
    Q_OBJECT
public:
    VCarServiceIntervalPage();
    virtual ~VCarServiceIntervalPage();

    virtual int GetScreenId() const { return 0x16; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();

private:
    void InitScreen();
    void UpdateInfo();
    void UpdateVin();
    void UpdateInspectInfo();
    void UpdateOilInfo();

    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    bool m_show_inspect;
    bool m_show_oil;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SERVICE_INTERVAL_H
