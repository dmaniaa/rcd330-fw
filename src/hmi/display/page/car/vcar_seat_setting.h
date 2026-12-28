// Stock source: display/page/car/vcar_seat_setting.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SEAT_SETTING_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SEAT_SETTING_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarSeatSettingPage : public VBasePage {
    Q_OBJECT
public:
    VCarSeatSettingPage();
    virtual ~VCarSeatSettingPage();

    virtual int GetScreenId() const { return 0x15; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnCarKeyActiveClicked();
    void OnBtnCarLeftSeatClicked();
    void OnBtnCarRightSeatClicked();

private:
    void UpdateList();
    void UpdateListInfo();

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_key;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_left;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_right;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SEAT_SETTING_H
