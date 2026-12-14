// Stock source: display/controls/controlparts/vcallinteractivectrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VCALLINTERACTIVECTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VCALLINTERACTIVECTRL_H

#include <stdint.h>

#include <vector>

#include <QtCore/QString>

#include "display/controls/controlbase/complexcontrol.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {

class VDynamicItem;

typedef std::vector<VDynamicItem*> DynamicItemContainer;
typedef std::vector<VLoadingCtrl*> LoadingCtrlContainer;
typedef std::vector<IgdtButton*> ButtonContainer;

class VCallInterActiveCtrl : public ComplexControl {
    Q_OBJECT
public:
    enum InterActiveStatus {
        kStatusSingle = 0,
        kStatusDual = 1,
        kStatusHidden = 2
    };

    VCallInterActiveCtrl(const TextItemContainer call_names[2], const ImageItemContainer& num_types,
                         const DynamicItemContainer& dur_infos, const TextItemContainer& dur_times,
                         const LoadingCtrlContainer& con_anims, const ButtonContainer buttons[2],
                         const DynamicItemContainer& dy_btn_nums, VDynamicItem* container);
    virtual ~VCallInterActiveCtrl();

    void SetInterActiveStatus(int status);
    int GetInterActiveStatus() const { return m_status; }
    void SetBtnNum(int btn_num);
    void SetCallNumType(int num_type);
    bool GetLoadVisibity() const;
    void SetFailInfo(uint8_t reason);
    void SetDurationInfo(int call_state, const char* dur_str);
    void SetCallName(int mode, const QString& num, const QString& first, const QString& last, const QString& fallback,
                     int sort_type);
    void SetText(const QString& first, const QString& last, const QString& fallback, int sort_type);
    void MakeConferenceCallName(const QString& first, const QString& last, const QString& num, int sort_type,
                                uint32_t idx);
    void SetConfCallName1(int mode, const QString& num, const QString& first, const QString& last,
                          const QString& fallback, int sort_type, uint32_t idx);
    void SetConfCallName2();
    void SetSpecialConfCallName();

private:
    TextItemContainer m_call_name[2];
    ImageItemContainer m_num_type;
    DynamicItemContainer m_dur_info;
    TextItemContainer m_dur_time;
    LoadingCtrlContainer m_con_anim;
    ButtonContainer m_btns[2];
    DynamicItemContainer m_dy_btn_num;
    VDynamicItem* m_container;
    int m_status;
    QString m_conf_names[5];
};

} // namespace STDPlusLogicalControlLibrary

#endif
