// Stock source: display/page/car/vcarpersonaleditmain.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALEDITMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALEDITMAIN_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VCarPersonalEditMain : public VBasePage {
    Q_OBJECT
public:
    VCarPersonalEditMain();
    virtual ~VCarPersonalEditMain();

    virtual int GetScreenId() const { return 0x13; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnRenameClicked();
    void OnBtnCopyClicked();
    void OnBtnResetClicked();

private:
    void UpdateData();

    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_header;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_rename;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_copy;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_reset;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARPERSONALEDITMAIN_H
