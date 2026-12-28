// Stock source: display/page/car/vcar_sight.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SIGHT_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SIGHT_H

#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtTextItem;
class Scrollbar;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarSightPage : public VBasePage {
    Q_OBJECT
public:
    VCarSightPage();
    virtual ~VCarSightPage();

    virtual int GetScreenId() const { return 0x18; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnBtnBackClicked();
    void OnBtnAdjustmentClicked();
    void OnBtnLoweringClicked();
    void OnBtnFoldInClicked();
    void OnBtnAutomaticWipingClicked();
    void OnBtnRearWipingClicked();

private:
    bool UpdateList();
    void UpdateListInfo();
    bool CheckMirrorOperable();
    bool CheckWiperOperable(unsigned fsg_id);

    STDPlusLogicalControlLibrary::IgdtTextItem* m_title;
    STDPlusLogicalControlLibrary::StaticList* m_list;
    STDPlusLogicalControlLibrary::Scrollbar* m_scrollbar;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btns[5];
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_SIGHT_H
