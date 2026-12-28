// Stock source: display/page/car/vcarpdcsetup.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARPDCSETUP_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARPDCSETUP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class ComplexControl;
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
class Scrollbar;
class Slider;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarPdcSetupPage : public VBasePage {
    Q_OBJECT
public:
    VCarPdcSetupPage();
    virtual ~VCarPdcSetupPage();

    virtual int GetScreenId() const { return 0x10; }
    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();
    void OnBtnDisplayOffClicked();
    void OnBtnSystemActiveClicked();
    void OnExpandSliderRowClicked(Item* item);
    void OnSliderMinusClicked(Item* item);
    void OnSliderPlusClicked(Item* item);
    void OnSliderDragged(Item* item, int32_t x, int32_t y);
    void OnSliderEndDrag(Item* item, int32_t x, int32_t y);

private:
    struct ExpandSlot {
        int slot_id;  // 1..5
        int list_row; // 1..5
        int min_val;
        int max_val;
        int step;
        bool is_audio_lowering;
        uint32_t row_move;
        uint32_t bar_br1;
        uint32_t bar_br2;
        uint32_t bar_sw1;
        uint32_t bar_sw2;
        uint32_t bar_move;
        uint32_t slider_br;
        STDPlusLogicalControlLibrary::ComplexControl* row_item;
        STDPlusLogicalControlLibrary::CompositeBackground* bg_comp;
        STDPlusLogicalControlLibrary::CompositeBackground* track_comp;
        STDPlusLogicalControlLibrary::IgdtButton* header_btn;
        STDPlusLogicalControlLibrary::IgdtButton* minus_btn;
        STDPlusLogicalControlLibrary::IgdtButton* plus_btn;
        STDPlusLogicalControlLibrary::IgdtTextItem* value_text;
        STDPlusLogicalControlLibrary::Slider* slider;
        int value;
    };

    void UpdateViewOption();
    void UpdateListDisplay();
    void UpdateExpandValue(int idx, int val);
    void ShowExpand(int which);
    bool CheckBtnTouchable(int fsg_slot);
    void ApplySliderChange(int idx, int val);
    void BuildExpandRow(int idx, uint32_t btn_tag, uint32_t btn_str, int y,
                        uint32_t minus_tag, uint32_t plus_tag, uint32_t ind_tag, uint32_t ind_br,
                        uint32_t bg_tag, uint32_t track_tag, uint32_t slider_br,
                        uint32_t val_text_id, uint32_t val_color, uint32_t val_move,
                        uint32_t bar_br1, uint32_t bar_br2, uint32_t bar_sw1, uint32_t bar_sw2,
                        uint32_t bar_move, uint32_t row_move);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_auto_activate;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_system_active;
    ExpandSlot m_exp[5];
    int m_expanded; // 0 = none, 1..5 = slot_id
    uint8_t m_fsg_state[4];  // 0:0x2e (front), 1:0x2d (rear), 2:0x7b (auto), 3:0x81 (maneuver)
    uint8_t m_fsg_reason[4];
    bool m_audio_lowering_active;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARPDCSETUP_H
