// Stock source: display/page/car/vcarstartstop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCARSTARTSTOP_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCARSTARTSTOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class IgdtButton;
class StaticList;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VCarStartStop : public VBasePage {
    Q_OBJECT
public:
    VCarStartStop();
    virtual ~VCarStartStop();

    virtual int GetScreenId() const { return 0x19; }
    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked();

private:
    void UpdateFsgOptions();
    void UpdateRestartReason();
    void UpdateStartStopState();
    void UpdateStopProhibitReasons();
    void UpdateRestartVetoReasons();
    void ApplyStartStopStatus(uint8_t state);
    void ApplyRestartReasonText(uint8_t reason);
    void ApplyReasonRow(int row, uint8_t reason, bool veto);

    STDPlusLogicalControlLibrary::StaticList* m_static_list;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_rows[3];
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;
    STDPlusLogicalControlLibrary::CompositeBackground* m_footer_line;
    uint8_t m_opt_78;
    uint8_t m_opt_7d;
    uint8_t m_opt_7e;
    uint8_t m_opt_7f;
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCARSTARTSTOP_H
