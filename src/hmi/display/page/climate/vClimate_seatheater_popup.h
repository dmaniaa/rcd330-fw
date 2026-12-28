// Stock source: display/page/climate/vClimate_seatheater_popup.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_SEATHEATER_POPUP_H
#define RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_SEATHEATER_POPUP_H

#include <QtCore/QTimer>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class VDynamicItem;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VClimateSeatheaterPopupPage : public VBasePage {
    Q_OBJECT
public:
    VClimateSeatheaterPopupPage();
    virtual ~VClimateSeatheaterPopupPage();

    virtual int GetScreenId() const { return 0xa5; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnHideTimeOut();
    void OnLeftUpOffClicked();
    void OnLeftUp1Clicked();
    void OnLeftUp2Clicked();
    void OnLeftUp3Clicked();
    void OnLeftDownOffClicked();
    void OnLeftDown1Clicked();
    void OnLeftDown2Clicked();
    void OnLeftDown3Clicked();
    void OnRightUpOffClicked();
    void OnRightUp1Clicked();
    void OnRightUp2Clicked();
    void OnRightUp3Clicked();
    void OnRightDownOffClicked();
    void OnRightDown1Clicked();
    void OnRightDown2Clicked();
    void OnRightDown3Clicked();
    void OnMidWheelClicked();

private:
    void RefreshView();
    void SendSeatLevel(uint8_t seatIdx, uint8_t level, bool leftSide);

    QTimer* m_hideTimer;
    STDPlusLogicalControlLibrary::CompositeItem* m_leftBtnBg;
    STDPlusLogicalControlLibrary::CompositeItem* m_rightBtnBg;
    STDPlusLogicalControlLibrary::VDynamicItem* m_contentBgView;
    STDPlusLogicalControlLibrary::VDynamicItem* m_contentActBgView;
    STDPlusLogicalControlLibrary::VDynamicItem* m_leftContentView;
    STDPlusLogicalControlLibrary::VDynamicItem* m_midContentView;
    STDPlusLogicalControlLibrary::VDynamicItem* m_rightContentView;
    STDPlusLogicalControlLibrary::VDynamicItem* m_leftContentSel;
    STDPlusLogicalControlLibrary::VDynamicItem* m_rightContentSel;
    STDPlusLogicalControlLibrary::VDynamicItem* m_leftUpIcon;
    STDPlusLogicalControlLibrary::VDynamicItem* m_leftDownIcon;
    STDPlusLogicalControlLibrary::VDynamicItem* m_rightUpIcon;
    STDPlusLogicalControlLibrary::VDynamicItem* m_rightDownIcon;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btnMidWheel;
    int m_leftCountdown;
    int m_rightCountdown;
    uint32_t m_savedDisplayMode;
    bool m_leftClosed;
    bool m_rightClosed;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CLIMATE_VCLIMATE_SEATHEATER_POPUP_H
