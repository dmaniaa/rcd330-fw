// Stock source: display/page/car/vcarpersonaleditcopy.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALEDITCOPY_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALEDITCOPY_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtTextItem;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarPersonalEditCopy : public VBasePage {
    Q_OBJECT
public:
    VCarPersonalEditCopy();
    virtual ~VCarPersonalEditCopy();

    virtual int GetScreenId() const { return 0x12; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnCopyDriver1();
    void OnBtnCopyDriver2();
    void OnBtnCopyDriver3();
    void OnBtnCopyDriver4();

private:
    void UpdateData();
    void CopyTo(uint8_t target);

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btns[4];
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALEDITCOPY_H
