// Stock source: display/page/car/vcar_climate.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_CLIMATE_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_CLIMATE_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarClimatePage : public VBasePage {
    Q_OBJECT
public:
    VCarClimatePage();
    virtual ~VCarClimatePage();

    virtual int GetScreenId() const { return 0x08; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnBtnAutoClicked();

private:
    void UpdateClimateAutoOnoff();
    bool CheckClimateOperable();

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtButton* m_backBtn;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_autoBtn;
    bool m_notOperable;
    uint8_t m_reason;
    uint8_t m_autoOn;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_CLIMATE_H
