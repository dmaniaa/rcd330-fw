// Stock source: display/page/car/vcar_fsg_operate.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_FSG_OPERATE_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_FSG_OPERATE_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VCarFsgOperate : public VBasePage {
    Q_OBJECT
public:
    VCarFsgOperate();
    virtual int GetScreenId() const { return 0x0c; }
    virtual void Start();

private slots:
    void OnBtnOKClicked();

private:
    void InitDataToDynamicWare();
    void ApplyLayout(int bg_h, int line_y, int btn_y, uint32_t ok_id);

    int m_reason;
    STDPlusLogicalControlLibrary::CompositeBackground* m_background;
    STDPlusLogicalControlLibrary::CompositeBackground* m_backgroundline;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_FSG_OPERATE_H
