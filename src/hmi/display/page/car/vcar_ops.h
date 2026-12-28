// Stock source: display/page/car/vcar_ops.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_OPS_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_OPS_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"
#include "display/page/car/vcar_ops_tables.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarOpsPage : public VBasePage {
    Q_OBJECT
public:
    VCarOpsPage();
    virtual ~VCarOpsPage();

    virtual int GetScreenId() const { return 0x1a; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnCancelButton();
    void OnMuteButton();
    void OniRvcBtnButton();
    void OnBrakeButton();

private:
    void InitData();
    void RefreshAll();
    void SetMuteButtonByBapViewoptionStatus();
    void SetManeuverButtonByBapViewoptionStatus();
    void UpdateSensorFaultIcon(int side);
    void UpdateWarningBanner();
    void DrawSideFaultOverlay(int side);
    void DrawFrontFaultOverlay();
    void DrawRearFaultOverlay();
    void Clear360SideSectors();
    void DrawFrontRearSector(uint8_t dist, uint8_t stat, uint8_t tableIdx, uint32_t bgGroup,
                             uint32_t barNormGroup, uint32_t barAltGroup, uint32_t bgSwitch,
                             uint32_t barNormSwitch, uint32_t barAltSwitch, int maxSteps,
                             bool is360Corner, bool is4k, bool isHrmQuirk);
    void DrawSideCornerSector(uint8_t dist, uint8_t stat, uint8_t tableIdx, uint32_t bgGroup,
                              uint32_t barNormGroup, uint32_t barAltGroup, uint32_t bgSwitch,
                              uint32_t barNormSwitch, uint32_t barAltSwitch);
    void DrawSideMidSector(uint8_t dist, uint8_t stat, uint8_t areaIdx,
                           uint32_t bgOkBase, uint32_t bgErrBase, int bgStretchBase,
                           uint32_t barOkBase, uint32_t barAltBase, int barStretchBase,
                           uint32_t brBg, uint32_t brOk, uint32_t brAlt);
    OpsPoint GetDiffSizeOfDiffVehicle(uint8_t vehicleType, int imageType, uint8_t imageIndex) const;
    OpsRect GetSpecificAreaOfDiffVehicle(uint8_t vehicleType, int imageType, uint8_t areaIndex,
                                         uint8_t barIndex) const;

    uint8_t m_dist[16];      // +0x69..+0x78
    uint8_t m_stat[16];      // +0x79..+0x88
    uint8_t m_vehicle_type;  // +0xa5
    STDPlusLogicalControlLibrary::IgdtButton* m_cancel_btn;
    STDPlusLogicalControlLibrary::IgdtButton* m_rvc_btn;
    STDPlusLogicalControlLibrary::IgdtButton* m_brake_btn;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_mute_btn;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_OPS_H
