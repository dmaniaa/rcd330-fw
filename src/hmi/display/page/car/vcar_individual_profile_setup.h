// Stock source: display/page/car/vcar_individual_profile_setup.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_INDIVIDUAL_PROFILE_SETUP_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_INDIVIDUAL_PROFILE_SETUP_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VCarIndividualProfileSetupPage : public VBasePage {
    Q_OBJECT
public:
    VCarIndividualProfileSetupPage();
    virtual ~VCarIndividualProfileSetupPage();

    virtual int GetScreenId() const { return 0x0d; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnCancelClicked();
    void OnRestoreClicked();

private:
    void UpdateListView();

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_restore;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_INDIVIDUAL_PROFILE_SETUP_H
