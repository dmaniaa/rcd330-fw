// Stock source: display/page/car/vcarlightsetuppage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARLIGHTSETUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARLIGHTSETUPPAGE_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class ComplexControl;
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class Slider;
class StaticList;
class VDropdownCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarLightSetupPage : public VBasePage {
    Q_OBJECT
public:
    VCarLightSetupPage();
    virtual ~VCarLightSetupPage();

    virtual int GetScreenId() const { return 0x58; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnExpandDynamicAssistClicked();
    void OnLightAssistClicked();
    void OnExpandAFSClicked();
    void OnBtnResponseClicked();
    void OnBtnDropdownResponseItem1Clicked();
    void OnBtnDropdownResponseItem2Clicked();
    void OnBtnDropdownResponseItem3Clicked();
    void OnExpandRainClicked();
    void OnExpandDaytimeRunningClicked();
    void OnExpandMotorwayBlinkingClicked();
    void OnExpandTravelClicked();
    void OnBtnDropdownTravelItem1Clicked();
    void OnBtnDropdownTravelItem2Clicked();
    void OnExpandSliderRowClicked(Item* item);
    void OnSliderMinusClicked(Item* item);
    void OnSliderPlusClicked(Item* item);

private:
    struct ExpandSlot {
        int list_row;
        uint8_t tx_sel;
        uint8_t fsg_id;
        int min_val;
        int max_val;
        int step;
        int min_mode;
        int max_mode;
        bool percent;
        uint32_t unit_str;
        uint32_t row_move;
        uint32_t bar_br1;
        uint32_t bar_br2;
        uint32_t bar_sw1;
        uint32_t bar_sw2;
        uint32_t slider_br;
        STDPlusLogicalControlLibrary::ComplexControl* row_item;
        STDPlusLogicalControlLibrary::IgdtButton* header_btn;
        STDPlusLogicalControlLibrary::IgdtButton* minus_btn;
        STDPlusLogicalControlLibrary::IgdtButton* plus_btn;
        STDPlusLogicalControlLibrary::IgdtTextItem* value_text;
        STDPlusLogicalControlLibrary::Slider* slider;
        int value;
    };

    void UpdateViewOption();
    void UpdateListDisplay();
    void UpdateAutolight();
    void UpdateTravelmode();
    void UpdateExpandValue(int idx, int val);
    void ShowExpand(int list_row);
    void BuildExpandRow(int idx, uint32_t btn_tag, uint32_t btn_str, int y,
                        uint32_t minus_tag, uint32_t plus_tag, uint32_t ind_tag, uint32_t ind_br,
                        uint32_t bg_tag, uint32_t track_tag, uint32_t slider_br,
                        uint32_t val_text_id, uint32_t val_color, uint32_t val_move,
                        uint32_t bar_br1, uint32_t bar_br2, uint32_t bar_sw1, uint32_t bar_sw2,
                        uint32_t row_move);
    bool CheckBtnTouchable(uint8_t fsg_id);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_dyn_assist;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_light_assist;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_afs;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_response;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_response;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_rain;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_daytime;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_motorway;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_travel;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dd_travel;
    ExpandSlot m_exp[8];
    int m_expanded_row;
    uint8_t m_fsg_state[16];
    uint8_t m_fsg_reason[16];
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARLIGHTSETUPPAGE_H
