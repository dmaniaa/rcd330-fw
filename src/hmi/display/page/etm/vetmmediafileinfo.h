// Stock source: display/page/etm/vetmmediafileinfo.cpp
//
// Screen 0x3a: ETM Media File Information page.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMMEDIAFILEINFO_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMMEDIAFILEINFO_H

#include <stdint.h>

#include <QtCore/QString>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMMediaFileInfoPage : public VBasePage {
    Q_OBJECT
public:
    VETMMediaFileInfoPage();
    virtual ~VETMMediaFileInfoPage();

    virtual void Start();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateDisplayInfo();
    void RefreshScreen();

    STDPlusLogicalControlLibrary::StaticList* m_list; // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_back; // +0x6c
    QString m_codec;                                  // +0x70
    QString m_samplerate;                             // +0x74
    QString m_bitrate;                                // +0x78
    QString m_channel;                                // +0x7c
    uint8_t m_last_dev;
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMMEDIAFILEINFO_H
