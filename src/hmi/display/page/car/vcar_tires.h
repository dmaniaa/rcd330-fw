// Stock source: display/page/car/vcar_tires.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_TIRES_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_TIRES_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VCarTireMainPage : public VBasePage {
    Q_OBJECT
public:
    VCarTireMainPage();
    virtual ~VCarTireMainPage();

    virtual int GetScreenId() const { return 0x1b; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnSetClicked();
    void OnBtnCancelClicked();
    void OnBtnConfirmClicked();
    void onBtnHelpClicked();

private:
    void UpdateAllText();
    void UpdateFsgStatus();

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_set;
    STDPlusLogicalControlLibrary::CompositeBackground* m_popup_bg;
    STDPlusLogicalControlLibrary::CompositeBackground* m_popup_line;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_cancel;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_confirm;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_help;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_pop_lines[3];
    bool m_popup_shown;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_TIRES_H
