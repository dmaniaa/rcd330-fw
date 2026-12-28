// Stock source: display/page/car/vcar_openclose.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_OPENCLOSE_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_OPENCLOSE_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class Scrollbar;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarOpenClosePage : public VBasePage {
    Q_OBJECT
public:
    VCarOpenClosePage();
    virtual ~VCarOpenClosePage();

    virtual int GetScreenId() const { return 0x0f; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnWindowClicked();
    void OnBtnOpenComfortClicked();
    void OnBtnAutoRainCloseClicked();
    void OnBtnDoorsClicked();
    void OnBtnLockClicked();
    void OnBtnUnlockClicked();
    void OnBtnEasyOpenClicked();
    void OnBtnBootCoverClicked();
    void OnBtnASCClicked();
    void OnBtnIMSClicked();
    void OnDropDownBtn1Clicked();
    void OnDropDownBtn2Clicked();
    void OnDropDownBtn3Clicked();
    void OnDropDownOCBtn1Clicked();
    void OnDropDownOCBtn2Clicked();
    void OnDropDownOCBtn3Clicked();
    void OnScrollBarDisplayed(bool visible);

private:
    void SetListView();
    void UpdateListInfo();
    void UpdateDoorDropdown();
    void UpdateComfortDropdown();
    bool CheckOperable(unsigned fsg_id, unsigned adapt_idx);

    STDPlusLogicalControlLibrary::StaticList* m_static_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_window;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_oc;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_rain;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_doors;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_lock;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_unlock;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_easyopen;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_bootcover;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_asc;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_ims;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown;
    STDPlusLogicalControlLibrary::IgdtButton* m_dropdown_btn;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown_oc;
    STDPlusLogicalControlLibrary::IgdtButton* m_dropdown_oc_btn;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_OPENCLOSE_H
