// Stock source: display/page/car/vcarpersonalmain.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALMAIN_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarPersonalMain : public VBasePage {
    Q_OBJECT
public:
    VCarPersonalMain();
    virtual ~VCarPersonalMain();

    virtual int GetScreenId() const { return 0x11; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnSystemActiveClicked();
    void OnBtnProfile1Clicked();
    void OnBtnProfile2Clicked();
    void OnBtnProfile3Clicked();
    void OnBtnProfile4Clicked();
    void OnBtnDriver1Clicked();
    void OnBtnKeyAssigningClicked();
    void OnBtnAssigningItem1Clicked();
    void OnBtnAssigningItem2Clicked();
    void OnBtnAssigningNowClicked();
    void OnBtnPersonalResetAllClicked();

private:
    void UpdateListDisplay();
    void UpdateData();
    void UpdateKeyAssigningDD();
    void SelectProfile(uint8_t profile_id);
    bool CheckOperable(unsigned fsg_id);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_active;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_profiles[4];
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_edits[4];
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_key_assign;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_assign_now;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_reset_all;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_assign;
    STDPlusLogicalControlLibrary::IgdtButton* m_dd_btn;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALMAIN_H
