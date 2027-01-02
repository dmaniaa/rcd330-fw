// Stock source: display/page/etm/vetmandroidautomain.cpp
//
// Screen 0x29: ETM Android Auto diagnostics page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMANDROIDAUTOMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMANDROIDAUTOMAIN_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtTextItem;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMAndroidAutoMain : public VBasePage {
    Q_OBJECT
public:
    VETMAndroidAutoMain();
    virtual ~VETMAndroidAutoMain();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void Pause();
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();
    void OnBtnVideoClicked();
    void OnBtnDDSClicked();
    void OnBtnDriveLevelClicked();
    void OnBtnDevicesListClicked();

private:
    void UpdateData();
    QString GetVersionText() const;
    QString GetDriveLevelText() const;

    STDPlusLogicalControlLibrary::StaticList* m_list;        // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_headline;  // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_back;    // +0x78
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMANDROIDAUTOMAIN_H
