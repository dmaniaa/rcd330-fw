// Stock source: display/page/car/vcar_factorysetuppage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_FACTORYSETUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_FACTORYSETUPPAGE_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VCarFactorySetupPage : public VBasePage {
    Q_OBJECT
public:
    VCarFactorySetupPage();
    virtual ~VCarFactorySetupPage();

    virtual int GetScreenId() const { return 0x0b; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnSetallClicked();
    void OnDrivingClicked();
    void OnBtnParkClicked();
    void OnBtnLightClicked();
    void OnAmbianceClicked();
    void OnBtnSightClicked();
    void OnSeatsClicked();
    void OnBtnOpenAndCloseClicked();
    void OnBtnMfaClicked();
    void OnBtnClimaClicked();
    void OnPersonalizationClicked();
    void OnCancelClicked();
    void OnRestoreClicked();

private:
    void UpdateData();
    void SetListView();
    void ShowConfirmPopup(int row_idx, uint32_t title_id, uint32_t item_id);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::IgdtButton* m_row_btns[13];
    bool m_row_visible[13];
    STDPlusLogicalControlLibrary::CompositeBackground* m_popup_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_popup_line;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_restore;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_lines[3];
    int m_pending_row;
    bool m_popup_shown;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_FACTORYSETUPPAGE_H
